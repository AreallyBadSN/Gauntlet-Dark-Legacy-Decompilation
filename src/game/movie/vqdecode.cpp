#include "game/movie/movienew.h"

/* The picture decoder. Open: the four unpack functions and the two palette
 * functions, mostly registers. */

extern "C" {
extern void DCInvalidateRange(void* addr, u32 nBytes);
extern void DCFlushRange(void* addr, u32 nBytes);
extern void GXInvalidateTexAll(void);
}

/* The picture format this codec makes from `input`. Without `output` only its size. */
s32 VQCodec::GetFormat(MovieBitmapHeader* input, MovieBitmapHeader* output) {
    s32 width;
    s32 height;

    if (output == NULL) {
        return 56;
    }
    memcpy(output, input, input->size);
    width = output->width;
    height = output->height;
    output->bitCount = 24;
    output->compression = 0;
    output->sizeImage = width * height * 3;
    return 0;
}

/* Can this codec turn the input into the output? */
s32 VQCodec::Query(MovieDecodeCall* call, s32 size) {
    MovieBitmapHeader* output = call->output;
    MovieBitmapHeader* input = call->input;
    int width = input->width;
    int height = input->height;
    int outWidth;
    int outHeight;

    if (width % 4 != 0 || height % 4 != 0) {
        return -2;
    }
    if (input->compression != 0x5644564d || input->bitCount != 24) { /* MVDV */
        return -2;
    }
    if (output == NULL) {
        return 0;
    }
    outWidth = output->width;
    outHeight = output->height;
    if (outWidth != width || (outHeight != height && outHeight != -height)) {
        return -2;
    }
    switch (output->compression) {
    case 0:
        if (output->bitCount != 24 && output->bitCount != 16) {
            return -2;
        }
        break;
    case 3:
        if (output->bitCount != 16) {
            return -2;
        }
        break;
    case 0x32595559: /* YUY2 */
    case 0x59565955: /* UYVY */
        if (output->bitCount != 16) {
            return -2;
        }
        break;
    default:
        return -2;
    }
    return 0;
}

s32 VQCodec::Begin(MovieBitmapHeader* input, MovieBitmapHeader* output) {
    s32 halfPixels;
    s32 size;

    width = output->width;
    height = output->height >= 0 ? output->height : -output->height;
    bitCount = output->bitCount;
    maskStride = (width + 31) / 32;
    paletteOffset = (height / 4) * maskStride;
    halfPixels = ((width / 2) * height) / 2;
    size = halfPixels + 6146;
    size += halfPixels / 8;
    size += paletteOffset;

    if (output->bitCount == 16) {
        if (output->compression == 0) {
            blueShift = 0;
            blueBits = 5;
            greenShift = 5;
            greenBits = 5;
            redShift = 10;
            redBits = 5;
        } else if (output->compression == 3) {
            blueShift = MaskShift(output->redMask);
            blueBits = MaskBits(output->redMask);
            greenShift = MaskShift(output->greenMask);
            greenBits = MaskBits(output->greenMask);
            redShift = MaskShift(output->blueMask);
            redBits = MaskBits(output->blueMask);
        }
    }

    if (chunk != NULL) {
        delete[] chunk;
    }
    chunk = new u8[size + 308];
    frame = 0;
    return 0;
}

s32 VQCodec::Begin(MovieDecodeCall* call, s32 size) {
    MovieBitmapHeader* output = call->output;
    MovieBitmapHeader* input = call->input;

    return Begin(input, output);
}

s32 VQCodec::Decode(MovieDecodeCall* call, s32 size) {
    MovieBitmapHeader* input = call->input;
    MovieBitmapHeader* output = call->output;
    u8* data = call->chunk;
    u8* dst = call->destination;

    return DecodeFrame(call->flags, input, data, output, dst);
}

s32 VQCodec::DecodeEx(MovieDecodeCall* call, s32 size) {
    MovieBitmapHeader* input = call->input;
    MovieBitmapHeader* output = call->output;
    u8* data = call->chunk;
    u8* dst = call->destination;

    return DecodeFrame(call->flags, input, data, output, dst);
}

