#include "game/movie/movienew.h"

static u32 sCodecCount;
/* 0 below 0, the value itself from 0 to 255, 255 above. */
static u8 sClamp[768];
static u8 sExpand5[32];
static u8* sClampZero = &sClamp[256];

Codec::Codec() {
    int i;

    if (sCodecCount == 0) {
        memset(sClamp, 0, 256);
        memset(sClamp + 512, 255, 256);
        for (i = 0; i < 256; i++) {
            sClampZero[i] = i;
        }
        for (i = 0; i < 32; i++) {
            sExpand5[i] = (i * 255 + 16) / 31;
        }
    }
    sCodecCount++;
    chunk = NULL;
}

Codec::~Codec() {
    sCodecCount--;
    delete[] chunk;
}

static inline u8 ClampColor(f32 value) {
    int index = 0.5f + value;

    return sClampZero[index];
}

/* One YCbCr pixel to RGB in place (the JPEG factors). */
void Codec::ToRGB(u8* pixel) {
    f32 y;
    f32 cb;
    f32 cr;

    y = pixel[0];
    cb = pixel[1] - 128.0f;
    cr = pixel[2] - 128.0f;
    pixel[2] = ClampColor(1.402f * cr + y);
    pixel[1] = ClampColor(y - 0.34414f * cb - 0.71414f * cr);
    pixel[0] = ClampColor(1.772f * cb + y);
}
