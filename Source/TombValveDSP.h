#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace TombValve
{

inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kTwoPi = 6.28318530717958647692;

enum class TubeMode : int
{
    Triode = 0,
    Pentode1 = 1,
    Pentode2 = 2
};

enum class PreLowCut : int
{
    Off = 0,
    Hz60 = 1,
    Hz100 = 2,
    Hz160 = 3
};

enum class PresenceMode : int
{
    Off = 0,
    Mid = 1,
    High = 2
};

enum class OversamplingFactor : int
{
    OS2x = 0,
    OS4x = 1,
    OS8x = 2
};

struct Params
{
    TubeMode tubeMode = TubeMode::Triode;
    PreLowCut preLowCut = PreLowCut::Off;
    bool overdrive = false;
    OversamplingFactor oversampling = OversamplingFactor::OS4x;
    float drive = 0.20f;      // 0..1 -> 0..+24 dB
    float bias = 0.25f;       // 0..1 -> static operating point + dynamic grid-current sag
    PresenceMode presence = PresenceMode::Off;
    float outputDb = 0.0f;    // -24..+12 dB
    float mix = 1.0f;         // 0..1 parallel dry/wet
    bool bypass = false;
};

struct Telemetry
{
    std::atomic<float> inputPeak { 0.0f };
    std::atomic<float> outputPeak { 0.0f };
    std::atomic<float> tubeActivity { 0.0f };
    std::atomic<float> biasShift { 0.0f };
};

namespace detail
{

inline double flushDenormal(double x) noexcept
{
    return (std::abs(x) < 1.0e-25) ? 0.0 : x;
}

inline double dbToLinear(double db) noexcept
{
    return std::pow(10.0, db * 0.05);
}

// Direct Form II Transposed Biquad in double precision
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void reset() noexcept
    {
        z1 = 0.0;
        z2 = 0.0;
    }

    void setIdentity() noexcept
    {
        b0 = 1.0; b1 = 0.0; b2 = 0.0;
        a1 = 0.0; a2 = 0.0;
    }

    void setHighPass(double sampleRate, double freqHz, double q = 0.7071067811865476) noexcept
    {
        const double fc = std::clamp(freqHz, 10.0, sampleRate * 0.45);
        const double w0 = kTwoPi * fc / sampleRate;
        const double cosW0 = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        const double a0Inv = 1.0 / (1.0 + alpha);

        b0 = ((1.0 + cosW0) * 0.5) * a0Inv;
        b1 = (-(1.0 + cosW0)) * a0Inv;
        b2 = ((1.0 + cosW0) * 0.5) * a0Inv;
        a1 = (-2.0 * cosW0) * a0Inv;
        a2 = (1.0 - alpha) * a0Inv;
    }

    void setLowPass(double sampleRate, double freqHz, double q = 0.7071067811865476) noexcept
    {
        const double fc = std::clamp(freqHz, 20.0, sampleRate * 0.45);
        const double w0 = kTwoPi * fc / sampleRate;
        const double cosW0 = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        const double a0Inv = 1.0 / (1.0 + alpha);

        b0 = ((1.0 - cosW0) * 0.5) * a0Inv;
        b1 = (1.0 - cosW0) * a0Inv;
        b2 = ((1.0 - cosW0) * 0.5) * a0Inv;
        a1 = (-2.0 * cosW0) * a0Inv;
        a2 = (1.0 - alpha) * a0Inv;
    }

    void setPeak(double sampleRate, double freqHz, double q, double gainDb) noexcept
    {
        const double fc = std::clamp(freqHz, 20.0, sampleRate * 0.45);
        const double A = std::pow(10.0, gainDb * 0.025);
        const double w0 = kTwoPi * fc / sampleRate;
        const double cosW0 = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        const double a0Inv = 1.0 / (1.0 + alpha / A);

        b0 = (1.0 + alpha * A) * a0Inv;
        b1 = (-2.0 * cosW0) * a0Inv;
        b2 = (1.0 - alpha * A) * a0Inv;
        a1 = (-2.0 * cosW0) * a0Inv;
        a2 = (1.0 - alpha / A) * a0Inv;
    }

    void setHighShelf(double sampleRate, double freqHz, double q, double gainDb) noexcept
    {
        const double fc = std::clamp(freqHz, 20.0, sampleRate * 0.45);
        const double A = std::pow(10.0, gainDb * 0.025);
        const double w0 = kTwoPi * fc / sampleRate;
        const double cosW0 = std::cos(w0);
        const double sinW0 = std::sin(w0);
        const double alpha = sinW0 / (2.0 * q);
        const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;

        const double a0 = (A + 1.0) - (A - 1.0) * cosW0 + twoSqrtAAlpha;
        const double a0Inv = 1.0 / a0;

        b0 = (A * ((A + 1.0) + (A - 1.0) * cosW0 + twoSqrtAAlpha)) * a0Inv;
        b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cosW0)) * a0Inv;
        b2 = (A * ((A + 1.0) + (A - 1.0) * cosW0 - twoSqrtAAlpha)) * a0Inv;
        a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cosW0)) * a0Inv;
        a2 = ((A + 1.0) - (A - 1.0) * cosW0 - twoSqrtAAlpha) * a0Inv;
    }

    double process(double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = flushDenormal(b1 * x - a1 * y + z2);
        z2 = flushDenormal(b2 * x - a2 * y);
        return y;
    }
};