u32 VQCodec::DecodeFrame(u32 flags, MovieBitmapHeader* input, u8* data, MovieBitmapHeader* output, u8* dst) {
    int length;
    u8 complete;
    MovieUnpacker unpacker;

    length = input->sizeImage;
    if ((int)ReadF32LE(data) > 1) {
        length = ReadF32LE(data);
        data = data + 8;
    }
    unpacker.Unpack(data, length, chunk);
    complete = ReadU16LE(chunk + 2) != 0;
    if (!complete) {
        switch (output->compression) {
        case 0:
        case 3:
            if (output->bitCount == 24) {
                return Unpack24Masked(input, data, output, dst);
            }
            if (output->bitCount == 16) {
                return Unpack16Masked(input, data, 2, output, dst);
            }
            break;
        case 0x59565955:
            return Unpack16Masked(input, data, 0, output, dst);
        case 0x32595559:
            return Unpack16Masked(input, data, 1, output, dst);
        }
    } else {
        switch (output->compression) {
        case 0:
        case 3:
            if (output->bitCount == 24) {
                return Unpack24(input, data, output, dst);
            }
            if (output->bitCount == 16) {
                return Unpack16(input, data, 2, output, dst);
            }
            break;
        case 0x59565955:
            return Unpack16(input, data, 0, output, dst);
        case 0x32595559:
            return Unpack16(input, data, 1, output, dst);
        }
    }
    return -1;
}

/* A palette entry is a block of 2 x 2 pixels. */
u32 VQCodec::Unpack24(MovieBitmapHeader* input, u8* data, MovieBitmapHeader* output, u8* dst) {
    int count;
    u8* palette;
    int rowStride;
    u8* indices;
    int i;
    int offset;

    count = ReadU16LE(chunk);
    palette = chunk + 4;
    indices = palette + count * 12;
    i = 0;
    offset = 0;
    for (; i < count; i++, offset += 12) {
        u8* entry = palette + offset;
        ToRGB(entry);
        ToRGB(entry + 3);
        ToRGB(entry + 6);
        ToRGB(entry + 9);
    }

    if (output->height < 0) {
        dst += width * (height - 1) * 3;
        rowStride = -width * 3;
    } else {
        rowStride = width * 3;
    }

    if (count > 256) {
        s32 bits;
        u8* bitBytes;
        u8 bitCount;
        int y;

        bits = *indices;
        bitBytes = indices;
        indices += (width / 2 * height / 2) / 8;
        bitCount = 0;
        y = 0;
        bitBytes++;
        for (; y < height; y += 2) {
            int x = 0;
            for (; x < width; x += 2) {
                u8* entry;

                entry = palette +
                        ((((bits >> bitCount) & 1U) << 8) | *indices) * 12;
                indices++;
                memcpy(dst, entry, 6);
                memcpy(dst + rowStride, entry + 6, 6);
                bitCount++;
                if (bitCount == 8) {
                    bits = *bitBytes;
                    bitCount = 0;
                    bitBytes++;
                }
                dst += 6;
            }
            dst += rowStride;
        }
    } else {
        int y = 0;
        for (; y < height; y += 2) {
            int x = 0;
            for (; x < width; x += 2) {
                u8* entry = palette + *indices * 12;
                indices++;
                memcpy(dst, entry, 6);
                memcpy(dst + rowStride, entry + 6, 6);
                dst += 6;
            }
            dst += rowStride;
        }
    }
    frame++;
    return 0;
}

