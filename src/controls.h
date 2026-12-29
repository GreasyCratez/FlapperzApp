// controls.h - Flapperz has one control: everything flaps. A press is a number: MIDI channel (0-15) * 128 + note.
// SPDX-License-Identifier: MIT
#pragma once
#include <array>

namespace fz {

struct Controls
{
    static constexpr int PadChannel = 9;
    std::array<int, 16> pads{ 37, 36, 42, 82, 40, 38, 46, 44, 48, 47, 45, 43, 49, 55, 51, 53 };      // notes of pads 1..16, the same on every MPC
    void force() { for (int i = 0; i < 16; ++i) pads[(size_t)i] = 54 + i / 4 * 8 + i % 4; }          // the lower left 4 x 4 of a Force
    int padCode(int pad) const { return PadChannel * 128 + pads[(size_t)pad]; }
    int padOf(int code) const { for (int i = 0; i < 16; ++i) if (padCode(i) == code) return i; return -1; }
    static bool counts(int code)                             // not the touch sensors of the knobs and the strip: a hand resting there is not a press
    {
        const int ch = code / 128, n = code % 128;
        return !(ch == 0 && ((n >= 0x54 && n <= 0x63) || n == 0x4e));
    }
};

} // namespace fz
