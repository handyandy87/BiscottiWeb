// The parts of vpad/input.h the full-screen player reads, for building it on the Mac.

#pragma once

#include <cstdint>

enum {
    VPAD_BUTTON_A = 0x8000,
    VPAD_BUTTON_B = 0x4000,
    VPAD_BUTTON_X = 0x2000,
    VPAD_BUTTON_Y = 0x1000,
    VPAD_BUTTON_PLUS = 0x0008,
    VPAD_BUTTON_L = 0x0020,
    VPAD_BUTTON_R = 0x0010,
    VPAD_BUTTON_ZL = 0x0080,
    VPAD_BUTTON_ZR = 0x0040,
    VPAD_BUTTON_LEFT = 0x0800,
    VPAD_BUTTON_RIGHT = 0x0400,
    VPAD_BUTTON_STICK_L = 0x00020000,
};

struct VPADVec2D {
    float x;
    float y;
};

struct VPADStatus {
    uint32_t hold;
    uint32_t trigger;
    VPADVec2D leftStick;
};