/* The same with a mask: blocks whose bit is not set stay as they are. */
u32 VQCodec::Unpack24Masked(MovieBitmapHeader* input, u8* data, MovieBitmapHeader* output, u8* dst) {
    int count;
    int nbits;
    u8* masks;
    u8* palette;
    u8* indices;
    int i;
    int offset;
    int rowStride;

    count = ReadU16LE(chunk);
    nbits = ReadF32LE(chunk + 4);
    masks = chunk + 8;
    palette = masks + paletteOffset;
    indices = palette + count * 12;
    i = 0;
    offset = 0;
    for (; i < count; i++, offset += 12) {
        u8* entry = palette + offset;
        ToRGB(entry);
        ToRGB(entry + 3);
        ToRGB(entry + 6);
        ToRGB(entry + 9);
    }

    if (output->height < 0) {
        dst += width * (height - 1) * 3;
        rowStride = -width * 3;
    } else {
        rowStride = width * 3;
    }

    if (count > 256) {
        s32 bits;
        u8* bitBytes;
        u8 bitCount;
        int y;

        bits = *indices;
        bitBytes = indices;
        indices += (nbits + 7) / 8;
        bitCount = 0;
        y = 0;
        bitBytes++;
        for (; y < height; y += 2) {
            u8* maskRow = masks + (y / 4) * maskStride;
            int x = 0;
            for (; x < width; x += 2) {
                int b = x >> 2;
                if ((1 << (b & 7)) & maskRow[b / 8]) {
                    u8* entry;

                    entry = palette +
                            ((((bits >> bitCount) & 1U) << 8) | *indices) *
                                12;
                    indices++;
                    memcpy(dst, entry, 6);
                    memcpy(dst + rowStride, entry + 6, 6);
                    bitCount++;
                    if (bitCount == 8) {
                        bits = *bitBytes;
                        bitCount = 0;
                        bitBytes++;
                    }
                }
                dst += 6;
            }
            dst += rowStride;
        }
    } else {
        int y = 0;
        for (; y < height; y += 2) {
            u8* maskRow = masks + (y / 4) * maskStride;
            int x = 0;
            int one = 1;
            for (; x < width; x += 2) {
                int b = x >> 2;
                if ((one << (b & 7)) & maskRow[b >> 3]) {
                    u8* entry = palette + *indices * 12;
                    indices++;
                    memcpy(dst, entry, 6);
                    memcpy(dst + rowStride, entry + 6, 6);
                }
                dst += 6;
            }
            dst += rowStride;
        }
    }
    frame++;
    return 0;
}

/* Turn `count` palette entries into 16-bit pixels in place. */
static inline void PaletteTo16(VQCodec* codec, u8* palette, int count) {
    int i;
    u8* p;
    u8 sh1;
    u8 sh0;
    u8 sh2;
    int n;

    sh1 = 8 - codec->greenBits;
    sh0 = 8 - codec->redBits;
    sh2 = 8 - codec->blueBits;
    n = count * 4;
    i = 0;
    p = palette;
    for (; i < n; i++) {
        codec->ToRGB(p);
        ((u16*)palette)[i] = (((p[0] >> sh0) << codec->redShift)
                        | ((p[1] >> sh1) << codec->greenShift))
                        | ((p[2] >> sh2) << codec->blueShift);
        p += 3;
    }
}

