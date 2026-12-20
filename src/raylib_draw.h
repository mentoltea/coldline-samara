#pragma once

#include <raylib.h>

// The rlgl 5.0 declarations used by the textured polygon renderer.
constexpr int RL_QUADS = 0x0007;

extern "C" {
RLAPI void rlBegin(int mode);
RLAPI void rlEnd(void);
RLAPI void rlVertex2f(float x, float y);
RLAPI void rlTexCoord2f(float x, float y);
RLAPI void rlColor4ub(unsigned char r, unsigned char g, unsigned char b, unsigned char a);
RLAPI void rlSetTexture(unsigned int id);
}
