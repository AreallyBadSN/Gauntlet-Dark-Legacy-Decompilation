#include "game/movie/movie.h"

/* Unpack `length` bytes. A first byte of 1 means that the data is stored. */
static void UnpackBytes(u8* src, int length, u8* dst, int* outLength) {
    u8* in;
    u8* out;
    u8* end;
    u8* limit;
    u32 control;
    int count;
    u8 value;

    control = 1;
    in = src + 4;
    out = dst;
    end = src + length;
    limit = end - 32;

    if (*src == 1) {
        memcpy(dst, in, length - 4);
        *outLength = length - 4;
        return;
    }
    while (in != end) {
        if (control == 1) {
            value = *in;
            control = value | 0x10000;
            control |= (u32)in[1] << 8;
            in = in + 2;
        }
        if (in <= limit) {
            count = 16;
        } else {
            count = 1;
        }
        while (count-- != 0) {
            if (control & 1) {
                u32 more;
                u8* from;

                from = out;
                value = *in;
                more = in[1];
                in = in + 2;
                from -= ((value & 0xf0) << 4) | more;
                more = value & 0xf;
                *out = *from;
                out[1] = from[1];
                value = from[2];
                from = from + 3;
                out[2] = value;
                out = out + 3;
                for (; more != 0; more--) {
                    value = *from;
                    from++;
                    *out = value;
                    out++;
                }
            } else {
                value = *in;
                in++;
                *out = value;
                out++;
            }
            control = control >> 1;
        }
    }
    *outLength = out - dst;
}

int MovieUnpacker::Unpack(u8* src, int length, u8* dst) {
    int outLength;

    UnpackBytes(src, length, dst, &outLength);
    return outLength;
}
