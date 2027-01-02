#include "game/movie/movienew.h"

static u32 sVQCodecCount;
static u8 sTo5Bits[256];

VQCodec::VQCodec() {
    int i;

    if (sVQCodecCount == 0) {
        for (i = 0; i < 256; i++) {
            sTo5Bits[i] = (i * 31 + 128) / 255;
        }
    }
    sVQCodecCount++;
    _30 = NULL;
}

VQCodec::~VQCodec() {
    delete[] _30;
    sVQCodecCount--;
}

/* Position of the lowest bit of a colour mask. */
u8 VQCodec::MaskShift(s32 mask) {
    u32 shift;

    if (mask == 0) {
        return 0;
    }
    for (shift = 0; (mask & 1) == 0; mask = mask >> 1) {
        shift++;
    }
    return shift;
}

/* Number of bits in a colour mask. */
u8 VQCodec::MaskBits(s32 mask) {
    u32 bits;

    if (mask == 0) {
        return 0;
    }
    for (bits = 0; mask != 0; mask = mask >> 1) {
        bits += mask & 1;
    }
    return bits;
}