// First-order DC blocker
struct DcBlocker
{
    double r = 0.9985;
    double xPrev = 0.0;
    double yPrev = 0.0;

    void prepare(double sampleRate, double cutoffHz = 12.0) noexcept
    {
        r = std::exp(-kTwoPi * cutoffHz / std::max(1000.0, sampleRate));
        reset();
    }

    void reset() noexcept
    {
        xPrev = 0.0;
        yPrev = 0.0;
    }

    double process(double x) noexcept
    {
        const double y = x - xPrev + r * yPrev;
        xPrev = x;
        yPrev = flushDenormal(y);
        return y;
    }
};

// 2nd-order allpass building block for HIIR-style polyphase half-band IIR filter
struct AllpassSection
{
    double coeff = 0.0;
    double x1 = 0.0;
    double y1 = 0.0;

    void reset() noexcept
    {
        x1 = 0.0;
        y1 = 0.0;
    }

    double process(double x) noexcept
    {
        const double y = coeff * (x - y1) + x1;
        x1 = x;
        y1 = flushDenormal(y);
        return y;
    }
};

// 8th-order elliptic polyphase half-band IIR 2x up/downsampler
// Stopband rejection > 80 dB, ultra-low group delay, zero external dependencies.
class HalfBand2xStage
{
public:
    HalfBand2xStage() noexcept
    {
        // Interleaved elliptic half-band allpass coefficients (4 + 4 sections)
        static constexpr std::array<double, 4> kCoeffsA = {
            0.036681502163648017,
            0.27463175937945444,
            0.56109869787919531,
            0.76974183386322703
        };
        static constexpr std::array<double, 4> kCoeffsB = {
            0.13654762463195794,
            0.42313861743656711,
            0.67754004997416164,
            0.85895889378069324
        };

        for (size_t i = 0; i < 4; ++i)
        {
            upA[i].coeff = kCoeffsA[i];
            upB[i].coeff = kCoeffsB[i];
            downA[i].coeff = kCoeffsA[i];
            downB[i].coeff = kCoeffsB[i];
        }
    }

    void reset() noexcept
    {
        for (size_t i = 0; i < 4; ++i)
        {
            upA[i].reset();
            upB[i].reset();
            downA[i].reset();
            downB[i].reset();
        }
        downDelay = 0.0;
    }

