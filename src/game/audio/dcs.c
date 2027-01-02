/*
 * DCS: the sound driver. It loads banks of sounds into ARAM, plays them on the
 * AX voices, follows chains of samples and lowers the other voices while a
 * loud one plays ("duck"). dcsdrv.c calls it with the commands of the game;
 * the dcsAram functions are also used by game/sys/memcard.c.
 *
 * Built with -inline auto,deferred: the compiler writes the functions in the
 * reverse of the order they have here, which is the order of the Xbox build's
 * BANK.OBJ. Most names come from the Xbox symbols, assigned by order, size and
 * use. samplePlayOnVoice and SetChannelVolume are less certain: they differ
 * from the Xbox in place and arguments.
 *
 * Made-up names: cheat_last, cheat_step, cheat_repeats, cheat_code,
 * dcsSampleReq, dcsAramReq, the dcsAram functions, the callbacks, MemBlk,
 * MemPool, the macros and the locals. gPadPools is a guess from its place
 * beside the other values of BankInit. Locals that are set and never read
 * (voices, samples, vpbs and the like) only fill stack places; what they
 * really were is not known.
 */
#include "types.h"
#include "dolphin/ax.h"
#include "game/dcs.h"
#include "game/sndvoice.h"

/* The pan triangle waves are in [-255, 256], so abs never receives INT_MIN.
 * MWCC's integer intrinsic has the standard abs fallback on other compilers. */
#ifdef __MWERKS__
extern int __abs(int value);
#else
#ifdef __cplusplus
extern "C" int abs(int value);
#else
extern int abs(int value);
#endif
#define __abs abs
#endif

typedef void (*ARQCallback)(u32 request);

typedef struct ARQRequest {
    struct ARQRequest* next;
    u32 owner;
    u32 type;
    u32 priority;
    u32 source;
    u32 destination;
    u32 length;
    ARQCallback callback;
} ARQRequest;

typedef struct MemBlk {
    u32 addr;
    u32 size;
    struct MemBlk* prev;
    struct MemBlk* next;
} MemBlk;

typedef struct MemPool {
    MemBlk* primary;
    MemBlk* secondary;
    s32 alignmentShift;
} MemPool;

typedef struct Sample {
    MemBlk memSPU;
    MemBlk memEE;
    u32 pitchBase; /* 0: not in use */
    u32 size;
    u16 Coefficients[16];
    u16 Pred_Scale;
} Sample;

typedef struct Bank {
    s32 i; /* first chain */
    s32 n; /* number of chains */
} Bank;

typedef struct Voice {
    s16 vol;
    s16 pan;
    u16 duck;
    u16 unused;
    s32 pri;
    s32 NextChainIndex;
    Sample* sample;
} Voice;

typedef struct DcsVagExtraHeader {
    u32 words[24];
} DcsVagExtraHeader;

#define MAX_BANKS 16
#define MAX_SAMPLES 2048
#define MAX_CHAINS 2048
#define MAX_CHAIN_LINKS 10240
#define MAX_VOICES 12

#define DCS_SWAP32(value)                                                     \
    (((value) << 24) | (((value) << 8) & 0x00FF0000) |                       \
     ((value) >> 24) | (((value) >> 8) & 0x0000FF00))

extern int printf(const char* format, ...);
extern int strncmp(const char* lhs, const char* rhs, u32 length);
extern void* memcpy(void* dst, const void* src, u32 length);
extern void* memmove(void* dst, const void* src, u32 length);
extern u32 FileBufGet(void* file, void* destination, s32 length);
extern void* FileBufStart(void* descriptor);
extern s32 FileBufReopen(void* file);
extern s32 FileBufClose(void* file);
extern void FileBufAsync(void* file, s32 async);

extern u32 pool_new(MemPool* pool);
extern MemBlk* pool_alloc(MemPool* pool, MemBlk* node);
extern void pool_free(MemPool* pool, MemBlk* node);
extern s32 pool_dispose(MemPool* pool, u32 address, u32 size, s32 alignment);
extern s32 pool_dispose_and_alloc(MemPool* pool, MemBlk* node, s32 size);
extern s32 pool_alloc_at(MemPool* pool, MemBlk* node, s32 size, u32 address);
extern s32 pool_garbage_collect(MemPool* pool, s32 (*gapCallback)());
extern void listVerifyHook(void);
extern void dcsMemLockTag(s32 slot, u32 tag);
extern s32 dcsMemLock();
extern s32 dcsMemUnlock(s32 channel);

extern u32 BytesFree(void);
extern void* AllocHiMem();
extern void ResetAllocTot(void);
extern void DCFlushRange(void* address, u32 length);
extern void DCInvalidateRange(void* address, u32 length);
extern void ARQPostRequest(ARQRequest* request, u32 owner, u32 type,
                           u32 priority, u32 source, u32 destination,
                           u32 length, ARQCallback callback);

