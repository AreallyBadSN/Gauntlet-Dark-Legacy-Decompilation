#ifndef GAME_MOVIE_MOVIE_H
#define GAME_MOVIE_MOVIE_H

/*
 * Shared classes of the movie player (src/game/movie). It plays .avi files with
 * vector-quantised pictures; the Xbox version uses its own WMV player instead.
 *
 * The player was several files in the original. The class name "Codec" and its
 * RTTI record are in the game twice, the data of each class starts at a
 * multiple of 8, and small functions are not expanded across the borders.
 * Inside each file the functions stand in reverse order (-inline deferred).
 * The borders of movielz.cpp, moviechunkstream.cpp and movieendian.c follow the
 * classes only; the data does not prove them.
 *
 * "MoviePlayer", "MoviePlayerBase", "VQCodec" and "Codec" are names from the
 * RTTI records in the game. All other names here are ours.
 */
#include "types.h"

extern "C" {
extern s32 gMovieAllocCount;
extern void ResetAllocTot(void);
extern void* AllocHiMem(u32 size);
extern void* memcpy(void* dst, const void* src, u32 n);
extern void* memset(void* dst, int c, u32 n);
}

/* Little-endian readers for the PC file format (movieendian.c). */
extern "C" {
u16 ReadU16LE(u8* p);
u32 ReadU32LE(u8* p);
u32 ReadF32LE(u8* p);
}

/* The public Windows BITMAPINFOHEADER. With compression 3 (BI_BITFIELDS) the
 * three colour masks follow it. */
typedef struct MovieBitmapHeader {
    /* 0x00 */ u32 size;
    /* 0x04 */ s32 width;
    /* 0x08 */ s32 height;
    /* 0x0C */ u16 planes;
    /* 0x0E */ u16 bitCount;
    /* 0x10 */ u32 compression;
    /* 0x14 */ u32 sizeImage;
    /* 0x18 */ u32 xPelsPerMeter;
    /* 0x1C */ u32 yPelsPerMeter;
    /* 0x20 */ u32 clrUsed;
    /* 0x24 */ u32 clrImportant;
    /* 0x28 */ u32 redMask;
    /* 0x2C */ u32 greenMask;
    /* 0x30 */ u32 blueMask;
} MovieBitmapHeader;

/* One request to the codec. */
typedef struct MovieDecodeCall {
    /* 0x00 */ u32 flags;
    /* 0x04 */ MovieBitmapHeader* input;
    /* 0x08 */ u8* chunk;
    /* 0x0C */ MovieBitmapHeader* output;
    /* 0x10 */ u8* destination;
} MovieDecodeCall;

class Codec {
public:
    /* 0x00 */ s32 width;
    /* 0x04 */ s32 height;
    /* 0x08 */ u32 bitCount;
    /* 0x0C */ u32 _0C[3];
    /* 0x18 */ u8* chunk;
    /* 0x1C */ u32 frame;
    /* 0x20    vtable */

    Codec();
    virtual ~Codec();
    virtual s32 Begin(MovieBitmapHeader* input, MovieBitmapHeader* output) = 0;
    virtual s32 Begin(MovieDecodeCall* call, s32 size) = 0;
    virtual s32 Decode(MovieDecodeCall* call, s32 size) = 0;
    virtual s32 DecodeEx(MovieDecodeCall* call, s32 size) = 0;
    virtual s32 End() = 0;

    void ToRGB(u8* pixel);
};

class VQCodec : public Codec {
public:
    /* 0x24 */ u32 _24;
    /* 0x28 */ s32 maskStride;
    /* 0x2C */ s32 paletteOffset;
    /* 0x30 */ u8* _30;
    /* 0x34 */ u8 blueShift;
    /* 0x35 */ u8 greenShift;
    /* 0x36 */ u8 redShift;
    /* 0x37 */ u8 blueBits;
    /* 0x38 */ u8 redBits;
    /* 0x39 */ u8 greenBits;

    VQCodec();
    virtual ~VQCodec();
    virtual s32 Begin(MovieBitmapHeader* input, MovieBitmapHeader* output);
    virtual s32 Begin(MovieDecodeCall* call, s32 size);
    virtual s32 Decode(MovieDecodeCall* call, s32 size);
    virtual s32 DecodeEx(MovieDecodeCall* call, s32 size);
    virtual s32 End();