    void upsample(double x, double& out0, double& out1) noexcept
    {
        double a = x;
        double b = x;
        for (size_t i = 0; i < 4; ++i)
        {
            a = upA[i].process(a);
            b = upB[i].process(b);
        }
        out0 = a;
        out1 = b;
    }

    double downsample(double in0, double in1) noexcept
    {
        double a = in0;
        double b = in1;
        for (size_t i = 0; i < 4; ++i)
        {
            a = downA[i].process(a);
            b = downB[i].process(b);
        }
        // 1-sample delay on branch A aligns phase with branch B
        const double out = 0.5 * (b + downDelay);
        downDelay = a;
        return out;
    }

private:
    std::array<AllpassSection, 4> upA {};
    std::array<AllpassSection, 4> upB {};
    std::array<AllpassSection, 4> downA {};
    std::array<AllpassSection, 4> downB {};
    double downDelay = 0.0;
};

struct OnePoleSmoother
{
    double current = 0.0;
    double target = 0.0;
    double coeff = 0.005;

    void prepare(double sampleRate, double timeSeconds) noexcept
    {
        const double samples = std::max(1.0, sampleRate * timeSeconds);
        coeff = 1.0 - std::exp(-1.0 / samples);
    }

    void snap(double v) noexcept
    {
        current = v;
        target = v;
    }

    void setTarget(double v) noexcept
    {
        target = v;
    }

    double next() noexcept
    {
        current += (target - current) * coeff;
        return current;
    }
};

} // namespace detail

class TombValveDSP
{
public:
    static constexpr int kMaxChannels = 2;

    TombValveDSP() noexcept = default;

    void prepare(double sampleRate, int /*maxBlockSize*/) noexcept
    {
        fs = std::max(8000.0, sampleRate);

        driveSmooth.prepare(fs, 0.015);
        biasSmooth.prepare(fs, 0.015);
        outputSmooth.prepare(fs, 0.015);
        mixSmooth.prepare(fs, 0.015);
        overdriveSmooth.prepare(fs, 0.012);
        bypassSmooth.prepare(fs, 0.012);

        driveSmooth.snap(params.drive);
        biasSmooth.snap(params.bias);
        outputSmooth.snap(detail::dbToLinear(params.outputDb));
        mixSmooth.snap(params.mix);
        overdriveSmooth.snap(params.overdrive ? 1.0 : 0.0);
        bypassSmooth.snap(params.bypass ? 1.0 : 0.0);

        for (int ch = 0; ch < kMaxChannels; ++ch)
        {
            channels[static_cast<size_t>(ch)].dcBlocker.prepare(fs, 12.0);
            channels[static_cast<size_t>(ch)].outLp.setLowPass(fs, std::min(22000.0, fs * 0.44), 0.70710678);
            channels[static_cast<size_t>(ch)].odFocus.setPeak(fs, 2200.0, 0.80, 1.8);
            // Natural ~0.8% analog L/R tube tolerance for organic stereo depth
            channels[static_cast<size_t>(ch)].gainTrim = (ch == 0) ? 1.0 : 1.008;
            channels[static_cast<size_t>(ch)].biasTrim = (ch == 0) ? 1.0 : 0.992;
        }

        updateFilters(true);
        updateOversampledEnvelopeCoeffs();
        reset();
    }

    void reset() noexcept
    {
        for (auto& ch : channels)
        {
            ch.preHpf.reset();
            ch.odFocus.reset();
            ch.dcBlocker.reset();
            ch.outLp.reset();
            ch.presenceFilter.reset();
            for (auto& stage : ch.osStages)
                stage.reset();
            ch.gridEnv = 0.0;
            ch.dryDelay.fill(0.0);
            ch.dryWriteIdx = 0;
        }
        driveSmooth.snap(std::clamp(static_cast<double>(params.drive), 0.0, 1.0));
        biasSmooth.snap(std::clamp(static_cast<double>(params.bias), 0.0, 1.0));
        outputSmooth.snap(detail::dbToLinear(std::clamp(static_cast<double>(params.outputDb), -24.0, 12.0)));
        mixSmooth.snap(std::clamp(static_cast<double>(params.mix), 0.0, 1.0));
        overdriveSmooth.snap(params.overdrive ? 1.0 : 0.0);
        bypassSmooth.snap(params.bypass ? 1.0 : 0.0);

        telemetry.inputPeak.store(0.0f, std::memory_order_relaxed);
        telemetry.outputPeak.store(0.0f, std::memory_order_relaxed);
        telemetry.tubeActivity.store(0.0f, std::memory_order_relaxed);
        telemetry.biasShift.store(0.0f, std::memory_order_relaxed);
    }

