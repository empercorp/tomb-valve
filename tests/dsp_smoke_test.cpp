#include "../Source/TombValveDSP.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace TombValve;

namespace
{

double dftBinMagnitude(const std::vector<float>& x, int startSample, int numSamples, double sampleRate, double freqHz)
{
    double re = 0.0;
    double im = 0.0;
    for (int n = 0; n < numSamples; ++n)
    {
        const double angle = kTwoPi * freqHz * static_cast<double>(n) / sampleRate;
        const double s = static_cast<double>(x[static_cast<size_t>(startSample + n)]);
        re += s * std::cos(angle);
        im -= s * std::sin(angle);
    }
    return (2.0 / static_cast<double>(numSamples)) * std::hypot(re, im);
}

double toDb(double mag)
{
    return 20.0 * std::log10(std::max(1.0e-12, mag));
}

struct HarmonicReport
{
    double h1Db = 0.0;
    double h2Db = 0.0;
    double h3Db = 0.0;
    double h4Db = 0.0;
    double h5Db = 0.0;
    double evenToOddRatio = 0.0;
    double dcOffset = 0.0;
    double maxAbs = 0.0;
    bool allFinite = true;
};

HarmonicReport analyzeMode(TubeMode mode, OversamplingFactor os, float drive, float bias)
{
    constexpr double fs = 48000.0;
    constexpr int blockSize = 512;
    constexpr int totalSamples = 24000; // 0.5 s
    constexpr int steadyStart = 14400;  // 0.3 s settled
    constexpr int windowSamples = 4800; // exact 100 cycles of 1000 Hz
    constexpr double toneHz = 1000.0;

    TombValveDSP dsp;
    Params p;
    p.tubeMode = mode;
    p.oversampling = os;
    p.drive = drive;
    p.bias = bias;
    p.preLowCut = PreLowCut::Off;
    p.presence = PresenceMode::Off;
    p.overdrive = false;
    p.outputDb = 0.0f;
    p.mix = 1.0f;
    p.bypass = false;

    dsp.prepare(fs, blockSize);
    dsp.setParams(p);

    std::vector<float> left(static_cast<size_t>(totalSamples), 0.0f);
    std::vector<float> right(static_cast<size_t>(totalSamples), 0.0f);

    for (int i = 0; i < totalSamples; ++i)
    {
        const float s = 0.35f * static_cast<float>(std::sin(kTwoPi * toneHz * static_cast<double>(i) / fs));
        left[static_cast<size_t>(i)] = s;
        right[static_cast<size_t>(i)] = s;
    }

    for (int pos = 0; pos < totalSamples; pos += blockSize)
    {
        const int n = std::min(blockSize, totalSamples - pos);
        float* ptrs[2] = { left.data() + pos, right.data() + pos };
        dsp.processBlock(ptrs, 2, n);
    }

    HarmonicReport rep;
    double sum = 0.0;
    for (int i = steadyStart; i < steadyStart + windowSamples; ++i)
    {
        const float v = left[static_cast<size_t>(i)];
        if (!std::isfinite(v))
            rep.allFinite = false;
        rep.maxAbs = std::max(rep.maxAbs, static_cast<double>(std::abs(v)));
        sum += static_cast<double>(v);
    }
    rep.dcOffset = std::abs(sum / static_cast<double>(windowSamples));

    const double h1 = dftBinMagnitude(left, steadyStart, windowSamples, fs, toneHz);
    const double h2 = dftBinMagnitude(left, steadyStart, windowSamples, fs, toneHz * 2.0);
    const double h3 = dftBinMagnitude(left, steadyStart, windowSamples, fs, toneHz * 3.0);
    const double h4 = dftBinMagnitude(left, steadyStart, windowSamples, fs, toneHz * 4.0);
    const double h5 = dftBinMagnitude(left, steadyStart, windowSamples, fs, toneHz * 5.0);

    rep.h1Db = toDb(h1);
    rep.h2Db = toDb(h2);
    rep.h3Db = toDb(h3);
    rep.h4Db = toDb(h4);
    rep.h5Db = toDb(h5);
    rep.evenToOddRatio = (h2 + h4) / std::max(1.0e-9, h3 + h5);
    return rep;
}

bool writeWav16Stereo(const std::string& path, const std::vector<float>& left, const std::vector<float>& right, int sampleRate)
{
    const uint32_t numSamples = static_cast<uint32_t>(std::min(left.size(), right.size()));
    const uint16_t numChannels = 2;
    const uint16_t bitsPerSample = 16;
    const uint32_t byteRate = static_cast<uint32_t>(sampleRate) * numChannels * (bitsPerSample / 8);
    const uint16_t blockAlign = numChannels * (bitsPerSample / 8);
    const uint32_t dataBytes = numSamples * blockAlign;
    const uint32_t riffSize = 36 + dataBytes;

    std::ofstream out(path, std::ios::binary);
    if (!out)
        return false;

    auto writeU32 = [&](uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
    auto writeU16 = [&](uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };

    out.write("RIFF", 4);
    writeU32(riffSize);
    out.write("WAVE", 4);
    out.write("fmt ", 4);
    writeU32(16);
    writeU16(1); // PCM
    writeU16(numChannels);
    writeU32(static_cast<uint32_t>(sampleRate));
    writeU32(byteRate);
    writeU16(blockAlign);
    writeU16(bitsPerSample);
    out.write("data", 4);
    writeU32(dataBytes);

    for (uint32_t i = 0; i < numSamples; ++i)
    {
        const float cl = std::clamp(left[i], -0.99f, 0.99f);
        const float cr = std::clamp(right[i], -0.99f, 0.99f);
        const int16_t sl = static_cast<int16_t>(std::lrint(cl * 32767.0f));
        const int16_t sr = static_cast<int16_t>(std::lrint(cr * 32767.0f));
        out.write(reinterpret_cast<const char*>(&sl), 2);
        out.write(reinterpret_cast<const char*>(&sr), 2);
    }
    return static_cast<bool>(out);
}

// Render a ~12-second musical dry -> Triode -> P1 -> P2 stereo WAV preview
bool renderPreviewWav(const std::string& path)
{
    constexpr int sampleRate = 48000;
    constexpr int sectionSamples = sampleRate * 3; // 3 seconds each
    constexpr int totalSamples = sectionSamples * 4; // 12 seconds total
    constexpr int blockSize = 512;

    std::vector<float> left(static_cast<size_t>(totalSamples), 0.0f);
    std::vector<float> right(static_cast<size_t>(totalSamples), 0.0f);

    const double chordFreqs[4] = { 110.0, 164.81, 220.0, 261.63 }; // A minor / fifth power-voicing
    for (int i = 0; i < totalSamples; ++i)
    {
        const int local = i % sectionSamples;
        const double t = static_cast<double>(local) / static_cast<double>(sampleRate);

        const double beatT = std::fmod(t, 0.75);
        const double pluckEnv = std::exp(-beatT * 4.2) * std::min(1.0, beatT / 0.004);
        const double subEnv = std::exp(-beatT * 3.0) * std::min(1.0, beatT / 0.006);

        double secEnv = 1.0;
        if (local < 480) secEnv = static_cast<double>(local) / 480.0;
        else if (local > sectionSamples - 480) secEnv = static_cast<double>(sectionSamples - local) / 480.0;

        double chordL = 0.0;
        double chordR = 0.0;
        for (int k = 0; k < 4; ++k)
        {
            const double fL = chordFreqs[k] * (1.0 + 0.0015 * k);
            const double fR = chordFreqs[k] * (1.0 - 0.0015 * k);
            const double amp = (k == 0) ? 0.28 : 0.16;
            chordL += amp * (std::sin(kTwoPi * fL * t) + 0.35 * std::sin(kTwoPi * 2.0 * fL * t));
            chordR += amp * (std::sin(kTwoPi * fR * t) + 0.35 * std::sin(kTwoPi * 2.0 * fR * t));
        }

        const double kickPitch = 55.0 + 95.0 * std::exp(-beatT * 28.0);
        const double kick = 0.30 * std::sin(kTwoPi * kickPitch * beatT) * subEnv;

        const double sL = (chordL * pluckEnv + kick) * 0.62 * secEnv;
        const double sR = (chordR * pluckEnv + kick) * 0.62 * secEnv;

        left[static_cast<size_t>(i)] = static_cast<float>(sL);
        right[static_cast<size_t>(i)] = static_cast<float>(sR);
    }

    TombValveDSP dsp;
    dsp.prepare(static_cast<double>(sampleRate), blockSize);

    for (int sec = 0; sec < 4; ++sec)
    {
        Params p;
        p.oversampling = OversamplingFactor::OS4x;
        if (sec == 0)
        {
            p.bypass = true;
        }
        else if (sec == 1)
        {
            p.tubeMode = TubeMode::Triode;
            p.preLowCut = PreLowCut::Hz60;
            p.overdrive = false;
            p.drive = 0.55f;
            p.bias = 0.45f;
            p.presence = PresenceMode::Off;
            p.outputDb = -1.0f;
            p.mix = 1.0f;
        }
        else if (sec == 2)
        {
            p.tubeMode = TubeMode::Pentode1;
            p.preLowCut = PreLowCut::Hz100;
            p.overdrive = true;
            p.drive = 0.65f;
            p.bias = 0.55f;
            p.presence = PresenceMode::Mid;
            p.outputDb = -2.5f;
            p.mix = 1.0f;
        }
        else
        {
            p.tubeMode = TubeMode::Pentode2;
            p.preLowCut = PreLowCut::Hz100;
            p.overdrive = true;
            p.drive = 0.80f;
            p.bias = 0.78f;
            p.presence = PresenceMode::High;
            p.outputDb = -3.0f;
            p.mix = 1.0f;
        }

        dsp.reset();
        dsp.setParams(p);

        const int start = sec * sectionSamples;
        for (int pos = 0; pos < sectionSamples; pos += blockSize)
        {
            const int n = std::min(blockSize, sectionSamples - pos);
            float* ptrs[2] = { left.data() + start + pos, right.data() + start + pos };
            dsp.processBlock(ptrs, 2, n);
        }
    }

    return writeWav16Stereo(path, left, right, sampleRate);
}

} // namespace

int main(int argc, char** argv)
{
    int failures = 0;
    auto check = [&](bool cond, const std::string& msg)
    {
        if (!cond)
        {
            std::cerr << "[FAIL] " << msg << "\n";
            ++failures;
        }
        else
        {
            std::cout << "[PASS] " << msg << "\n";
        }
    };

    std::cout << "=== Tomb. Valve DSP Smoke Test ===\n";

    // 1. Tube mode harmonic & stability checks
    const auto repTriode = analyzeMode(TubeMode::Triode, OversamplingFactor::OS4x, 0.55f, 0.50f);
    const auto repP1     = analyzeMode(TubeMode::Pentode1, OversamplingFactor::OS4x, 0.55f, 0.50f);
    const auto repP2     = analyzeMode(TubeMode::Pentode2, OversamplingFactor::OS4x, 0.55f, 0.50f);

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "  Triode : H1=" << repTriode.h1Db << " dB, H2=" << repTriode.h2Db
              << " dB, H3=" << repTriode.h3Db << " dB, Even/Odd=" << repTriode.evenToOddRatio
              << ", DC=" << std::setprecision(6) << repTriode.dcOffset << std::setprecision(2) << ", Max=" << repTriode.maxAbs << "\n";
    std::cout << "  P1     : H1=" << repP1.h1Db << " dB, H2=" << repP1.h2Db
              << " dB, H3=" << repP1.h3Db << " dB, Even/Odd=" << repP1.evenToOddRatio
              << ", DC=" << std::setprecision(6) << repP1.dcOffset << std::setprecision(2) << ", Max=" << repP1.maxAbs << "\n";
    std::cout << "  P2     : H1=" << repP2.h1Db << " dB, H2=" << repP2.h2Db
              << " dB, H3=" << repP2.h3Db << " dB, Even/Odd=" << repP2.evenToOddRatio
              << ", DC=" << std::setprecision(6) << repP2.dcOffset << std::setprecision(2) << ", Max=" << repP2.maxAbs << "\n";

    check(repTriode.allFinite && repP1.allFinite && repP2.allFinite,
          "All 3 tube modes produce finite samples (no NaNs/Infs)");
    check(repTriode.maxAbs <= 2.0 && repP1.maxAbs <= 2.0 && repP2.maxAbs <= 2.0,
          "All 3 tube modes produce bounded output");
    check(repTriode.dcOffset < 0.002 && repP1.dcOffset < 0.002 && repP2.dcOffset < 0.002,
          "All 3 tube modes have negligible DC offset (< 0.002)");
    check(repTriode.evenToOddRatio > repP1.evenToOddRatio * 2.0 && repTriode.evenToOddRatio > repP2.evenToOddRatio * 2.0,
          "Triode produces >2x stronger even/odd harmonic ratio than Pentode P1 and P2");
    check(repP1.h3Db > repP1.h2Db + 12.0,
          "Pentode P1 is strongly odd-harmonic dominant (H3 > H2 + 12 dB)");

    // 2. Pre Low-Cut attenuation test at 40 Hz
    {
        constexpr double fs = 48000.0;
        constexpr int totalSamples = 24000;
        constexpr int steadyStart = 14400;
        constexpr int windowSamples = 4800; // exact 4 cycles of 40 Hz

        auto measure40Hz = [&](PreLowCut cut) -> double
        {
            TombValveDSP dsp;
            Params p;
            p.tubeMode = TubeMode::Triode;
            p.preLowCut = cut;
            p.drive = 0.0f;
            p.bias = 0.0f;
            p.mix = 1.0f;
            dsp.setParams(p);
            dsp.prepare(fs, 512);

            std::vector<float> l(static_cast<size_t>(totalSamples), 0.0f);
            std::vector<float> r(static_cast<size_t>(totalSamples), 0.0f);
            for (int i = 0; i < totalSamples; ++i)
            {
                const float s = 0.2f * static_cast<float>(std::sin(kTwoPi * 40.0 * static_cast<double>(i) / fs));
                l[static_cast<size_t>(i)] = s;
                r[static_cast<size_t>(i)] = s;
            }
            for (int pos = 0; pos < totalSamples; pos += 512)
            {
                const int n = std::min(512, totalSamples - pos);
                float* ptrs[2] = { l.data() + pos, r.data() + pos };
                dsp.processBlock(ptrs, 2, n);
            }
            return toDb(dftBinMagnitude(l, steadyStart, windowSamples, fs, 40.0));
        };

        const double dbOff = measure40Hz(PreLowCut::Off);
        const double db100 = measure40Hz(PreLowCut::Hz100);
        const double db160 = measure40Hz(PreLowCut::Hz160);
        const double atten100 = dbOff - db100;
        const double atten160 = dbOff - db160;
        std::cout << "  Pre Low-Cut @ 40 Hz: 100Hz atten=" << atten100 << " dB, 160Hz atten=" << atten160 << " dB\n";
        check(atten100 > 12.0 && atten160 > 20.0, "Pre Low-Cut cleanly attenuates 40 Hz sub-bass");
    }

    // 3. Mix = 0% and Bypass clean pass-through checks
    {
        constexpr double fs = 48000.0;
        constexpr int nSamples = 4096;
        std::vector<float> srcL(static_cast<size_t>(nSamples)), srcR(static_cast<size_t>(nSamples));
        for (int i = 0; i < nSamples; ++i)
        {
            srcL[static_cast<size_t>(i)] = 0.4f * static_cast<float>(std::sin(kTwoPi * 440.0 * i / fs));
            srcR[static_cast<size_t>(i)] = 0.3f * static_cast<float>(std::cos(kTwoPi * 330.0 * i / fs));
        }

        auto checkExactDry = [&](bool useBypass) -> double
        {
            TombValveDSP dsp;
            Params p;
            p.tubeMode = TubeMode::Pentode2;
            p.drive = 1.0f;
            p.bias = 1.0f;
            p.overdrive = true;
            p.mix = useBypass ? 1.0f : 0.0f;
            p.bypass = useBypass;
            dsp.setParams(p);
            dsp.prepare(fs, 512);

            std::vector<float> l = srcL, r = srcR;
            for (int pos = 0; pos < nSamples; pos += 512)
            {
                float* ptrs[2] = { l.data() + pos, r.data() + pos };
                dsp.processBlock(ptrs, 2, 512);
            }
            double maxErr = 0.0;
            for (int i = 0; i < nSamples; ++i)
            {
                maxErr = std::max(maxErr, std::abs(static_cast<double>(l[static_cast<size_t>(i)] - srcL[static_cast<size_t>(i)])));
                maxErr = std::max(maxErr, std::abs(static_cast<double>(r[static_cast<size_t>(i)] - srcR[static_cast<size_t>(i)])));
            }
            return maxErr;
        };

        const double errMix0 = checkExactDry(false);
        const double errBypass = checkExactDry(true);
        check(errMix0 < 1.0e-6, "Mix = 0% passes dry signal cleanly");
        check(errBypass < 1.0e-6, "Bypass passes input cleanly");
    }

    // 4. Oversampling 2x / 4x / 8x live switching check
    {
        TombValveDSP dsp;
        dsp.prepare(48000.0, 256);
        Params p;
        p.tubeMode = TubeMode::Pentode2;
        p.drive = 0.85f;
        p.bias = 0.70f;
        p.overdrive = true;

        bool osOk = true;
        std::vector<float> l(256), r(256);
        const OversamplingFactor modes[4] = {
            OversamplingFactor::OS2x,
            OversamplingFactor::OS4x,
            OversamplingFactor::OS8x,
            OversamplingFactor::OS2x
        };

        for (int m = 0; m < 4; ++m)
        {
            p.oversampling = modes[m];
            dsp.setParams(p);
            for (int blk = 0; blk < 10; ++blk)
            {
                for (int i = 0; i < 256; ++i)
                {
                    const float s = 0.5f * static_cast<float>(std::sin(kTwoPi * 700.0 * (blk * 256 + i) / 48000.0));
                    l[static_cast<size_t>(i)] = s;
                    r[static_cast<size_t>(i)] = s;
                }
                float* ptrs[2] = { l.data(), r.data() };
                dsp.processBlock(ptrs, 2, 256);
                for (int i = 0; i < 256; ++i)
                {
                    if (!std::isfinite(l[static_cast<size_t>(i)]) || !std::isfinite(r[static_cast<size_t>(i)]) ||
                        std::abs(l[static_cast<size_t>(i)]) > 4.0f || std::abs(r[static_cast<size_t>(i)]) > 4.0f)
                        osOk = false;
                }
            }
        }
        check(osOk, "Oversampling 2x/4x/8x switching works cleanly without NaNs or spikes");
    }

    // Optional WAV render mode
    for (int i = 1; i + 1 < argc; ++i)
    {
        if (std::string(argv[i]) == "--render-wav")
        {
            const std::string outPath = argv[i + 1];
            const bool ok = renderPreviewWav(outPath);
            check(ok, "Rendered stereo preview WAV to " + outPath);
        }
    }

    if (failures > 0)
    {
        std::cerr << "FAILED with " << failures << " error(s).\n";
        return 1;
    }

    std::cout << "ALL SMOKE TESTS PASSED.\n";
    return 0;
}