u32 VQCodec::Unpack16(MovieBitmapHeader* input, u8* data, int mode, MovieBitmapHeader* output, u8* dst) {
    u8* p;
    int n;
    int i;
    int sh1;
    int sh0;
    int sh2;
    int off;
    u8* pal;
    u8* ip;
    int count;

    count = ReadU16LE(chunk);
    pal = chunk + 4;
    ip = pal + count * 12;
    DCInvalidateRange(dst, width * height * 2);
    switch (mode) {
    case 0:
        PaletteToYUY2(pal, count);
        break;
    case 1:
        PaletteToUYVY(pal, count);
        break;
    case 2: {
        i = 0;
        p = pal;
        off = i;
        n = count * 4;
        sh1 = (u8)(8 - greenBits);
        sh0 = (u8)(8 - redBits);
        sh2 = (u8)(8 - blueBits);
        for (; i < n; i++) {
            ToRGB(p);
            *(u16*)(pal + off) =
                (((p[0] >> sh0) << redShift)
                 | ((p[1] >> sh1) << greenShift))
                | ((p[2] >> sh2) << blueShift);
            p += 3;
            off += 2;
        }
        break;
    }
    default:
        return -1;
    }

    {
        int w;
        int dir;
        int d8;
        int row;
        int d2;
        int y;

        if (output->height < 0) {
            dir = -1;
            row = height - 1;
        } else {
            row = 0;
            dir = 1;
        }
        if (count > 0x100) {
            u8 bits;
            u8 nb;
            u8* bp;

            w = width;
            bp = ip + 1;
            d8 = dir * 8;
            bits = *ip;
            ip += ((w / 2) * height) / 2 / 8;
            width = w << 1;
            d2 = dir * 2;
            nb = 0;
            for (y = 0; y < height; y += 2) {
                u8* out;
                u8* dst2;
                int x;

                out = dst + (row & ~3) * width;
                out += (row & 3) * 8;
                dst2 = dst + (row & ~3) * width;
                dst2 += (row & 3) * 8 + d8;
                x = 0;
                do {
                    u8 idx;
                    u32 val;
                    u8* entry;

                    idx = *ip;
                    val = idx;
                    val = (val & 0xFF) | (((bits >> nb) & 1) << 8);
                    entry = pal + val * 8;
                    *(u32*)out = *(u32*)entry;
                    nb++;
                    ip++;
                    *(u32*)dst2 = *(u32*)(entry + 4);
                    if (nb == 8) {
                        bits = *bp;
                        nb = 0;
                        bp++;
                    }
                    out += (x & 4) * 6 + 4;
                    dst2 += (x & 4) * 6 + 4;
                    x += 4;
                } while (x < width);
                row += d2;
            }
            width = width / 2;
        } else {
            d8 = dir * 8;
            d2 = dir * 2;
            width <<= 1;
            for (y = 0; y < height; y += 2) {
                u8* out;
                u8* dst2;
                int x;

                out = dst + (row & ~3) * width;
                out += (row & 3) * 8;
                dst2 = dst + (row & ~3) * width;
                dst2 += (row & 3) * 8 + d8;
                x = 0;
                do {
                    u32 idx;
                    u8* entry;

                    idx = *ip;
                    ip++;
                    entry = pal + idx * 8;
                    *(u32*)out = *(u32*)entry;
                    *(u32*)dst2 = *(u32*)(entry + 4);
                    out += (x & 4) * 6 + 4;
                    dst2 += (x & 4) * 6 + 4;
                    x += 4;
                } while (x < width);
                row += d2;
            }
            width = width / 2;
        }
    }
    DCFlushRange(dst, width * height * 2);
    GXInvalidateTexAll();
    frame = frame + 1;
    return 0;
}