    void setParams(const Params& newParams) noexcept
    {
        const bool hpfChanged = (newParams.preLowCut != params.preLowCut);
        const bool presChanged = (newParams.presence != params.presence);
        const bool osChanged = (newParams.oversampling != params.oversampling);

        params = newParams;

        driveSmooth.setTarget(std::clamp(static_cast<double>(params.drive), 0.0, 1.0));
        biasSmooth.setTarget(std::clamp(static_cast<double>(params.bias), 0.0, 1.0));
        outputSmooth.setTarget(detail::dbToLinear(std::clamp(static_cast<double>(params.outputDb), -24.0, 12.0)));
        mixSmooth.setTarget(std::clamp(static_cast<double>(params.mix), 0.0, 1.0));
        overdriveSmooth.setTarget(params.overdrive ? 1.0 : 0.0);
        bypassSmooth.setTarget(params.bypass ? 1.0 : 0.0);

        if (hpfChanged || presChanged)
            updateFilters(false);

        if (osChanged)
        {
            updateOversampledEnvelopeCoeffs();
            for (auto& ch : channels)
            {
                for (auto& stage : ch.osStages)
                    stage.reset();
            }
        }
    }

    int getLatencySamples() const noexcept
    {
        switch (params.oversampling)
        {
            case OversamplingFactor::OS2x: return 1;
            case OversamplingFactor::OS4x: return 2;
            case OversamplingFactor::OS8x: return 3;
        }
        return 2;
    }

