/* All functions are exact. Still open: the first two constants. The original has
 * 0.0 before 1.0, here 1.0 comes first, so something that we don't know uses 0.0
 * before SetDrawState does. */
#include "game/movie/movie.h"
#include "dolphin/pad.h"
#include "dolphin/gx/GXVert.h"

typedef struct MovieGXColor {
    u8 r, g, b, a;
} MovieGXColor;

typedef struct MovieGXTexObj {
    u32 data[8];
} MovieGXTexObj;

#define MOVIE_GX_TRUE 1
#define MOVIE_GX_GEQUAL 6
#define MOVIE_GX_TRIANGLES 0x90
#define MOVIE_GX_VTXFMT0 0
#define MOVIE_GX_COLOR0A0 4
#define MOVIE_GX_TEXMAP0 0
#define MOVIE_GX_TF_RGB565 4
#define MOVIE_GX_CLAMP 1

extern "C" {
extern void GXInitTexObj(MovieGXTexObj* obj, void* data, u16 width, u16 height,
                         u32 format, u32 wrapS, u32 wrapT, u8 mipmap);
extern void GXLoadTexObj(MovieGXTexObj* obj, u8 map);
extern void GXSetChanMatColor(s32 channel, MovieGXColor color);
extern void GXSetZMode(u8 compareEnable, u32 compare, u8 updateEnable);
extern void GXBegin(u32 primitive, u32 format, u16 vertices);
extern void GXInvalidateTexAll(void);
extern void DCFlushRange(void* addr, u32 nBytes);
extern void SetMultiPassTextureParams(s32 stages);
extern void SetCullMode(s32 mode);
extern void SetPerspectiveMode(s32 mode);
extern void SetViewportHeight(f32 height);
extern void SetVertexFormat(s32 format);
extern void fn_800C6AB4(s32 mode);
extern PADStatus* G3DGetPadStatusBuffer(void);
extern void sysResetService(void);
extern u32 pbPulseTime(void);
extern void DEMOSwapBuffers(void);
extern void DEMODoneRender(void);

extern void adsPoll(void);
extern void AudioStreamStop(void);
extern s32 sndCmd16(s32 size);
extern s32 sndCmd17(s32 a, s32 b);
extern s32 sndCmdA(s32 volume, s32 arg1, s32 arg2, void* callback);

extern int sceLseek(int fd, int offset, int whence);
extern int sceRead(int fd, void* data, int length);
extern s32 sceClose(s32 fd);
extern u8 sceFileExists(const char* path);
extern int sceOpen(const char* path, ...);
extern void sysAssertFailed(const char* expression, const char* file, int line);

extern u8 lbl_80344A5D;
extern s32 sSeconds;
extern s32 lbl_80343B4C;
}

class MoviePlayerBase {
public:
    virtual ~MoviePlayerBase();
    virtual u8 Open(const char* name) = 0;
    virtual bool Update(u8* texture, f32 elapsed) = 0;
    virtual void Close() = 0;
};

MoviePlayerBase::~MoviePlayerBase() {}

/* The memory operators (see movienew.h). The written-out copies of the two
 * delete operators are in this file; g3d/mb_blit.c uses one of them too. The
 * game counts the open blocks and resets the high heap when the last one is
 * released. */