    s32 GetFormat(MovieBitmapHeader* input, MovieBitmapHeader* output);
    s32 Query(MovieDecodeCall* call, s32 size);
    u8 MaskShift(s32 mask);
    u8 MaskBits(s32 mask);

    u32 DecodeFrame(u32 flags, MovieBitmapHeader* input, u8* data, MovieBitmapHeader* output, u8* dst);
    u32 Unpack24(MovieBitmapHeader* input, u8* data, MovieBitmapHeader* output, u8* dst);
    u32 Unpack24Masked(MovieBitmapHeader* input, u8* data, MovieBitmapHeader* output, u8* dst);
    u32 Unpack16(MovieBitmapHeader* input, u8* data, int mode, MovieBitmapHeader* output, u8* dst);
    u32 Unpack16Masked(MovieBitmapHeader* input, u8* data, int mode, MovieBitmapHeader* output, u8* dst);
    void PaletteToUYVY(u8* palette, int count);
    void PaletteToYUY2(u8* palette, int count);
};

/* Byte ring for the sound that is taken out of the file. */
class MovieRingBuffer {
public:
    /* 0x00 */ u8* buffer;
    /* 0x04 */ s32 size;
    /* 0x08 */ s32 writePos;
    /* 0x0C */ s32 readPos;

    MovieRingBuffer();
    ~MovieRingBuffer();
    void Init(int bytes);
    int Used();
    u8 Write(u8* src, int length);
    u8 Read(u8* dst, int length, u8 consume);
};

/* One RIFF list of the file: a picture and its sound. */
typedef struct MovieChunkNode {
    /* 0x00 */ struct MovieChunkNode* next;
    /* 0x04 */ u32 totalSize;
    /* 0x08 */ u32 dataOffset;
    /* 0x0C */ u32 videoFrameIndex;
    /* 0x10 */ u32 videoSize;
    /* 0x14 */ u32 audioSize;
    /* 0x18 */ u32 junkSize;
    /* 0x1C */ u32 audioByteOffset;
    /* 0x20 */ u8* videoData;
    /* 0x24 */ u8* audioData;

    u32 End() { return dataOffset + totalSize; }
} MovieChunkNode;

/* Reads the file ahead and cuts it into chunks. */
class MovieChunkStream {
public:
    /* 0x00 */ u8* buffer;             /* aligned view of rawBuffer */
    /* 0x04 */ u8* rawBuffer;
    /* 0x08 */ u8* stagingBuffer;      /* aligned view of rawStaging */
    /* 0x0C */ u8* rawStaging;
    /* 0x10 */ u32 writePos;
    /* 0x14 */ u32 highWater;
    /* 0x18 */ u32 bufferSize;
    /* 0x1C */ u32 pendingLength;      /* bytes in stagingBuffer, not copied yet */
    /* 0x20 */ u32 _20;
    /* 0x24 */ u32 _24;
    /* 0x28 */ u32 filePos;
    /* 0x2C */ u32 fileSize;
    /* 0x30 */ u32 videoFrameLimit;
    /* 0x34 */ u32 videoFrameCount;
    /* 0x38 */ u32 audioBytesProduced;
    /* 0x3C */ MovieRingBuffer audio;
    /* 0x4C */ u8 _4C;
    /* 0x50 */ MovieChunkNode* activeNode;
    /* 0x54 */ MovieChunkNode* nodePool;
    /* 0x58 */ MovieChunkNode* freeListHead;

    MovieChunkStream();
    ~MovieChunkStream();
    void Free();
    u8* At(u32 offset) { return buffer + offset; }
    u32 TagAt(u32 offset) {
        if (offset >= bufferSize) {
            return ReadF32LE(buffer);
        }
        return ReadF32LE(At(offset));
    }
    MovieChunkNode* LastNode() {
        MovieChunkNode* node = activeNode;

        while (node != NULL && node->next != NULL) {
            node = node->next;
        }
        return node;
    }
    void Close(s32 fd);
    u8 Init(u32 size, u8 hasAudio);
    void Open(s32 fd, u32 offset);
    void Read(s32 fd, u32 length);
    MovieChunkNode* GetChunk();
    u8 ReadAudio(u8* dst, u32 offset, u32 length);
    void ReleaseChunk();
};

/* Unpacker for the packed chunks (movielz.cpp). */
class MovieUnpacker {
public:
    int Unpack(u8* src, int length, u8* dst);
};

#endif