    void processBlock(float* const* channelData, int numChannels, int numSamples) noexcept
    {
        if (channelData == nullptr || numChannels <= 0 || numSamples <= 0)
            return;

        const int chCount = std::min(numChannels, kMaxChannels);
        const int latency = getLatencySamples();

        float blockInPeak = 0.0f;
        float blockOutPeak = 0.0f;
        double blockActivitySum = 0.0;
        double blockBiasShiftMax = 0.0;

        for (int i = 0; i < numSamples; ++i)
        {
            const double drv = driveSmooth.next();
            const double biasVal = biasSmooth.next();
            const double outGain = outputSmooth.next();
            const double mixVal = mixSmooth.next();
            const double odMix = overdriveSmooth.next();
            const double bypVal = bypassSmooth.next();

            // Drive maps 0..1 to 0..+24 dB, plus +10 dB when Overdrive is engaged
            const double driveDb = drv * 24.0 + odMix * 10.0;
            const double driveLin = detail::dbToLinear(driveDb);

            // Auto-makeup keeps perceived loudness musical while letting output knob trim freely
            const double modeCompensation = getModeOutputCompensation(params.tubeMode, drv, odMix);

            for (int c = 0; c < chCount; ++c)
            {
                auto& ch = channels[static_cast<size_t>(c)];
                const float rawSample = channelData[c][i];
                const double dryIn = std::isfinite(rawSample) ? static_cast<double>(rawSample) : 0.0;

                blockInPeak = std::max(blockInPeak, static_cast<float>(std::abs(dryIn)));

                // Phase-aligned dry delay buffer for comb-free parallel Mix
                ch.dryDelay[static_cast<size_t>(ch.dryWriteIdx)] = dryIn;
                const int readIdx = (ch.dryWriteIdx - latency + kDryDelaySize) & (kDryDelaySize - 1);
                const double dryAligned = ch.dryDelay[static_cast<size_t>(readIdx)];
                ch.dryWriteIdx = (ch.dryWriteIdx + 1) & (kDryDelaySize - 1);

                // 1. Pre-tube input conditioning: Butterworth HPF + subtle input transformer warmth
                double x = (params.preLowCut == PreLowCut::Off) ? dryIn : ch.preHpf.process(dryIn);

                // Gentle upper-mid focus when Overdrive is active
                if (odMix > 1.0e-4)
                {
                    const double focused = ch.odFocus.process(x);
                    x = x + (focused - x) * odMix;
                }

                // Subtle input transformer core saturation
                x = (x + 0.05 * std::tanh(1.5 * x)) / 1.075;

                // Apply Drive + channel analog tolerance
                const double preTube = x * driveLin * ch.gainTrim;
                const double chBias = std::clamp(biasVal * ch.biasTrim, 0.0, 1.0);

                // 2. Oversampled nonlinear tube stage (2x / 4x / 8x)
                double tubeOut = processOversampledTube(ch, preTube, chBias, params.tubeMode);

                // 3. Post-tube output transformer glue (transformer-coupled stage blocks DC)
                tubeOut *= modeCompensation;
                tubeOut = std::tanh(tubeOut * 0.88) / 0.88;
                tubeOut = ch.dcBlocker.process(tubeOut);
                tubeOut = ch.outLp.process(tubeOut);

                // 5. Presence post-saturation EQ
                if (params.presence != PresenceMode::Off)
                    tubeOut = ch.presenceFilter.process(tubeOut);

                // 6. Output trim + true parallel Mix + click-free Bypass
                const double wetOut = tubeOut * outGain;
                const double mixed = (mixVal <= 1.0e-6)
                    ? dryIn
                    : (dryAligned * (1.0 - mixVal) + wetOut * mixVal);
                const double finalSample = (bypVal >= 1.0 - 1.0e-6)
                    ? dryIn
                    : (mixed * (1.0 - bypVal) + dryIn * bypVal);

                // Safety soft ceiling to guarantee bounded finite output
                const float outFloat = static_cast<float>(std::clamp(finalSample, -4.0, 4.0));
                channelData[c][i] = outFloat;

                blockOutPeak = std::max(blockOutPeak, std::abs(outFloat));
                const double dynActivity = std::clamp(ch.gridEnv * (0.65 + 0.9 * drv + 0.45 * odMix), 0.0, 1.0);
                blockActivitySum += dynActivity;
                blockBiasShiftMax = std::max(blockBiasShiftMax, std::clamp(ch.gridEnv * (0.25 + 0.95 * chBias), 0.0, 1.0));
            }
        }

        const float avgActivity = static_cast<float>(blockActivitySum / static_cast<double>(numSamples * chCount));
        telemetry.inputPeak.store(blockInPeak, std::memory_order_relaxed);
        telemetry.outputPeak.store(blockOutPeak, std::memory_order_relaxed);
        telemetry.tubeActivity.store(avgActivity, std::memory_order_relaxed);
        telemetry.biasShift.store(static_cast<float>(blockBiasShiftMax), std::memory_order_relaxed);
    }

    const Telemetry& getTelemetry() const noexcept { return telemetry; }

private:
    static constexpr int kDryDelaySize = 16; // power of 2, > max latency

    struct ChannelState
    {
        detail::Biquad preHpf;
        detail::Biquad odFocus;
        detail::DcBlocker dcBlocker;
        detail::Biquad outLp;
        detail::Biquad presenceFilter;
        std::array<detail::HalfBand2xStage, 3> osStages {};
        double gridEnv = 0.0;
        double gainTrim = 1.0;
        double biasTrim = 1.0;
        std::array<double, kDryDelaySize> dryDelay {};
        int dryWriteIdx = 0;
    };