extern AXVPB* sVoice[14];

static Bank gBank[MAX_BANKS];
static Sample gSample[MAX_SAMPLES];
static u16 sChainStarts[MAX_CHAINS];
static u16 sChainLinks[MAX_CHAIN_LINKS];
static MemPool poolSPU;
static Voice gVoice[MAX_VOICES];
static ARQRequest dcsSampleReq;
static ARQRequest dcsAramReq;

static s32 bank_z;
static s32 sample_z;
static s32 sNumChains;
static s32 sNumChainLinks;
static s32 gPadPools;
static s32 gVolDuck;
static s32 gCancelLoad;
static u32 pitchSkew;
static s32 iSampleFree;
static volatile u8 dcsSampleBusy;
static volatile u8 dcsAramBusy;
static s32 voice;
static s32 iFixup;
static u32 cheat_last;
static u32 cheat_step;
static u32 cheat_repeats;
static u32 gIntVoice;
static s32 gVolDuckScale = 0x100;

static s32 VagParseHeader(void* file, u32* header, Sample* sample) {
    s32 result;
    u32 word;

    result = 0;
    word = header[0];
    {
        char signature[4];
        signature[0] = (s8)(word >> 24);
        signature[1] = (word >> 16) & 0xFF;
        signature[2] = (word >> 8) & 0xFF;
        signature[3] = word & 0xFF;
        sample->Pred_Scale = 0;

        if (strncmp(signature, "pGAV", 4) == 0) {
            sample->memSPU.size = sample->size = DCS_SWAP32(header[3]);
            sample->pitchBase = (DCS_SWAP32(header[4]) << 12) / 48000;
            header[1] = DCS_SWAP32(header[1]);
        } else if (strncmp(signature, "VAGp", 4) == 0) {
            sample->memSPU.size = sample->size = header[3];
            sample->pitchBase = (header[4] << 12) / 48000;
        } else {
            printf("DCSERROR: ");
            printf("VagParseHeader NOT A VAG!\n");
            sample->pitchBase = 0;
            result = -1;
            sample->size = 0;
            sample->memSPU.size = 0;
        }
    }

    if (header[1] == 0x28) {
        DcsVagExtraHeader extraHeader;
        if (FileBufGet(file, &extraHeader, 96) != 96) {
            result = -1;
        }
        memcpy(sample->Coefficients, (u8*)&extraHeader + 28, 32);
        sample->Pred_Scale = *(u16*)((u8*)&extraHeader + 62);
    } else if (header[1] == 0x29) {
        sample->Pred_Scale = 1;
    }
    return result;
}

static s32 BankParseHeader(u32* header, s32* byteSwapped, u32* version) {
    char signature[4];
    s32 result;
    u32 word;

    result = 0;
    word = header[0];
    signature[0] = (s8)(word >> 24);
    signature[1] = (word >> 16) & 0xFF;
    signature[2] = (word >> 8) & 0xFF;
    signature[3] = word & 0xFF;

    if (strncmp(signature, "VBNK", 4) == 0) {
        *byteSwapped = 1;
    } else if (strncmp(signature, "KNBV", 4) == 0) {
        *byteSwapped = 0;
    } else {
        printf("DCSERROR: ");
        printf("BankReadHeader NOT A BANK!\n");
        *byteSwapped = 0;
        result = -1;
        *version = 0;
    }

    if (result >= 0) {
        *version = header[2] & 0xFFFF;
        printf("DCS: ");
        printf("Bank type %d.%03d,  made with VAGBANK v%d.%03d\n",
               (header[2] >> 8) & 0xFF,
               header[2] & 0xFF, header[2] >> 24,
               (header[2] >> 16) & 0xFF);
    }
    return result;
}

static s32 BankReadHeader(void* file, u32* header) {
    char signature[4];
    s32 result;
    s32 byteSwapped;
    u32 word;

    result = 0;
    byteSwapped = 0;
    if (FileBufGet(file, header, 16) != 16) {
        printf("DCSERROR: ");
        printf("No BANK header found\n");
        result = -1;
    } else {
        word = header[0];
        signature[0] = (s8)(word >> 24);
        signature[1] = (word >> 16) & 0xFF;
        signature[2] = (word >> 8) & 0xFF;
        signature[3] = word & 0xFF;
        if (strncmp(signature, "VBNK", 4) == 0) {
            byteSwapped = 1;
        } else if (strncmp(signature, "KNBV", 4) == 0) {
            byteSwapped = 0;
        } else {
            printf("DCSERROR: ");
            printf("BankReadHeader NOT A BANK!\n");
            result = -2;
        }
    }

    if (result >= 0) {
        if (byteSwapped != 0) {
            header[1] = DCS_SWAP32(header[1]);
            header[2] = DCS_SWAP32(header[2]);
            header[3] = DCS_SWAP32(header[3]);
        }
        if ((s32)header[3] > 0x4FF) {
            printf("DCSERROR: ");
            printf("BankReadHeader TOO MANY CALLS: 0x%04x > 0x4FF", header[3]);
            result = -5;
        } else {
            switch (header[2] & 0xFFFF) {
            case 0x106:
                if ((s32)FileBufGet(file, header + 4, 4) != 4) {
                    printf("DCSERROR: ");
                    printf("Incomplete BANK header found\n");
                    result = -3;
                } else if (byteSwapped != 0) {
                    header[4] = DCS_SWAP32(header[4]);
                }
                break;
            case 0x100:
                if ((s32)header[1] != (s32)(header[3] * 16)) {
                    printf("DCSERROR: ");
                    printf("BankReadHeader BAD SIZE for call list");
                    result = -4;
                }
                header[4] = -1;
                break;
            default:
                printf("DCSERROR: ");
                printf("Unknown BANK version");
                result = -5;
                break;
            }
        }
    }
    return result;
}

