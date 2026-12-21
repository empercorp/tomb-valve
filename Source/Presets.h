#pragma once

#include "TombValveDSP.h"
#include <array>

namespace TombValve
{

struct Preset
{
    const char* name;
    int tubeMode;      // 0 = Triode, 1 = P1, 2 = P2
    int preLowCut;     // 0 = OFF, 1 = 60 Hz, 2 = 100 Hz, 3 = 160 Hz
    bool overdrive;
    int oversampling;  // 0 = 2X, 1 = 4X, 2 = 8X
    float drivePct;    // 0..100
    float biasPct;     // 0..100
    int presence;      // 0 = OFF, 1 = MID, 2 = HIGH
    float outputDb;    // -24..+12
    float mixPct;      // 0..100
};

inline constexpr std::array<Preset, 8> kFactoryPresets = {{
    { "Init Clean Valve",        0, 0, false, 1, 20.0f, 25.0f, 0,  0.0f, 100.0f },
    { "Triode Master Glue",      0, 1, false, 2, 28.0f, 35.0f, 2, -1.5f,  65.0f },
    { "Pentode Vocal Edge",      1, 2, false, 1, 45.0f, 40.0f, 1, -3.0f,  75.0f },
    { "Clean Scorched Drum Bus", 1, 1, true,  1, 58.0f, 55.0f, 2, -6.0f,  50.0f },
    { "Starved Bias Guitar",     2, 2, true,  1, 68.0f, 78.0f, 1, -6.5f, 100.0f },
    { "P2 Black Metal Grit",     2, 3, true,  2, 85.0f, 82.0f, 2, -8.0f, 100.0f },
    { "Sub-Free Bass Focus",     0, 2, false, 1, 52.0f, 48.0f, 1, -3.5f,  70.0f },
    { "Parallel Silk",           0, 0, false, 2, 64.0f, 50.0f, 2, -2.0f,  35.0f }
}};

} // namespace TombValve