    void updateFilters(bool resetState) noexcept
    {
        for (auto& ch : channels)
        {
            switch (params.preLowCut)
            {
                case PreLowCut::Off:   ch.preHpf.setIdentity(); break;
                case PreLowCut::Hz60:  ch.preHpf.setHighPass(fs, 60.0); break;
                case PreLowCut::Hz100: ch.preHpf.setHighPass(fs, 100.0); break;
                case PreLowCut::Hz160: ch.preHpf.setHighPass(fs, 160.0); break;
            }

            switch (params.presence)
            {
                case PresenceMode::Off:  ch.presenceFilter.setIdentity(); break;
                case PresenceMode::Mid:  ch.presenceFilter.setPeak(fs, 2800.0, 0.85, 2.5); break;
                case PresenceMode::High: ch.presenceFilter.setHighShelf(fs, 6500.0, 0.70710678, 3.5); break;
            }

            if (resetState)
            {
                ch.preHpf.reset();
                ch.presenceFilter.reset();
            }
        }
    }

    void updateOversampledEnvelopeCoeffs() noexcept
    {
        const double factor = (params.oversampling == OversamplingFactor::OS2x) ? 2.0
                            : (params.oversampling == OversamplingFactor::OS4x) ? 4.0 : 8.0;
        const double osFs = fs * factor;
        gridAttackCoeff = 1.0 - std::exp(-1.0 / std::max(1.0, osFs * 0.0015));   // 1.5 ms grid current attack
        gridReleaseCoeff = 1.0 - std::exp(-1.0 / std::max(1.0, osFs * 0.045));   // 45 ms cathode recovery
    }

    static double getModeOutputCompensation(TubeMode mode, double drv, double odMix) noexcept
    {
        // Gentle automatic gain staging so cranking Drive/Overdrive stays musical
        const double push = drv + 0.42 * odMix;
        const double trimDb = -push * 7.5;
        const double modeOffset = (mode == TubeMode::Triode) ? 1.05
                                : (mode == TubeMode::Pentode1) ? 0.96 : 0.92;
        return detail::dbToLinear(trimDb) * modeOffset;
    }

    // Core valve transfer curves executed at 2x / 4x / 8x oversampled rate
    double processTubeSample(ChannelState& ch, double x, double bias, TubeMode mode) noexcept
    {
        // Dynamic bias (grid-current sag) envelope follower
        const double rect = std::abs(x);
        const double coeff = (rect > ch.gridEnv) ? gridAttackCoeff : gridReleaseCoeff;
        ch.gridEnv = detail::flushDenormal(ch.gridEnv + (rect - ch.gridEnv) * coeff);

        // Operating point shift combines static Bias control + dynamic grid-current sag
        const double dynSag = std::min(1.8, ch.gridEnv * (0.28 + 0.95 * bias));

        if (mode == TubeMode::Triode)
        {
            // Asymmetric soft-knee triode: strong even-order (2nd/4th) harmonic warmth
            const double q = 0.22 + 0.58 * bias + 0.35 * dynSag;
            const auto triodeCurve = [](double v) noexcept -> double
            {
                if (v >= 0.0)
                    return std::tanh(v * 1.15) * 0.90;
                return (v * 1.05) / (1.0 + std::abs(v) * 0.55 + 0.14 * v * v);
            };
            const double y = triodeCurve(x + q) - triodeCurve(q);
            return y * 0.92;
        }

        if (mode == TubeMode::Pentode1)
        {
            // Tighter, symmetric-leaning pentode: punchy odd-order (3rd/5th) harmonics
            // Dynamic bias tightens compression on loud peaks to pull midrange forward
            const double comp = 1.0 / (1.0 + 0.42 * dynSag);
            const double gain = (1.35 + 0.65 * bias) * comp;
            const double u = x * gain;
            const double y = 0.80 * std::tanh(u) + 0.20 * std::tanh(u * 2.35);
            return y * 0.95;
        }

        // Pentode 2: Higher-gain starved-bias pentode with aggressive dynamic sag & clean bite
        const double comp = 1.0 / (1.0 + 0.55 * dynSag);
        const double gain = (1.65 + 0.95 * bias) * comp;
        const double u = x * gain;

        // Subtle starved-bias low-level clamp (suppresses intermodulation mud between transients)
        const double clampAmt = bias * 0.10;
        const double gated = u * (std::abs(u) / (std::abs(u) + clampAmt + 1.0e-6));

        const double biasShift = 0.08 * dynSag;
        const auto p2Curve = [](double v) noexcept -> double
        {
            if (v >= 0.0)
                return 0.72 * std::tanh(v * 1.50) + 0.28 * std::tanh(v * 3.10);
            return 0.76 * std::tanh(v * 1.85) + 0.24 * std::tanh(v * 3.40);
        };

        return (p2Curve(gated - biasShift) - p2Curve(-biasShift)) * 0.90;
    }