s32 voiceInUse(s32 channel) {
    s32 result = 0;

    if (gVoice[channel].NextChainIndex >= 0 || gVoice[channel].duck != 0) {
        result = 1;
    } else if (sVoice[channel]->pb.state != 0) {
        result = 1;
    }
    return result;
}

void SetChannelVolume(s32 channel) {
    Voice* info = &gVoice[channel];
    s32 volume = info->vol;
    Sample* sample = info->sample;
    AXVPB** vpbs = sVoice;
    u16 master;
    u16 excess;

    volume = volume < 0 ? 0 : volume;
    master = excess = volume * 0x3FFF / 0xFF;
    if (master > 0x3FFF) {
        excess -= 0x3FFF - master;
        master = 0x3FFF;
    }
    if (excess > 0x3FFF) {
        master -= 0x3FFF - excess;
    }

    sndVoiceSetVolume(
        sVoice[channel], __abs(0x100 - ((info->pan + 0x100) & 0x1FF)) >> 1);
    sndVoiceSetPan(
        sVoice[channel], __abs(0x100 - ((info->pan + 0x180) & 0x1FF)) >> 1);
    dcsVoiceSetMaster(channel, master, master);
}

void dcsVoiceSetMaster(s32 channel, s32 left, s32 right) {
    s32 master;
    u32 bit;
    u32 rest;

    if ((u32)left == 0x3FFF) {
        master = 0;
    } else if (left == 0) {
        master = -1000;
    } else {
        bit = 0x2000;
        master = -30;
        while ((left & bit) == 0) {
            bit >>= 1;
            master -= 30;
        }
        rest = (left - bit) * 30;
        master += ((bit >> 1) + rest) / bit;
    }
    sndVoiceSetMaster(sVoice[channel], master);
}

s32 samplePlayOnVoice(s32 channel) {
    Voice* info = &gVoice[channel];
    s32 volume = info->vol;
    u16 master;
    u16 excess;
    AXVPB** voiceSlot;
    Sample* sample = info->sample;
    f32 ratio;
    union {
        u64 align;
        u16 values[8];
    } src;

    if (volume < 0) {
        volume = 0;
    }
    master = excess = volume * 0x3FFF / 0xFF;
    if (master > 0x3FFF) {
        excess -= 0x3FFF - master;
        master = 0x3FFF;
    }
    if (excess > 0x3FFF) {
        master -= 0x3FFF - excess;
    }

    voiceSlot = &sVoice[channel];
    sndVoiceSetVolume(
        *voiceSlot, __abs(0x100 - ((info->pan + 0x100) & 0x1FF)) >> 1);
    sndVoiceSetPan(
        *voiceSlot, __abs(0x100 - ((info->pan + 0x180) & 0x1FF)) >> 1);
    dcsVoiceSetMaster(channel, master, master);

    ratio = (f32)(((sample->pitchBase << pitchSkew) * 48000) >> 12) /
            32000.0f;
    src.values[0] = (u16)(s32)ratio;
    ratio -= (f32)(s32)ratio;
    src.values[1] = (u16)(s32)(65536.0 * ratio);
    src.values[2] = 0;
    src.values[3] = 0;
    src.values[4] = 0;
    src.values[5] = 0;
    src.values[6] = 0;
    AXSetVoiceSrc(*voiceSlot, (AXPBSRC*)src.values);
    AXSetVoiceState(*voiceSlot, 1);
    return 1;
}

static void dcsSampleCallback(u32 request) {
    dcsSampleBusy = 0;
}

static void dcsAramCallback(u32 request) {
    dcsAramBusy = 0;
}