u32 VQCodec::Unpack16Masked(MovieBitmapHeader* input, u8* data, int mode, MovieBitmapHeader* output, u8* dst) {
    int count;
    int nbits;
    u8* hdr8;
    u8* pal;
    u8* ip;

    count = ReadU16LE(chunk);
    nbits = ReadF32LE(chunk + 4);
    hdr8 = chunk + 8;
    pal = hdr8 + paletteOffset;
    ip = pal + count * 12;
    DCInvalidateRange(dst, width * height * 2);
    switch (mode) {
    case 0:
        PaletteToYUY2(pal, count);
        break;
    case 1:
        PaletteToUYVY(pal, count);
        break;
    case 2:
        PaletteTo16(this, pal, count);
        break;
    default:
        return -1;
    }

    {
        int dir;
        int row;

        if (output->height < 0) {
            dir = -1;
            row = height - 1;
        } else {
            row = 0;
            dir = 1;
        }
        if (count > 0x100) {
            u8 bits;
            u8 nb;
            u8* bp;
            int d8;
            int d2;
            int y;

            bits = *ip;
            width <<= 1;
            bp = ip + 1;
            ip += (nbits + 7) / 8;
            d8 = dir * 8;
            d2 = dir * 2;
            nb = 0;
            for (y = 0; y < height; y += 2) {
                u8* out;
                u8* dst2;
                u8* brow;
                int x;

                out = dst + (row & ~3) * width;
                out += (row & 3) * 8;
                dst2 = out + d8;
                brow = hdr8 + (y / 4) * maskStride;
                x = 0;
                do {
                    int b;
                    int adv;

                    b = x >> 3;
                    if ((1 << (b & 7)) & brow[b / 8]) {
                        u32 idx;
                        u16 val;
                        u8* entry;

                        idx = *ip;
                        val = idx;
                        val |= ((bits >> nb) & 1) << 8;
                        entry = pal + val * 8;
                        *(u32*)out = *(u32*)entry;
                        nb++;
                        ip++;
                        *(u32*)dst2 = *(u32*)(entry + 4);
                        if (nb == 8) {
                            bits = *bp;
                            nb = 0;
                            bp++;
                        }
                    }
                    adv = (x & 4) * 6 + 4;
                    x += 4;
                    out += adv;
                    dst2 += adv;
                } while (x < width);
                row += d2;
            }
            width = width / 2;
        } else {
            int d8;
            int d2;
            int y;

            d8 = dir * 8;
            d2 = dir * 2;
            width <<= 1;
            for (y = 0; y < height; y += 2) {
                u8* out;
                u8* dst2;
                u8* brow;
                int x;

                out = dst + (row & ~3) * width;
                out += (row & 3) * 8;
                dst2 = out + d8;
                brow = hdr8 + (y / 4) * maskStride;
                x = 0;
                do {
                    int b;
                    int adv;

                    b = x >> 3;
                    if ((1 << (b & 7)) & brow[b / 8]) {
                        u32 idx;
                        u8* entry;

                        idx = *ip;
                        ip++;
                        entry = pal + idx * 8;
                        *(u32*)out = *(u32*)entry;
                        *(u32*)dst2 = *(u32*)(entry + 4);
                    }
                    adv = (x & 4) * 6 + 4;
                    x += 4;
                    out += adv;
                    dst2 += adv;
                } while (x < width);
                row += d2;
            }
            width = width / 2;
        }
    }
    DCFlushRange(dst, width * height * 2);
    GXInvalidateTexAll();
    frame = frame + 1;
    return 0;
}

s32 VQCodec::End() {
    if (chunk != NULL) {
        delete[] chunk;
    }
    chunk = NULL;
    return 0;
}

/* Turn each pair of YCbCr pixels into one YUV 4:2:2 word. */
void VQCodec::PaletteToYUY2(u8* palette, int count) {
    u32* out = (u32*)palette;
    int i;

    for (i = 0; i < count * 2; i++) {
        int u0 = palette[1] * 224 / 512 + 8;
        int u1 = palette[4] * 224 / 512 + 8;
        int v0 = palette[2] * 224 / 512;
        int v1 = palette[5] * 224 / 512;
        int y0 = palette[0] * 224 / 256 + 16;
        int y1 = palette[3] * 224 / 256 + 16;
        u32 u = u0 + u1;
        u32 v = v0 + (v1 + 16);

        out[i] = u | v << 16 | (y0 << 8 | y1 << 24);
        palette += 6;
    }
}

void VQCodec::PaletteToUYVY(u8* palette, int count) {
    u32* out = (u32*)palette;
    int i;

    for (i = 0; i < count * 2; i++) {
        int u0 = palette[1] * 224 / 512;
        int u1 = palette[4] * 224 / 512;
        int v0 = palette[2] * 224 / 512;
        int v1 = palette[5] * 224 / 512;
        int y0 = palette[0] * 224 / 256;
        int y1 = palette[3] * 224 / 256;
        u32 u;

        u1 += 8;
        u = u0 + 8;
        u += u1;
        v0 += v1;
        v0 += 16;
        out[i] = (u << 8 | (u32)v0 << 24) | ((u32)(y0 + 16) | (u32)(y1 + 16) << 16);
        palette += 6;
    }
}