    double processOversampledTube(ChannelState& ch, double x, double bias, TubeMode mode) noexcept
    {
        if (params.oversampling == OversamplingFactor::OS2x)
        {
            double s0 = 0.0, s1 = 0.0;
            ch.osStages[0].upsample(x, s0, s1);
            s0 = processTubeSample(ch, s0, bias, mode);
            s1 = processTubeSample(ch, s1, bias, mode);
            return ch.osStages[0].downsample(s0, s1);
        }

        if (params.oversampling == OversamplingFactor::OS4x)
        {
            double a0 = 0.0, a1 = 0.0;
            ch.osStages[0].upsample(x, a0, a1);

            double b0 = 0.0, b1 = 0.0, b2 = 0.0, b3 = 0.0;
            ch.osStages[1].upsample(a0, b0, b1);
            ch.osStages[1].upsample(a1, b2, b3);

            b0 = processTubeSample(ch, b0, bias, mode);
            b1 = processTubeSample(ch, b1, bias, mode);
            b2 = processTubeSample(ch, b2, bias, mode);
            b3 = processTubeSample(ch, b3, bias, mode);

            a0 = ch.osStages[1].downsample(b0, b1);
            a1 = ch.osStages[1].downsample(b2, b3);
            return ch.osStages[0].downsample(a0, a1);
        }

        // 8x oversampling (3 cascaded 2x half-band polyphase stages)
        double a0 = 0.0, a1 = 0.0;
        ch.osStages[0].upsample(x, a0, a1);

        double b[4] = {};
        ch.osStages[1].upsample(a0, b[0], b[1]);
        ch.osStages[1].upsample(a1, b[2], b[3]);

        double c[8] = {};
        for (int k = 0; k < 4; ++k)
            ch.osStages[2].upsample(b[k], c[k * 2], c[k * 2 + 1]);

        for (int k = 0; k < 8; ++k)
            c[k] = processTubeSample(ch, c[k], bias, mode);

        for (int k = 0; k < 4; ++k)
            b[k] = ch.osStages[2].downsample(c[k * 2], c[k * 2 + 1]);

        a0 = ch.osStages[1].downsample(b[0], b[1]);
        a1 = ch.osStages[1].downsample(b[2], b[3]);
        return ch.osStages[0].downsample(a0, a1);
    }

    double fs = 48000.0;
    Params params {};
    std::array<ChannelState, kMaxChannels> channels {};

    detail::OnePoleSmoother driveSmooth;
    detail::OnePoleSmoother biasSmooth;
    detail::OnePoleSmoother outputSmooth;
    detail::OnePoleSmoother mixSmooth;
    detail::OnePoleSmoother overdriveSmooth;
    detail::OnePoleSmoother bypassSmooth;

    double gridAttackCoeff = 0.01;
    double gridReleaseCoeff = 0.0005;

    Telemetry telemetry;
};

} // namespace TombValve