void dcsAramRead(u32 aramSource, void* destination, u32 length) {
    dcsAramBusy = 1;
    DCFlushRange(destination, length);
    ARQPostRequest(&dcsAramReq, 0, 1, 1, aramSource, (u32)destination,
                   length, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
    DCInvalidateRange(destination, length);
}

void dcsAramWrite(void* source, u32 aramDestination, u32 length) {
    dcsAramBusy = 1;
    DCFlushRange(source, length);
    ARQPostRequest(&dcsAramReq, 0, 0, 1, (u32)source, aramDestination,
                   length, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
}

void dcsAramWriteTop(void* source, u32 length) {
    u32 aramDestination;

    dcsAramBusy = 1;
    aramDestination = 0x1000000 - length;
    DCFlushRange(source, length);
    ARQPostRequest(&dcsAramReq, 0, 0, 1, (u32)source, aramDestination,
                   length, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
}

void dcsAramReadTop(void* destination, u32 length) {
    u32 aramSource;

    dcsAramBusy = 1;
    aramSource = 0x1000000 - length;
    DCFlushRange(destination, length);
    ARQPostRequest(&dcsAramReq, 0, 1, 1, aramSource, (u32)destination,
                   length, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
    DCInvalidateRange(destination, length);
}

static s32 sampleInUse(Sample* sample) {
    s32 found = 0;
    s32 i;

    for (i = 0; i < MAX_VOICES; i++) {
        if (voiceInUse(i) && gVoice[i].sample == sample) {
            found = 1;
            break;
        }
    }
    return found;
}

static s32 sampleAlloc(void) {
    if (iSampleFree >= MAX_SAMPLES) {
        return -1;
    }
    while (gSample[iSampleFree].pitchBase != 0) {
        if (++iSampleFree >= MAX_SAMPLES) {
            return -1;
        }
    }
    return iSampleFree;
}

static void sampleFree(s32 i) {
    Sample* sample;

    if (i >= 0 && i < MAX_SAMPLES) {
        sample = &gSample[i];
        if (sample->pitchBase != 0) {
            if (sample->memSPU.addr != 0) {
                pool_alloc(&poolSPU, &sample->memSPU);
            }
            sample->pitchBase = 0;
            sample->Pred_Scale = 0;
        }
        if (iSampleFree > i) {
            iSampleFree = i;
        }
    }
}

static s32 sampleSpuToEE(Sample* sample, s32 arg) {
    Sample* p = sample;
    MemBlk* stagingNode = &p->memEE;

    if (sampleInUse(sample)) {
        return -1;
    }
    if (BytesFree() < ((p->memSPU.size + 63) & ~63)) {
        return -2;
    }
    stagingNode->addr = (u32)AllocHiMem((p->memSPU.size + 63) & ~63, p->memSPU.size);
    stagingNode->size = (p->memSPU.size + 63) & ~63;
    stagingNode->prev = stagingNode;
    stagingNode->next = stagingNode;
    DCFlushRange((void*)stagingNode->addr, p->memSPU.size);
    dcsSampleBusy = 1;
    ARQPostRequest(&dcsSampleReq, 0, 1, 1, p->memSPU.addr, stagingNode->addr, p->memSPU.size, dcsSampleCallback);
    while (dcsSampleBusy != 0) {
    }
    DCInvalidateRange((void*)stagingNode->addr, p->memSPU.size);
    return 0;
}

static s32 sampleEEToSpu(MemBlk* node, u32 address) {
    MemPool* pool = &poolSPU;
    MemBlk* spu;
    s32 result;

    spu = (MemBlk*)((u8*)node + ((u8*)&gSample[0].memSPU - (u8*)&gSample[0].memEE));
    if (address != 0) {
        pool_alloc_at(pool, spu, node->size, address);
    } else {
        pool_dispose_and_alloc(pool, spu, node->size);
    }
    if (spu->addr == 0) {
        result = -2;
    } else {
        DCFlushRange((void*)node->addr, node->size);
        dcsSampleBusy = 1;
        ARQPostRequest(&dcsSampleReq, 0, 0, 1, node->addr, spu->addr, node->size,
                       dcsSampleCallback);
        while (dcsSampleBusy != 0) {
        }
        result = 0;
    }
    return result;
}

static s32 sampleSpuToSpu(Sample* sample, u32 address) {
    s32 result;
    MemBlk* node = &sample->memEE;
    Sample* s = sample;

    sampleSpuToEE(sample, 0);
    pool_alloc(&poolSPU, &sample->memSPU);
    result = sampleEEToSpu(node, address);
    node->addr = 0;
    node->size = 0;
    ResetAllocTot();
    return result;
}

static void duck_verify(void) {
    if (gVolDuck != 0) {
        printf("DCSERROR: ");
        printf("Duck nonzero (%d) -- resetting\n", gVolDuck);
        gVolDuck = 0;
    }
}

static s32 voiceDuck(s32 duck) {
    Voice* v;
    s32 i;

    duck = (duck * gVolDuckScale) >> 8;
    gVolDuck += duck;
    for (i = 0; i < MAX_VOICES; i++) {
        if (voiceInUse(i)) {
            v = &gVoice[i];
            v->vol -= duck;
            SetChannelVolume(i);
        }
    }
    return 0;
}

s32 voicePlayNextSample(s32 channel) {
    u16 link;
    AXPBADDR addr;
    s32 i;
    Voice* voices = gVoice;
    Sample* samples = gSample;
    AXVPB** vpbs = sVoice;
    u32 start;
    u32 end;
    s32 chain = gVoice[channel].NextChainIndex;
    AXPBADPCM adpcm;
    Sample* sample;

    gVoice[channel].NextChainIndex = -1;
    if (chain < 0) {
        if (gVoice[channel].duck != 0) {
            voiceDuck(-(s32)gVoice[channel].duck);
        }
        gVoice[channel].duck = 0;
    } else {
        link = sChainLinks[chain];
        sample = &gSample[link & 0xFFF];
        gVoice[channel].sample = sample;
        for (i = 0; i < 8; i++) {
            adpcm.a[i][0] = sample->Coefficients[i * 2];
            adpcm.a[i][1] = sample->Coefficients[i * 2 + 1];
        }
        adpcm.gain = 0;
        adpcm.yn1 = 0;
        adpcm.yn2 = 0;
        adpcm.pred_scale = sample->Pred_Scale;
        AXSetVoiceAdpcm(sVoice[channel], &adpcm);

        start = sample->memSPU.addr * 2 + 2;
        end = (sample->memSPU.addr + sample->size) * 2 - 1;
        addr.format = 0;
        addr.loopFlag = 0;
        addr.loopAddressHi = start >> 16;
        addr.loopAddressLo = start;
        addr.endAddressHi = end >> 16;
        addr.endAddressLo = end;
        addr.currentAddressHi = start >> 16;
        addr.currentAddressLo = start;
        AXSetVoiceAddr(sVoice[channel], &addr);
        AXSetVoiceSrcType(sVoice[channel], AX_SRC_TYPE_LINEAR);

        if (samplePlayOnVoice(channel)) {
            pool_free(&poolSPU, &sample->memSPU);
            if ((link & 0x2000) != 0) {
                while ((sChainLinks[chain] & 0x4000) == 0) {
                    chain--;
                }
            } else if ((link & 0x8000) != 0) {
                chain = -1;
            } else {
                chain++;
            }
            gVoice[channel].NextChainIndex = chain;
            if (chain >= 0 || gVoice[channel].duck != 0) {
                gIntVoice |= 1 << channel;
            }
        }
    }
    return 0;
}

s32 voiceFind(s32 pri) {
    s32 first = voice;
    s32 best = -1;
    s32 replace = 1;
    s32 found = -1;

    do {
        s32 i = voice;
        Voice* v = &gVoice[i];

        if (!voiceInUse(i)) {
            found = i;
            replace = 0;
            break;
        }
        if (best < v->pri) {
            best = v->pri;
            if (best <= pri) {
                found = i;
            }
        }
        if (++voice >= MAX_VOICES) {
            voice = 0;
        }
    } while (voice != first);

    if (found >= 0 && replace) {
        dcsMemUnlock(found);
        gIntVoice &= ~(1 << voice);
        if (gVoice[found].duck != 0) {
            voiceDuck(-(s32)gVoice[found].duck);
        }
    }
    return found;
}

void bankPoll(void) {
    s32 channel;

    for (channel = 0; channel < MAX_VOICES; channel++) {
        if ((gIntVoice & (1 << channel)) != 0) {
            AXPBADDR* addr = &sVoice[channel]->pb.addr;
            u32 end = ((u32)addr->endAddressHi << 16) + addr->endAddressLo;
            u32 current =
                ((u32)addr->currentAddressHi << 16) + addr->currentAddressLo;

            if (end - current < 0xC0) {
                voicePlayNextSample(channel);
            }
        }
    }
}

static s32 callFixup(s32 first, s32 offset) {
    s32 i;
    u16* link;

    for (i = iFixup; i < sNumChainLinks; i++) {
        link = &sChainLinks[i];
        if ((s32)(*link & 0xFFF) >= first) {
            if ((s32)((*link & 0xFFF) + offset) > 0xFFF) {
                printf("DCSERROR: ");
                printf("BANK max sample index exceeded\n");
                offset = 0;
            }
            if (offset == 0) {
                *link |= 0xFFF;
            } else {
                *link += offset;
            }
        }
        if ((*link & 0x8000) != 0) {
            i += 3;
        }
    }
    return 0;
}

static s32 readCalls(void* file, u32* header) {
    s32 result = 1;
    u16* dst;
    s32 swap;
    u32 fmt;
    s32 i;
    u16* end;
    int count;
    s32 half;
    u32* src;

    if (BankParseHeader(header, &swap, &fmt) >= 0) {
        result = 0;
        dst = &sChainLinks[sNumChainLinks];
        count = header[3];
        switch (fmt) {
        case 256:
            if (((u32)dst & 3) != 0) {
                src = (u32*)(dst + 1);
            } else {
                src = (u32*)dst;
            }
            if ((s32)header[1] != (s32)FileBufGet(file, src, header[1])) {
                printf("DCSERROR: ");
                printf("BANK End of file in CALL list\n");
                result = 1;
                goto done;
            }
            half = (s32)header[1] / 4;
            end = &sChainLinks[sNumChainLinks + half];
            while (count-- != 0) {
                if (sNumChains >= MAX_CHAINS) {
                    printf("DCSERROR: ");
                    printf("BANK max call index exceeded\n");
                    goto done;
                }
                sChainStarts[sNumChains] = sNumChainLinks;
                if (sNumChainLinks + 4 > MAX_CHAIN_LINKS) {
                    printf("DCSERROR: ");
                    printf("BANK max call instructions exceeded\n");
                    goto done;
                }
                if (dst > end) {
                    printf("DCSERROR: ");
                    printf("BANK nCall exceeds size\n");
                    goto done;
                }
                if (swap != 0) {
                    src[0] = DCS_SWAP32(src[0]);
                    src[1] = DCS_SWAP32(src[1]);
                    src[2] = DCS_SWAP32(src[2]);
                    src[3] = DCS_SWAP32(src[3]);
                }
                *dst++ = (u16)src[0] | 0x8000;
                *dst++ = (u16)src[1];
                *dst++ = (u16)src[3];
                *dst++ = ((s32)src[2] != 0 ? 0x8000 : 0) | 0x7F;
                src += 4;
                sNumChainLinks += 4;
                sNumChains++;
            }
            break;
        default:
            if ((s32)header[1] != (s32)FileBufGet(file, dst, header[1])) {
                printf("DCSERROR: ");
                printf("BANK End of file in CALL list\n");
                result = 1;
                goto done;
            }
            half = (s32)header[1] / 2;
            end = &sChainLinks[sNumChainLinks + half];
            if (swap != 0) {
                for (i = half - 1; i >= 0; i--) {
                    dst[i] = ((dst[i] & 0xFF) << 8) | ((dst[i] >> 8) & 0xFF);
                }
            }
            while (count-- != 0) {
                if (sNumChains >= MAX_CHAINS) {
                    printf("DCSERROR: ");
                    printf("BANK max call index exceeded\n");
                    goto done;
                }
                sChainStarts[sNumChains] = sNumChainLinks;
                for (;;) {
                    if (sNumChainLinks + 3 >= MAX_CHAIN_LINKS) {
                        printf("DCSERROR: ");
                        printf("BANK max call instructions exceeded\n");
                        goto done;
                    }
                    if (dst > end) {
                        printf("DCSERROR: ");
                        printf("BANK nCall exceeds size\n");
                        goto done;
                    }
                    sNumChainLinks++;
                    if ((*dst++ & 0x8000) != 0) {
                        break;
                    }
                }
                sNumChainLinks += 3;
                dst += 3;
                sNumChains++;
            }
            break;
        }
        if (dst != end) {
            printf("DCSERROR: ");
            printf("BANK call list size mismatches header\n");
        }
    }
done:
    return result;
}

static s32 readVags(void* file, u32* header) {
    u32 vag[12];
    MemBlk* node;
    Sample* sample;
    s32 error = 0;
    s32 remaining = header[4];
    u32 aligned;
    s32 size;
    s32 prevEnd = 0;
    s32 i;
    Sample* samples = gSample;

    while (remaining-- != 0) {
        if (FileBufGet(file, vag, 48) != 48) {
            break;
        }

        i = sampleAlloc();
        if (i < 0) {
            error = 1;
            break;
        }
        sample = &gSample[i];
        if (sample->memSPU.addr != 0 || sample->memEE.addr != 0) {
            printf("DCSFATAL: ");
            printf("OVERWRITE existing SAMPLE (%d)\n", i);
            listVerifyHook();
        }

        if (VagParseHeader(file, vag, sample) >= 0) {
            size = sample->size;
            if ((s32)BytesFree() >= (s32)(aligned = (size + 63) & ~63)) {
                sample->memEE.addr = (u32)AllocHiMem(aligned);
                node = &sample->memEE;
                sample->memEE.size = aligned;
                sample->memEE.prev = node;
                sample->memEE.next = node;
                memset((void*)sample->memEE.addr, 0, aligned);
                if (size == (s32)FileBufGet(file, (void*)sample->memEE.addr, size)) {
                    sampleEEToSpu(node, 0);
                    sample->memEE.addr = 0;
                    sample->memEE.size = 0;
                    if (sample_z <= i) {
                        sample_z = i + 1;
                    }
                } else {
                    error = 1;
                }
                ResetAllocTot();
            } else {
                error = 1;
            }
        } else {
            error = 1;
        }

        if (error != 0 || gCancelLoad != 0) {
            sampleFree(i);
            callFixup(prevEnd, 0);
            break;
        }
        if (i != prevEnd) {
            callFixup(prevEnd, i - prevEnd);
        }
        prevEnd = i + 1;
    }

    if (remaining > 0) {
        printf("DCSERROR: ");
        printf("%d samples read OK -- %d PUNTED\n", header[4] - remaining, remaining);
    }
    return error;
}

s32 BankInit(void* bank) {
    u32* init = (u32*)bank;
    s32 i;

    if (init[0] != 0) {
        pool_dispose(&poolSPU, init[0], init[1], 0x40);
    }
    gPadPools = 0;
    gVolDuckScale = init[7];
    gVolDuck = 0;
    gCancelLoad = 0;
    for (i = 0; i < MAX_VOICES; i++) {
        gVoice[i].NextChainIndex = -1;
    }
    return 0;
}

void BankCancelLoad(void) {
    gCancelLoad = 1;
}

static Bank* bankNew(void) {
    s32 i;

    for (i = 0; i < MAX_BANKS; i++) {
        if (gBank[i].i == 0 && gBank[i].n == 0) {
            break;
        }
    }
    if (bank_z <= i) {
        bank_z = i + 1;
    }
    return &gBank[i];
}

s32 BankLoad(void* desc, s32 mode) {
    s32 bank = 0;
    s32 error = 0;
    void* file;
    s32 start = sNumChains;
    u32 header[5];
    Bank* entry;

    file = FileBufStart(desc);
    if (file != NULL) {
        if (FileBufReopen(file) != 0) {
            FileBufAsync(file, 0);
            error = BankReadHeader(file, header);
            if (error == 0) {
                error = readCalls(file, header);
            }
            if (error == 0) {
                entry = bankNew();
                entry->n = sNumChains - start;
                if (entry->n == 0) {
                    error = 1;
                } else {
                    entry->i = start;
                    iFixup = sChainStarts[start];
                    bank = (entry - gBank) + 1;
                    error = readVags(file, header);
                    if (error != 0) {
                        BankUnload(bank);
                    }
                }
            }
            FileBufClose(file);
        }
    }
    if (gCancelLoad != 0) {
        bank = -2;
    } else if (error != 0) {
        bank = -1;
    }
    gCancelLoad = 0;
    return bank;
}

s32 BankUnload(s32 bank) {
    s32 i;
    s32 first;
    int count;
    s32 end;
    s32 numLinks;
    s32 result;
    s32 firstLink;
    s32 endLink;

    result = 0;
    VoiceStop(0xFFF);
    duck_verify();
    if (bank - 1 < 0 || bank - 1 >= MAX_BANKS) {
        return -1;
    }

    bank--;
    count = gBank[bank].n;
    if (count != 0) {
        first = gBank[bank].i;
        end = first + count;
        firstLink = sChainStarts[first];
        if (end < sNumChains) {
            endLink = sChainStarts[end];
        } else {
            endLink = sNumChainLinks;
        }
        numLinks = endLink - firstLink;
        for (i = firstLink; i < endLink; i++) {
            s32 sample = sChainLinks[i] & 0xFFF;

            sampleFree(sample);
            if ((sChainLinks[i] & 0x8000) != 0) {
                i += 3;
            }
        }
        while ((i = sample_z) > 0) {
            if (gSample[i - 1].pitchBase != 0) {
                break;
            }
            sample_z--;
        }
        if (endLink < sNumChainLinks) {
            memmove(&sChainLinks[firstLink], &sChainLinks[endLink],
                    (sNumChainLinks - endLink) * sizeof(u16));
        }
        sNumChainLinks -= numLinks;
        for (i = end; i < sNumChains; i++) {
            sChainStarts[i - count] = sChainStarts[i] - numLinks;
        }
        sNumChains -= count;
        gBank[bank].i = 0;
        gBank[bank].n = 0;
        for (i = 0; i < bank_z; i++) {
            if (gBank[i].i > first) {
                gBank[i].i -= count;
            }
        }
        while ((i = bank_z) > 0) {
            if (gBank[i - 1].n != 0) {
                break;
            }
            bank_z--;
        }
        result = 1;
    }

    pool_garbage_collect(&poolSPU, sampleSpuToSpu);
    return result;
}

void BankUnloadTop(void) {
    BankUnload(bank_z);
}

s32 BankUnloadAll(void) {
    s32 loading;

    while ((loading = bank_z) != 0) {
        BankUnload(loading);
    }
    return 1;
}

s32 BankPlay(u32 id, s32 volumePan, s32 pri) {
    s32 channel = -1;
    s32 chain = (id & 0xFFF) + gBank[((s32)id >> 12) - 1].i;

    if (chain > 0 && chain <= sNumChains) {
        u16* link;
        u16* params;
        Voice* v;

        for (link = &sChainLinks[sChainStarts[chain - 1]]; link < &sChainLinks[MAX_CHAIN_LINKS]; link++) {
            if ((*link & 0x8000) != 0) {
                break;
            }
        }
        params = link + 1;
        channel = voiceFind(pri);
        if (channel >= 0) {
            v = &gVoice[channel];
            gVoice[channel].vol = (volumePan >> 16) * params[0] / 0x7F - gVolDuck;
            gVoice[channel].pan = (u16)volumePan;
            gVoice[channel].duck = 0;
            gVoice[channel].pri = (pri << 16) | params[2];
            gVoice[channel].NextChainIndex = -1;
            if (params[1] != 0) {
                voiceDuck(params[1]);
            }
            gVoice[channel].duck = params[1];
            gVoice[channel].NextChainIndex = sChainStarts[chain - 1];
            voicePlayNextSample(channel);
        }
    }
    return channel;
}

s32 BankInfo(s32 bank, s32* first, s32* count) {
    s32 result = 1;
    s32 index = bank - 1;

    if (bank != 0) {
        *first = (index + result) * 0x1000 + result;
        *count = gBank[index].n;
    } else {
        *first = 0;
        *count = 0;
        result = 0;
    }
    return result;
}

void BankQueryMem(s32* high, s32* current, s32* low) {
    *high = pool_new(&poolSPU);
}

s32 VoiceVolume(s32 channels, s32 volume) {
    Voice* info;
    s32 channel;
    s32 desired;
    s32 mask;
    s32 delta;

    mask = channels & 0xFFF;
    channel = 0;
    desired = volume - gVolDuck;
    while (mask != 0) {
        info = &gVoice[channel];
        delta = desired - info->vol;

        if ((mask & 1) != 0 && delta != 0) {
            if (delta < -8) {
                delta = -8;
            }
            if (delta > 8) {
                delta = 8;
            }
            info->vol += delta;

            SetChannelVolume(channel);
        }
        mask >>= 1;
        channel++;
    }
    return 0;
}

s32 VoicePan(u32 channels, s16 pan) {
    s32 channel;
    s32 mask;

    mask = channels & 0xFFF;
    channel = 0;
    while (mask != 0) {
        if ((mask & 1) != 0) {
            s16* currentPan;
            s16 delta;

            currentPan = &gVoice[channel].pan;
            delta = pan - *currentPan;

            if (delta != 0) {
                if (delta > 0x100) {
                    delta -= 0x200;
                }
                if (delta < -0x100) {
                    delta += 0x200;
                }
                if (delta != 0) {
                    if (delta < -8) {
                        delta = -8;
                    }
                    if (delta > 8) {
                        delta = 8;
                    }
                    *currentPan += delta;
                    if (*currentPan > 0x1FF) {
                        *currentPan -= 0x400;
                    }
                    if (*currentPan < -0x200) {
                        *currentPan += 0x400;
                    }

                    SetChannelVolume(channel);
                }
            }
        }
        mask >>= 1;
        channel++;
    }
    return 0;
}

s32 VoiceStop(u32 channels) {
    s32 channel = 0;
    s32 channelMask;
    Voice* voices = gVoice;

    channelMask = channels & 0xFFF;
    dcsMemLockTag(0, channelMask);
    dcsMemLock(channelMask);
    while (channelMask != 0) {
        if ((channelMask & 1) != 0) {
            if (gVoice[channel].duck != 0) {
                voiceDuck(-(s32)gVoice[channel].duck);
                gVoice[channel].duck = 0;
            }
            gVoice[channel].NextChainIndex = -1;
            gIntVoice &= ~(1 << channel);
            AXSetVoiceState(sVoice[channel], 0);
        }
        channel++;
        if (channel >= MAX_VOICES) {
            break;
        }
        channelMask >>= 1;
    }
    return 0;
}

static u32 cheat_code[16] = {
    0x00200000, 0x10200000, 0x20200000, 0x40200000,
    0x80200000, 0x00200000, 0x00000000, 0x00200000,
    0x80200000, 0x40200000, 0x20200000, 0x10200000,
    0x00200000, 0x00000000, 0x00200000, 0x00000000,
};

void dcsChannelPlay(s32 value) {
    if (value != cheat_last) {
        cheat_repeats = 0;
        cheat_last = value;
        if ((value & 0xfdc0000) != 0 || cheat_step == 15) {
            cheat_step = 0;
        } else if ((value & 0xf0f00000) == cheat_code[cheat_step]) {
            cheat_step++;
        }
    } else {
        if (++cheat_repeats > 15) {
            if (cheat_step == 15) {
                pitchSkew = (u32)__cntlzw(pitchSkew) >> 5;
                BankPlay(0x1001, 0x7f7f, 0xff);
            }
            cheat_step = 0;
            cheat_repeats = 0;
        }
    }
}
