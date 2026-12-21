# Tomb. Valve

**Thermionic Tube Saturator** by **Emperess Corp** — sibling audio effect plugin to **Tomb. Drone**.

## Features
- **3 Valve Modes (TRIODE, P1, P2):**
  - **Triode:** Asymmetric soft-knee valve transfer emphasizing warm, pitch-reinforcing even-order harmonics (2nd/4th).
  - **Pentode 1 (P1):** Tighter odd-order harmonic punch (3rd/5th) with firm knee compression for midrange articulation.
  - **Pentode 2 (P2):** Higher-gain starved-bias pentode stage with dynamic sag and clean, focused bite.
- **Dynamic Bias (Grid-Current Sag):** Signal-dependent operating point shift that tightens transients and suppresses intermodulation mud.
- **Pre-Tube Conditioning:** 2nd-order Butterworth LOW-CUT (OFF, 60 Hz, 100 Hz, 160 Hz), subtle input transformer warmth, and +10 dB OVERDRIVE push.
- **2x / 4x / 8x Polyphase Half-Band Oversampling:** Alias-free upper harmonics with automatic host latency reporting.
- **Post-Tube Output Transformer & Presence EQ:** OFF, MID (+2.5 dB @ 2.8 kHz), HIGH (+3.5 dB @ 6.5 kHz), plus OUTPUT, phase-coherent parallel MIX, and click-free ACTIVE / BYPASS.
- **8 Factory Presets:** Init Clean Valve, Triode Master Glue, Pentode Vocal Edge, Clean Scorched Drum Bus, Starved Bias Guitar, P2 Black Metal Grit, Sub-Free Bass Focus, Parallel Silk.

## Plugin Identity
- **Product:** Tomb. Valve
- **Manufacturer:** Emperess Corp (EmpC)
- **Plugin Code:** TVlv (auval -v aufx TVlv EmpC)
- **Formats:** macOS Universal (arm64;x86_64) AU / VST3 / Standalone; Windows VST3 / Standalone.

## Local DSP Smoke Test
```bash
g++ -std=c++20 -O2 -Wall -Wextra -Werror tests/dsp_smoke_test.cpp -o dsp_smoke_test
./dsp_smoke_test
```