inline void* operator new(unsigned long size) {
    void* p;

    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

inline void* operator new[](unsigned long size) {
    void* p;

    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

void operator delete(void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}

void operator delete[](void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}

/* Sound of the running movie. */
class MovieAudioState {
public:
    /* 0x00 */ s32 command;
    /* 0x04 */ u8* buffer;
    /* 0x08 */ u32 remaining;
    /* 0x0C */ u32 offset;
    /* 0x10 */ u32 requestSize;
    /* 0x14 */ u8 active;

    MovieAudioState() {
        command = sndCmd16(0xC000);
        buffer = new u8[0xC000];
        requestSize = 0;
        offset = 0;
        remaining = 0;
        active = 0;
    }
    ~MovieAudioState() {
        AudioStreamStop();
        delete[] buffer;
    }
    void Start();
    void Pump();
};

/* The stream header of the .avi file. */
typedef struct MovieStreamHeader {
    /* 0x00 */ u32 type;
    /* 0x04 */ u32 handler;
    /* 0x08 */ u32 flags;
    /* 0x0C */ u32 _0C;
    /* 0x10 */ u16 _10;
    /* 0x12 */ u16 _12;
    /* 0x14 */ u32 scale;
    /* 0x18 */ u32 rate;
    /* 0x1C */ u32 start;
    /* 0x20 */ u32 length;
    /* 0x24 */ u32 bufferSize;
    /* 0x28 */ u32 quality;
    /* 0x2C */ u32 sampleSize;
    /* 0x30 */ u32 _30;
} MovieStreamHeader;

class MoviePlayer : public MoviePlayerBase {
public:
    /* 0x004 */ f32 playTime;
    /* 0x008 */ f32 frameInterval;
    /* 0x00C */ f32 frameRate;
    /* 0x010 */ u32 frameIndex;
    /* 0x014 */ u32 dataOffset;
    /* 0x018 */ u8 hasAudio;
    /* 0x019 */ u8 needsPrime;
    /* 0x01A */ u8 stopped;
    /* 0x01C */ s32 fd;
    /* 0x020 */ MovieChunkStream stream;
    /* 0x07C */ MovieBitmapHeader outFormat;
    /* 0x0B0 */ u32 unk0B0;
    /* 0x0B4 */ MovieStreamHeader videoHeader;
    /* 0x0E8 */ MovieStreamHeader audioHeader;
    /* 0x11C */ MovieDecodeCall decodeCall;
    /* 0x130 */ u32 unk130[8];
    /* 0x150 */ VQCodec decoder;
    /* 0x18C */ u32 unk18C;
    /* 0x190 */ MovieAudioState* audio;
    /* 0x194 */ MovieBitmapHeader fileFormat;
    /* 0x1C8 */ u32 unk1C8[2];

    MoviePlayer();
    virtual ~MoviePlayer();
    virtual u8 Open(const char* name);
    virtual bool Update(u8* texture, f32 elapsed);
    virtual void Close();

    u8 ReadHeader(u8* header);
    u8 ReadAudio(u8* dst, u32 offset, u32 length) { return stream.ReadAudio(dst, offset, length); }
};

static u8 sFrameTimeReset;
s32 gMovieAllocCount;
static MoviePlayer* sPlayer;
static MovieGXTexObj sTexture;
static u8 sAudioCallback[24];

MoviePlayer::MoviePlayer() {
    fd = 0;
    audio = NULL;
}

MoviePlayer::~MoviePlayer() {
    if (fd != 0) {
        sceClose(fd);
    }
    if (audio != NULL) {
        AudioStreamStop();
        delete audio;
    }
}

/* Read the head of the .avi file. */
u8 MoviePlayer::ReadHeader(u8* header) {
    u8* data;
    u8* size;
    u8* format;
    u8* list;
    u8* sound;
    int offset;
    int next; /* the second stream */

    hasAudio = 0;
    if (ReadF32LE(header) != 0x46464952 || ReadF32LE(header + 8) != 0x20495641) { /* RIFF, AVI */
        return 0;
    }
    offset = ReadF32LE(header + 0x1C) + 0x20;
    data = header + offset;
    if (ReadF32LE(data) != 0x5453494C) { /* LIST */
        return 0;
    }
    next = offset + ReadF32LE(data + 4) + 8;
    offset += 0x10;
    data = (size = header + offset) + 4;
    if (ReadF32LE(data) != 0x73646976) { /* vids */
        return 0;
    }
    videoHeader.type = ReadF32LE(data);
    videoHeader.handler = ReadF32LE(data + 4);
    videoHeader.flags = ReadF32LE(data + 8);
    videoHeader._0C = ReadF32LE(data + 0xC);
    videoHeader._10 = ReadU16LE(data + 0x10);
    videoHeader._12 = ReadU16LE(data + 0x12);
    videoHeader.scale = ReadF32LE(data + 0x14);
    videoHeader.rate = ReadF32LE(data + 0x18);
    videoHeader.start = ReadF32LE(data + 0x1C);
    videoHeader.length = ReadF32LE(data + 0x20);
    videoHeader.bufferSize = ReadF32LE(data + 0x24);
    videoHeader.quality = ReadF32LE(data + 0x28);
    videoHeader.sampleSize = ReadF32LE(data + 0x2C);
    videoHeader._30 = ReadF32LE(data + 0x30);
    offset += ReadF32LE(size);
    if (ReadF32LE(header + offset + 4) != 0x66727473) { /* strf */
        return 0;
    }
    format = header + (offset + 0xC);
    fileFormat.size = ReadF32LE(format);
    fileFormat.width = ReadU32LE(format + 4);
    fileFormat.height = ReadU32LE(format + 8);
    fileFormat.planes = ReadU16LE(format + 0xC);
    fileFormat.bitCount = ReadU16LE(format + 0xE);
    fileFormat.compression = ReadF32LE(format + 0x10);
    fileFormat.sizeImage = ReadF32LE(format + 0x14);
    fileFormat.xPelsPerMeter = ReadU32LE(format + 0x18);
    fileFormat.yPelsPerMeter = ReadU32LE(format + 0x1C);
    fileFormat.clrUsed = ReadF32LE(format + 0x20);
    fileFormat.clrImportant = ReadF32LE(format + 0x24);
    fileFormat.redMask = ReadF32LE(format + 0x28);
    fileFormat.greenMask = ReadF32LE(format + 0x2C);
    fileFormat.blueMask = ReadF32LE(format + 0x30);
    list = header + next;
    if (ReadF32LE(list) == 0x5453494C && ReadF32LE(list + 0x14) == 0x73647561) { /* LIST, auds */
        sound = list + 0x14;
        hasAudio = 1;
        audioHeader.type = ReadF32LE(sound);
        audioHeader.handler = ReadF32LE(sound + 4);
        audioHeader.flags = ReadF32LE(sound + 8);
        audioHeader._0C = ReadF32LE(sound + 0xC);
        audioHeader._10 = ReadU16LE(sound + 0x10);
        audioHeader._12 = ReadU16LE(sound + 0x12);
        audioHeader.scale = ReadF32LE(sound + 0x14);
        audioHeader.rate = ReadF32LE(sound + 0x18);
        audioHeader.start = ReadF32LE(sound + 0x1C);
        audioHeader.length = ReadF32LE(sound + 0x20);
        audioHeader.bufferSize = ReadF32LE(sound + 0x24);
        audioHeader.quality = ReadF32LE(sound + 0x28);
        audioHeader.sampleSize = ReadF32LE(sound + 0x2C);
        audioHeader._30 = ReadF32LE(sound + 0x30);
    }
    return 1;
}

u8 MoviePlayer::Open(const char* name) {
    u8 headerStorage[4128];
    u8* header;
    const char* selected;
    s32 offset;

    header = headerStorage;
    header += (32 - ((u32)header & 31)) & 31;
    playTime = 0.0f;
    frameIndex = 0;
    if (fd != 0) {
        sceClose(fd);
        fd = 0;
    }
    if (audio != NULL) {
        AudioStreamStop();
        delete audio;
        audio = NULL;
    }

    selected = name;
    if (!sceFileExists(selected)) {
        char path[256] = "Gauntlet/VQMovies/@";
        static const char defaultPath[] = "Gauntlet/VQMovies/midway.avi"; /* not used */
        char* end; /* not used */
        s32 i = 0;
        s32 j;

        while (path[i] != '@') {
            i++;
        }
        for (j = 0; name[j] != '\0'; j++, i++) {
            path[i] = name[j];
        }
        path[i] = '.';
        path[i + 1] = 'a';
        path[i + 2] = 'v';
        path[i + 3] = 'i';
        path[i + 4] = '\0';
        selected = path;
        if (!sceFileExists(selected)) {
            selected = "Gauntlet/VQMovies/KnotVQ.avi";
            if (!sceFileExists(selected)) {
                sysAssertFailed(name, "MoviePlayer.cpp", 192);
                return 0;
            }
        }
    }

    fd = sceOpen(selected, 1);
    sceRead(fd, header, 4096);
    if (!ReadHeader(header)) {
        return 0;
    }

    frameRate = (f64)videoHeader.rate / (f64)videoHeader.scale;
    frameInterval = 1.0f / frameRate;

    dataOffset = 0;
    for (offset = 0; offset < 4096; offset += 4) {
        if (ReadF32LE(header + offset) == 0x4B4E554A) { /* JUNK */
            dataOffset = offset + 4;
            break;
        }
    }
    if (dataOffset != 0) {
        dataOffset = 0;
        for (; offset < 4096; offset += 4) {
            if (ReadF32LE(header + offset) == 0x69766F6D) { /* movi */
                dataOffset = offset + 4;
                break;
            }
        }
    }
    if (dataOffset == 0) {
        dataOffset = 2048;
    }

    sceLseek(fd, dataOffset, 0);
    decoder.GetFormat(&fileFormat, &outFormat);
    outFormat.bitCount = 16;
    outFormat.compression = 3;
    outFormat.redMask = 0xF800;
    outFormat.greenMask = 0x07E0;
    outFormat.blueMask = 0x001F;
    outFormat.sizeImage = outFormat.width * outFormat.height * 2;
    outFormat.height = -outFormat.height;
    decodeCall.input = &fileFormat;
    decodeCall.output = &outFormat;

    if (decoder.Query(&decodeCall, 0) != 0) {
        return 0;
    }
    ((Codec*)&decoder)->Begin(&decodeCall, 0);
    stream.Init(0x80000, hasAudio);
    stream.Open(fd, dataOffset);
    stream.videoFrameLimit = videoHeader.length;
    needsPrime = 1;
    stopped = 0;
    sFrameTimeReset = 0;
    return 1;
}

inline void MovieAudioState::Start() {
    active = sPlayer->ReadAudio(buffer, 0, 0xC000);
    if (active) {
        offset = 0xC000;
        remaining = 0xC000;
        remaining -= sndCmd17((s32)buffer, 0x6000);
        remaining -= sndCmd17((s32)(buffer + 0x6000), 0x6000);
        Pump();
        sndCmdA(lbl_80343B4C, 0, 1, sAudioCallback);
    }
}

/* Show the next picture when its time has come, and start the sound. */
bool MoviePlayer::Update(u8* texture, f32 elapsed) {
    u32 frame;
    MovieChunkNode* chunk;

    if (fd == 0 || stopped) {
        return FALSE;
    }
    if (sFrameTimeReset) {
        elapsed = 0.0f;
        sFrameTimeReset = 0;
    }
    if (elapsed > 0.05f) {
        elapsed = 1.0f / 60.0f;
    }

    stream.Read(fd, 0xA000);
    if (needsPrime) {
        if (hasAudio) {
            audio = new MovieAudioState;
            audio->Start();
        }
        needsPrime = 0;
    } else {
        playTime += elapsed;
    }

    frame = playTime / frameInterval;
    if (frame > frameIndex) {
        ++frameIndex;
        chunk = stream.GetChunk();
        while (chunk != NULL && chunk->videoData == NULL) {
            stream.ReleaseChunk();
            chunk = stream.GetChunk();
        }
        if (chunk == NULL) {
            return frameIndex < videoHeader.length;
        }
        if (texture == NULL) {
            stream.ReleaseChunk();
            return TRUE;
        }
        fileFormat.sizeImage = chunk->videoSize;
        decodeCall.chunk = chunk->videoData;
        decodeCall.destination = texture;
        ((Codec*)&decoder)->DecodeEx(&decodeCall, 0);
        stream.ReleaseChunk();
    }
    return TRUE;
}

void MoviePlayer::Close() {
    if (audio != NULL) {
        AudioStreamStop();
        delete audio;
        audio = NULL;
    }
    ((Codec*)&decoder)->End();
    stream.Close(fd);
    if (fd != 0) {
        sceClose(fd);
    }
    fd = 0;
}

static inline void SetDrawState() {
    MovieGXColor color;

    color.r = 255;
    color.g = 255;
    color.b = 255;
    color.a = 255;
    SetMultiPassTextureParams(0);
    SetCullMode(0);
    SetPerspectiveMode(0);
    SetViewportHeight(1.0f);
    SetVertexFormat(2);
    fn_800C6AB4(1);
    GXInvalidateTexAll();
    GXLoadTexObj(&sTexture, MOVIE_GX_TEXMAP0);
    GXSetChanMatColor(MOVIE_GX_COLOR0A0, color);
    GXSetZMode(MOVIE_GX_TRUE, MOVIE_GX_GEQUAL, MOVIE_GX_TRUE);
}

/* Play one movie. A button ends it.
 * Not proven: `unused`. The original has 40 bytes of locals there that no
 * instruction touches. */
extern "C" void PlayVQMovie(const char* name) {
    u8* texture;
    s32 height;
    s32 size;
    s32 oneBits;
    s32 shifts;
    s32 textureBytes;
    s32 stopCount = 0;
    u32 lastTime;
    u32 now;
    s32 i;
    f32 texV;
    f32 elapsed;
    PADStatus* pads;
    u32 unused[10];
    PADStatus previousPads[4];

    sPlayer = new MoviePlayer[1];
    sPlayer->Open(name);

    if (sPlayer->fileFormat.width != 512) {
        sPlayer->Close();
        delete[] sPlayer;
        ResetAllocTot();
        return;
    }

    /* Textures need a power of two. */
    size = sPlayer->fileFormat.height;
    height = size;
    for (oneBits = 0, shifts = 0; size != 0; size >>= 1) {
        shifts++;
        if (size & 1) {
            oneBits++;
        }
    }
    size = height;
    if (oneBits > 1) {
        size = 1 << shifts;
    }

    texV = (f32)height / (f32)size;
    textureBytes = sPlayer->fileFormat.width * size * 2;
    texture = new u8[textureBytes];
    memset(texture, 0, textureBytes);
    GXInitTexObj(&sTexture, texture, sPlayer->fileFormat.width, size,
                 MOVIE_GX_TF_RGB565, MOVIE_GX_CLAMP, MOVIE_GX_CLAMP, 0);
    SetDrawState();

    pads = G3DGetPadStatusBuffer();
    for (i = 0; i < 4; i++) {
        previousPads[i] = pads[i];
    }
    pbPulseTime();
    lastTime = sSeconds;
    elapsed = 0.0f;
    while (stopCount < 3 && sPlayer->Update(texture, elapsed)) {
        if (stopCount != 0) {
            stopCount++;
        }

        if (lbl_80344A5D != 0) {
            SetDrawState();
            lbl_80344A5D = 0;
        }

        sysResetService();
        for (i = 0; i < 4; i++) {
            if (pads[i].err == 0 && previousPads[i].err == 0 &&
                pads[i].button != 0 && previousPads[i].button == 0) {
                stopCount++;
                SetDrawState();
            }
            previousPads[i] = pads[i];
        }

        DCFlushRange(texture, textureBytes);
        DEMOSwapBuffers();
        GXBegin(MOVIE_GX_TRIANGLES, MOVIE_GX_VTXFMT0, 6);
        GXPosition3f32(-1.0f, -1.0f, -0.5f);
        GXTexCoord2f32(0.0f, texV);
        GXPosition3f32(1.0f, -1.0f, -0.5f);
        GXTexCoord2f32(1.0f, texV);
        GXPosition3f32(1.0f, 1.0f, -0.5f);
        GXTexCoord2f32(1.0f, 0.0f);
        GXPosition3f32(1.0f, 1.0f, -0.5f);
        GXTexCoord2f32(1.0f, 0.0f);
        GXPosition3f32(-1.0f, 1.0f, -0.5f);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition3f32(-1.0f, -1.0f, -0.5f);
        GXTexCoord2f32(0.0f, texV);
        DEMODoneRender();
        GXSetZMode(MOVIE_GX_TRUE, MOVIE_GX_GEQUAL, MOVIE_GX_TRUE);

        sPlayer->audio->Pump();

        pbPulseTime();
        now = sSeconds;
        elapsed = (f32)(now - lastTime) / 1000.0f;
        lastTime = now;
    }

    sPlayer->Close();
    delete[] texture;
    delete[] sPlayer;
    ResetAllocTot();
}

/* Hand the next part of the sound to the sound chip. */
void MovieAudioState::Pump() {
    u32 request;

    if (active) {
        adsPoll();
        if (remaining != 0) {
            remaining -= sndCmd17((s32)(buffer + requestSize) - remaining, remaining);
        }
        if (remaining == 0) {
            request = sPlayer->audioHeader.length - offset;
            if (request > 0xC000) {
                request = 0xC000;
            }
            requestSize = request;
            if (sPlayer->ReadAudio(buffer, offset, requestSize)) {
                remaining = requestSize;
                offset += requestSize;
            }
        }
    }
}
