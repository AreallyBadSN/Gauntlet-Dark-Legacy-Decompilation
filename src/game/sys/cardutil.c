/*
 * cardutil.c - low-level GameCube memory-card command server.
 *
 * Sits *under* game/sys/memcard.c (the savegame layer). All CARD SDK calls
 * are funnelled through a dedicated worker thread ("Cardutilmainloop") so the
 * game loop never blocks on the card; the public wrappers just post a command
 * and either return immediately or spin on VIWaitForRetrace until the worker
 * writes back a result. Address range 0x800DC180..0x800DD180.
 *
 * NOTE: NonMatching - only cardDoLoad is open: 257/257 instructions, 8 words
 * differ (measured 2027-01-01). All 8 are one register swap in the forward
 * icon loop: the target keeps the scaled index in r8 and the loaded time in
 * r9, this source gives r9 and r8. The scaled index shares its register with
 * the zero stored to dataOffset just before the loop, and the compiler numbers
 * that pair too early. cardDoLoad still needs opt_propagation off; without it
 * 20 words differ. Every other function is exact.
 * Function order follows the DOL (same-TU inlining depends on it).
 */
#include "types.h"

/* --- dolphin/os --- */
typedef struct OSMutex { u8 _[0x18]; } OSMutex;
typedef struct OSCond { u8 _[0x08]; } OSCond;
typedef struct OSThread { u8 _[0x310]; } OSThread;

void OSInitMutex(OSMutex* m);
void OSLockMutex(OSMutex* m);
void OSUnlockMutex(OSMutex* m);
void OSInitCond(OSCond* c);
void OSWaitCond(OSCond* c, OSMutex* m);
void OSSignalCond(OSCond* c);
BOOL OSCreateThread(OSThread* t, void* (*func)(void*), void* param,
                    void* stack, u32 stackSize, s32 prio, u16 flags);
s32 OSResumeThread(OSThread* t);
void VIWaitForRetrace(void);

/* --- dolphin/card --- */
typedef struct CARDStat {
    char fileName[0x20];   /* 0x00 */
    u32 length;            /* 0x20 */
    u32 time;              /* 0x24 */
    u8 gameName[4];        /* 0x28 */
    u8 company[2];         /* 0x2c */
    u8 bannerFormat;       /* 0x2e */
    u8 _pad0;              /* 0x2f */
    u32 iconAddr;          /* 0x30 */
    u16 iconFormat;        /* 0x34 */
    u16 iconSpeed;         /* 0x36 */
    u32 commentAddr;       /* 0x38 */
    u32 offsetBanner;      /* 0x3c */
    u32 offsetBannerTlut;  /* 0x40 */
    u32 offsetIcon[8];     /* 0x44 */
    u32 offsetIconTlut;    /* 0x64 */
    u32 offsetData;        /* 0x68 */
} CARDStat;                /* 0x6c */
typedef struct CARDFileInfo {
    s32 chan;              /* 0x00 */
    s32 fileNo;            /* 0x04 */
    s32 offset;            /* 0x08 */
    s32 length;            /* 0x0c */
    u16 iBlock;            /* 0x10 */
} CARDFileInfo;            /* 0x14 */

s32 CARDInit(void);
s32 CARDMount(s32 chan, void* workArea, void* detachCallback);
s32 CARDUnmount(s32 chan);
s32 CARDGetSectorSize(s32 chan, u32* size);
s32 CARDCheck(s32 chan);
s32 CARDFreeBlocks(s32 chan, s32* byteNotUsed, s32* filesNotUsed);
s32 CARDFormat(s32 chan);
s32 CARDGetStatus(s32 chan, s32 fileNo, CARDStat* stat);
s32 CARDSetStatus(s32 chan, s32 fileNo, CARDStat* stat);
s32 CARDCreate(s32 chan, const char* name, u32 size, CARDFileInfo* info);
s32 CARDOpen(s32 chan, const char* name, CARDFileInfo* info);
s32 CARDFastOpen(s32 chan, s32 fileNo, CARDFileInfo* info);
s32 CARDClose(CARDFileInfo* info);
s32 CARDRead(CARDFileInfo* info, void* buf, s32 len, s32 offset);
s32 CARDWrite(CARDFileInfo* info, const void* buf, s32 len, s32 offset);
s32 CARDRename(s32 chan, const char* old, const char* new_);
s32 CARDFastDelete(s32 chan, s32 fileNo);
u32 CARDGetXferredBytes(s32 chan);

u8* DVDGetCurrentDiskID(void);

void* memset(void* p, int c, u32 n);
void* memcpy(void* d, const void* s, u32 n);
void* memmove(void* d, const void* s, u32 n);
int memcmp(const void* a, const void* b, u32 n);
char* strncpy(char* d, const char* s, u32 n);
u32 strlen(const char* s);
void DCFlushRange(void* p, u32 n);
void DCStoreRange(void* p, u32 n);
int printf(const char* fmt, ...);

/* card commands (see cardCmdJumptable @0x80129710) */
enum {
    CARDCMD_NOP = 0,
    CARDCMD_MOUNT = 1,
    CARDCMD_UNMOUNT = 2,
    CARDCMD_FORMAT = 3,
    CARDCMD_LOAD = 4,
    CARDCMD_DELETE = 5,
    CARDCMD_READ = 6,
    CARDCMD_WRITE = 7,
    CARDCMD_QUIT = 8
};

/* control block @0x80321A70 (0x68 bytes). Functions that use several of its
 * fields address it from the start of this file's .bss, which is gCardBuf. */
typedef struct CardMgr {
    OSMutex mutex;        /* +0x00 primary lock */
    OSCond cond;          /* +0x18 command-ready condition */
    s32 command;          /* +0x20 channel, -1 == idle */
    s32 cmdType;          /* +0x24 CARDCMD_* */
    s32 param1;           /* +0x28 file number */
    void* param2;         /* +0x2c buffer / arg */
    s32 result;           /* +0x30 last CARD result, -1 while pending */
    s32 freeBytes;        /* +0x34 CARDFreeBlocks byteNotUsed */
    s32 freeFiles;        /* +0x38 CARDFreeBlocks filesNotUsed */
    s32 totalBytes;       /* +0x3c sector size snapshot */
    s32 xferBytes;        /* +0x40 CARDGetXferredBytes snapshot */
    s32 totalXfer;        /* +0x44 total bytes of active transfer */
    OSMutex mutex2;       /* +0x48 transfer lock */
    void* dir;            /* +0x60 savegame directory table (array of CardDirEntry) */
    s32 dirCount;         /* +0x64 live entries in dir[]; also read by cardLock */
} CardMgr;

/* One in-RAM savegame-directory entry (0x5B40 bytes). The dir table that
 * memcard.c hands to cardDoLoad is an array of these. The first 0x5A00 bytes
 * are the icon/banner/comment/save-data workspace; the metadata trailer keeps
 * the CARD fileNo, a copy of the CARDStat, and the icon animation timeline.
 * The target appends up to six reverse steps after the eight forward steps
 * when bannerFormat bit 2 requests bouncing: both arrays therefore hold 14
 * words. Their bases are 0x5AB4 and 0x5AEC (14 words apart), and the final
 * reverse stores reach 0x5AE8 and 0x5B20. This is a GC-verified partial view;
 * the trailing 0x1C bytes remain unidentified. */
typedef struct CardDirEntry {
    u8 data[0x5A00];      /* 0x0000 icon+banner+comment+save workspace */
    u8 comment[0x40];     /* 0x5A00 32x2 comment block */
    s32 fileNo;           /* 0x5A40 CARD file number */
    CARDStat stat;        /* 0x5A44 status snapshot (0x6C) */
    u32 dataOffset;       /* 0x5AB0 accumulated iconSpeed * 4, not a byte offset */
    u32 iconOffset[14];   /* 0x5AB4 cumulative animation time per step */
    u32 iconTlut[14];     /* 0x5AEC image index per step, not a TLUT offset */
    u8 _tail[0x1C];       /* 0x5B24 unresolved bytes to stride */
} CardDirEntry;           /* 0x5B40 */

static OSThread gCardBuf; /* @0x80321760 worker thread, 0x310 bytes */
static CardMgr gCardMgr;   /* @0x80321A70 */

/* handlers */
static void* cardThreadMain(void* arg, s32 arg2, s32 arg3);
static s32 cardDoWrite(s32 chan, CARDStat* stat, void* data);
static s32 cardDoLoad(s32 chan, void* dirBuf);
static s32 cardDoDelete(s32 chan, s32 fileNo);
static s32 cardDoMount(s32 chan, void* workArea);
static s32 cardSubmitCommand(s32 chan, s32 cmdType, s32 param1, void* param2, s32 param3);

/* name made up: the expanded call explains the stack frame of cardExit */
static inline s32 cardResult(void) { return gCardMgr.result; }

/* 0x800DC180 */
s32 cardInit(void) {
    return CARDInit();
}

/* 0x800DC1A0 - post the quit command and wait for the worker to acknowledge */
void cardExit(void) {
    cardSubmitCommand(0, CARDCMD_QUIT, 0, NULL, 0);
    do {
        VIWaitForRetrace();
    } while (cardResult() == -1);
}

static inline s32 cardDoRead(s32 chan, s32 fileNo, void* data) {
    CARDStat stat;
    CARDFileInfo info;
    s32 res;
    u32 length;

    res = CARDGetStatus(chan, fileNo, &stat);
    if (res < 0) {
        return res;
    }
    res = CARDFastOpen(chan, fileNo, &info);
    if (res < 0) {
        return res;
    }
    length = stat.length;
    gCardMgr.totalXfer = length;
    res = CARDRead(&info, data, length, 0);
    CARDClose(&info);
    return res;
}

/* 0x800DC1F4 - init sync objects, spawn the worker, wait until it's idle */
void cardStart(void* stack, u32 stackSize, s32 priority) {
    /* Unrecovered local storage: removal changes the native frame 48 -> 40. */
    u8 unused[8];
    OSInitMutex(&gCardMgr.mutex);
    OSInitMutex(&gCardMgr.mutex2);
    OSInitCond(&gCardMgr.cond);
    OSCreateThread(&gCardBuf, (void* (*)(void*))cardThreadMain, NULL,
                   stack, stackSize, priority, 1);
    OSResumeThread(&gCardBuf);
    do {
        VIWaitForRetrace();
    } while (gCardMgr.result == -1);
}

static inline BOOL cardResultPending(s32 value, s32* result) {
    *result = value;
    return value == -1;
}

/* 0x800DC280 - block until the worker has a result */
s32 cardWaitResult(void) {
    register CardMgr* m = &gCardMgr;
    s32 r;
    s32 value;
    do {
        VIWaitForRetrace();
        value = m->result;
    } while (cardResultPending(value, &r));
    return r;
}

/* 0x800DC2C0 - the "Cardutilmainloop" worker thread.  Three declared
 * parameters: the target reserves 12 bytes of parameter save area at r1+8,
 * which is what places the locals at r1+20; only the first is used, and
 * OSCreateThread takes the address through a cast. */
static void* cardThreadMain(void* arg, s32 arg2, s32 arg3) {
    OSMutex* mutex2;
    s32* command;
    BOOL quit;
    s32* freeFiles;
    s32* freeBytes;
    OSCond* cond;
    void* data;
    s32 chan;
    s32 res;
    s32 cmdType, fileNo;
    (void)arg;

    cond = &gCardMgr.cond;
    mutex2 = &gCardMgr.mutex2;
    freeFiles = &gCardMgr.freeFiles;
    freeBytes = &gCardMgr.freeBytes;
    command = &gCardMgr.command;
    quit = FALSE;

    while (!quit) {
        OSLockMutex(&gCardMgr.mutex);
        while (*command == -1) {
            OSWaitCond(cond, &gCardMgr.mutex);
        }
        chan = *command;
        cmdType = gCardMgr.cmdType;
        fileNo = gCardMgr.param1;
        data = gCardMgr.param2;
        OSUnlockMutex(&gCardMgr.mutex);

        switch (cmdType) {
        case CARDCMD_MOUNT:
            res = cardDoMount(chan, data);
            break;
        case CARDCMD_UNMOUNT:
            OSLockMutex(mutex2);
            gCardMgr.dirCount = 0;
            OSUnlockMutex(mutex2);
            res = CARDUnmount(chan);
            break;
        case CARDCMD_FORMAT: {
            s32 status;
            OSLockMutex(mutex2);
            gCardMgr.dirCount = 0;
            OSUnlockMutex(mutex2);
            gCardMgr.totalXfer = 0xA000;
            status = CARDFormat(chan);
            if (status == 0)
                status = CARDFreeBlocks(chan, freeBytes, freeFiles);
            res = status;
            break;
        }
        case CARDCMD_LOAD:
            res = cardDoLoad(chan, data);
            break;
        case CARDCMD_DELETE:
            res = cardDoDelete(chan, fileNo);
            break;
        case CARDCMD_READ:
            res = cardDoRead(chan, fileNo, data);
            break;
        case CARDCMD_WRITE:
            /* the WRITE command carries a CARDStat* in the param1 ("fileNo")
             * slot; the payload buffer travels in param2. */
            res = cardDoWrite(chan, (CARDStat*)fileNo, data);
            break;
        case CARDCMD_QUIT:
            quit = TRUE;
            break;
        default:
            break;
        }

        OSLockMutex(&gCardMgr.mutex);
        gCardMgr.result = res;
        *command = -1;
        printf("Cardutilmainloop....\n");
        OSUnlockMutex(&gCardMgr.mutex);
    }
    return NULL;
}

/* command wrappers 0x800DC4D4..0x800DC5C4 */
s32 cardWriteFile(s32 chan, s32 fileNo, void* data) { return cardSubmitCommand(chan, CARDCMD_WRITE, fileNo, data, 0); }
s32 cardReadFile(s32 chan, s32 fileNo, void* data)  { return cardSubmitCommand(chan, CARDCMD_READ, fileNo, data, 0); }
s32 cardFormat(s32 chan)                            { return cardSubmitCommand(chan, CARDCMD_FORMAT, 0, NULL, 0); }
s32 cardLoadFile(s32 chan, void* data)              { return cardSubmitCommand(chan, CARDCMD_LOAD, 0, data, 0); }
s32 cardUnmount(s32 chan)                           { return cardSubmitCommand(chan, CARDCMD_UNMOUNT, 0, NULL, 0); }
s32 cardMount(s32 chan, void* workArea, s32 arg3)   { return cardSubmitCommand(chan, CARDCMD_MOUNT, 0, workArea, arg3); }

/* 0x800DC5F4 */
s32 cardGetResult(void) { return cardResult(); }

/* 0x800DC604 - post a command if the worker is idle, else return last result */
static s32 cardSubmitCommand(s32 chan, s32 cmdType, s32 param1, void* param2, s32 param3) {
    s32 ret;
    s32* command;
    (void)param3;
    OSLockMutex(&gCardMgr.mutex);
    if (*(command = &gCardMgr.command) != -1) {
        ret = gCardMgr.result;
    } else {
        *command = chan;
        gCardMgr.cmdType = cmdType;
        gCardMgr.param1 = param1;
        gCardMgr.param2 = param2;
        gCardMgr.result = -1;
        if (cmdType != CARDCMD_LOAD) {
            gCardMgr.xferBytes = CARDGetXferredBytes(chan);
        }
        ret = 0;
        OSSignalCond(&gCardMgr.cond);
    }
    OSUnlockMutex(&gCardMgr.mutex);
    return ret;
}

/* 0x800DC6A4 - create/overwrite a save file (atomically, via a "~name" temp)
 * and refresh the in-RAM directory cache. `stat` describes the file, `data`
 * is the payload buffer (icon/banner/comment/save-data laid out per stat). */
static s32 cardDoWrite(s32 chan, CARDStat* stat, void* data) {
    CARDFileInfo info;
    s32 res;
    char name[0x21];
    char tmpName[0x21];
    s32 newFileNo;
    s32 existingFileNo;
    CardDirEntry* e;
    CardDirEntry* end;
    s32 reopened;

    reopened = 0;
    strncpy(name, stat->fileName, 0x20);
    name[0x20] = 0;
    if (strlen(name) >= 0x20) {
        return -12;
    }
    if (name[0] == 0x7e) {
        return -128;
    }
    tmpName[0] = 0x7e;
    strncpy(tmpName + 1, stat->fileName, 0x1f);
    tmpName[0x20] = 0;

    /* remember any pre-existing copy so we can delete it after the temp write */
    existingFileNo = -1;
    if (CARDOpen(chan, name, &info) == 0) {
        existingFileNo = info.fileNo;
        CARDClose(&info);
    }

    gCardMgr.totalXfer = stat->length + 0x8000;
    if (existingFileNo >= 0 && existingFileNo < 0x7f) {
        gCardMgr.totalXfer += 0x4000;
    }

    res = CARDCreate(chan, tmpName, stat->length, &info);
    if (res < 0) {
        /* no room for the temp: fall back to overwriting in place if possible */
        if (existingFileNo >= 0) {
            res = CARDOpen(chan, name, &info);
            if (res == 0) {
                reopened = 1;
            }
        }
        if (!reopened) {
            return res;
        }
    }

    newFileNo = info.fileNo;
    res = CARDWrite(&info, data, stat->length, 0);
    CARDClose(&info);
    if (res < 0) {
        goto fail;
    }
    if ((res = CARDSetStatus(chan, newFileNo, stat)) < 0) {
    fail:
        return res;
    }

    if (!reopened) {
        /* commit the temp: drop the old copy, then rename "~name" -> "name" */
        if (existingFileNo >= 0 && existingFileNo < 0x7f) {
            res = CARDFastDelete(chan, existingFileNo);
            if (res < 0) {
                return res;
            }
        }
        res = CARDRename(chan, tmpName, name);
        if (res < 0) {
            return res;
        }
    }

    if (gCardMgr.dir == NULL) {
        return CARDFreeBlocks(chan, &gCardMgr.freeBytes, &gCardMgr.freeFiles);
    }

    OSLockMutex(&gCardMgr.mutex2);
    if (existingFileNo == -1) {
        e = (CardDirEntry*)gCardMgr.dir + gCardMgr.dirCount;
        gCardMgr.dirCount++;
    } else {
        end = (CardDirEntry*)gCardMgr.dir + gCardMgr.dirCount;
        for (e = (CardDirEntry*)gCardMgr.dir; e < end; e++) {
            if (e->fileNo == existingFileNo) {
                break;
            }
        }
        if (e == end) {
            gCardMgr.dirCount++;
        }
    }

    memset(e->comment, 0, 0x40);
    if (stat->commentAddr <= stat->length - 0x40) {
        memmove(e->comment, (u8*)data + stat->commentAddr, 0x40);
    }
    e->dataOffset = 0;
    if (stat->bannerFormat != 0 || stat->iconFormat != 0) {
        int ciCount;
        int i;
        int iconCount;

        memmove(e, (u8*)data + stat->iconAddr, stat->offsetData - stat->iconAddr);
        DCFlushRange(e, stat->offsetData - stat->iconAddr);

        for (i = 0, iconCount = 0, ciCount = 0; i < 8; i++) {
            s32 sp = (stat->iconSpeed >> (2 * iconCount)) & 3;
            if (sp == 0) {
                break;
            }
            e->iconOffset[i] = e->dataOffset;
            e->iconTlut[i] = ciCount;
            e->dataOffset += sp << 2;
            if ((stat->iconFormat >> (2 * ciCount)) & 3) {
                ciCount++;
            }
            iconCount++;
        }
        if ((stat->bannerFormat & 4) == 4 && iconCount > 2) {
            int k;
            int count = iconCount - 2;
            int dstIndex = i;
            int srcIndex = count;

            for (k = 0; k < count; k++) {
                s32 sp = (stat->iconSpeed >> (2 * srcIndex)) & 3;
                e->iconOffset[dstIndex] = e->dataOffset;
                e->iconTlut[dstIndex] = e->iconTlut[srcIndex];
                e->dataOffset += sp << 2;
                srcIndex--;
                dstIndex++;
            }
        }
    }

    memcpy(&e->stat, stat, 0x6c);
    e->fileNo = newFileNo;
    OSUnlockMutex(&gCardMgr.mutex2);
    return CARDFreeBlocks(chan, &gCardMgr.freeBytes, &gCardMgr.freeFiles);
}

/* 0x800DCAC0 - (re)build the in-RAM directory: scan every CARD file, keep the
 * ones belonging to the current disc, salvage/purge orphaned "~name" temps,
 * and cache each save's icon/banner block into its directory entry. */
#pragma opt_propagation off
static s32 cardDoLoad(s32 chan, void* dirBuf) {
    CARDFileInfo info;
    char tmpName[0x24];
    char tmpTilde[0x24];
    u8* diskID;
    CardDirEntry* e;
    CardDirEntry* directory;
    s32 res;
    OSMutex* mutex2;
    s32* dirCount;
    s32 fileNo;

    directory = (CardDirEntry*)dirBuf;
    diskID = DVDGetCurrentDiskID();
    mutex2 = &gCardMgr.mutex2;
    res = 0;
    OSLockMutex(mutex2);
    gCardMgr.dir = directory;
    dirCount = &gCardMgr.dirCount;
    *dirCount = res;
    OSUnlockMutex(mutex2);
    if (directory == NULL) {
        return 0;
    }
    memset(directory, 0, 0x2d44c0);

    for (fileNo = 0; fileNo < 0x7f; fileNo++) {
        e = directory + *dirCount;
        if (CARDGetStatus(chan, fileNo, &e->stat) < 0) {
            continue;
        }
        if (memcmp(e->stat.gameName, diskID, 4) != 0) {
            continue;
        }
        if (memcmp(e->stat.company, diskID + 4, 2) != 0) {
            continue;
        }

        if (e->stat.fileName[0] == 0x7e) {
            /* orphaned temp: try to promote it, otherwise delete it */
            strncpy(tmpTilde, e->stat.fileName, 0x20);
            tmpTilde[0x20] = 0;
            strncpy(tmpName, tmpTilde + 1, 0x20);
            tmpName[0x20] = 0;
            if (e->stat.commentAddr <= e->stat.length - 0x40 &&
                CARDRename(chan, tmpTilde, tmpName) == 0) {
                fileNo--;
                continue;
            }
            res = CARDFastDelete(chan, fileNo);
            if (res >= 0) {
                if ((res = CARDFreeBlocks(chan, &gCardMgr.freeBytes, &gCardMgr.freeFiles)) >= 0) {
                    continue;
                }
            }
            return res;
        }

        memset(e->comment, 0, 0x40);
        if (e->stat.commentAddr <= e->stat.length - 0x40) {
            s32 base;
            s32 len;
            s32 t = CARDFastOpen(chan, fileNo, &info);
            if (t < 0) {
                return t;
            }
            base = e->stat.commentAddr & ~0x1ff;
            len = (e->stat.commentAddr + 0x40) - base;
            len = (len + 0x1ff) & ~0x1ff;
            res = CARDRead(&info, e, len, base);
            CARDClose(&info);
            if (res < 0) {
                return res;
            }
            memmove(e->comment, (u8*)e + (e->stat.commentAddr & 0x1ff), 0x40);
        }

        if ((e->stat.bannerFormat != 0 || e->stat.iconFormat != 0) &&
            e->stat.offsetData <= e->stat.length && e->stat.iconAddr < e->stat.offsetData) {
            int ciCount;
            int i;
            int iconCount;
            s32 base;
            s32 len;
            s32 t = CARDFastOpen(chan, fileNo, &info);
            if (t < 0) {
                return t;
            }
            base = e->stat.iconAddr & ~0x1ff;
            len = ((e->stat.offsetData - base) + 0x1ff) & ~0x1ff;
            res = CARDRead(&info, e, len, base);
            CARDClose(&info);
            if (res < 0) {
                return res;
            }
            memmove(e, (u8*)e + (e->stat.iconAddr & 0x1ff), e->stat.offsetData - e->stat.iconAddr);
            DCFlushRange(e, e->stat.offsetData - e->stat.iconAddr);

            e->dataOffset = 0;
            i = 0;
            iconCount = 0;
            ciCount = 0;
            for (; i < 8; i++) {
                s32 sp = (e->stat.iconSpeed >> (2 * iconCount)) & 3;
                if (sp == 0) {
                    break;
                }
                e->iconOffset[i] = e->dataOffset;
                e->iconTlut[i] = ciCount;
                e->dataOffset += sp << 2;
                if ((e->stat.iconFormat >> (2 * ciCount)) & 3) {
                    ciCount++;
                }
                iconCount++;
            }
            if ((e->stat.bannerFormat & 4) == 4 && iconCount > 2) {
                int k;
                int count = iconCount - 2;
                int dstIndex = i;
                int srcIndex = count;

                for (k = 0; k < count; k++) {
                    s32 sp = (e->stat.iconSpeed >> (2 * srcIndex)) & 3;
                    e->iconOffset[dstIndex] = e->dataOffset;
                    e->iconTlut[dstIndex] = e->iconTlut[srcIndex];
                    e->dataOffset += sp << 2;
                    srcIndex--;
                    dstIndex++;
                }
            }
        }

        e->fileNo = fileNo;
        OSLockMutex(mutex2);
        (*dirCount)++;
        OSUnlockMutex(mutex2);
    }
    return res;
}
#pragma opt_propagation reset

/* 0x800DCEC4 - delete a save file, compact its slot out of the in-RAM
 * directory cache, and refresh free space. */
static s32 cardDoDelete(s32 chan, s32 fileNo) {
    s32 res;
    CardDirEntry* e;

    gCardMgr.totalXfer = 0x4000;
    res = CARDFastDelete(chan, fileNo);
    if (res < 0) {
        return res;
    }
    if (gCardMgr.dir != NULL) {
        for (e = (CardDirEntry*)gCardMgr.dir; e < (CardDirEntry*)gCardMgr.dir + gCardMgr.dirCount; e++) {
            if (e->fileNo == fileNo) {
                OSLockMutex(&gCardMgr.mutex2);
                memmove(e, e + 1,
                        (u8*)((CardDirEntry*)gCardMgr.dir + gCardMgr.dirCount) - (u8*)(e + 1));
                gCardMgr.dirCount--;
                DCStoreRange(e, (u8*)((CardDirEntry*)gCardMgr.dir + gCardMgr.dirCount) - (u8*)e);
                OSUnlockMutex(&gCardMgr.mutex2);
            }
        }
    }
    return CARDFreeBlocks(chan, &gCardMgr.freeBytes, &gCardMgr.freeFiles);
}

/* 0x800DCFC0 - mount, decode the return code, cache free space */
static s32 cardDoMount(s32 chan, void* workArea) {
    s32 res;
    OSLockMutex(&gCardMgr.mutex2);
    gCardMgr.dirCount = 0;
    OSUnlockMutex(&gCardMgr.mutex2);
    gCardMgr.freeFiles = 0;
    gCardMgr.freeBytes = 0;
    gCardMgr.totalXfer = 0xA000;
    res = CARDMount(chan, workArea, NULL);
    switch (res) {
    case -6:
    case 0: {
        s32 t = CARDGetSectorSize(chan, (u32*)&gCardMgr.totalBytes);
        if (t < 0)
            return t;
        res = CARDCheck(chan);
        break;
    }
    case -13: {
        s32 t = CARDGetSectorSize(chan, (u32*)&gCardMgr.totalBytes);
        if (t < 0)
            return t;
        break;
    }
    default:
        break;
    }
    if (res == 0)
        res = CARDFreeBlocks(chan, &gCardMgr.freeBytes, &gCardMgr.freeFiles);
    return res;
}

/* free-space getters 0x800DD0C4..0x800DD10C */
s32 cardGetTotalBytes(void) { return gCardMgr.totalBytes; }
s32 cardGetFreeFiles(void)  { return gCardMgr.freeFiles; }
s32 cardGetUsedPercent(void) {
    u32 total = gCardMgr.totalBytes;
    if (total != 0)
        return gCardMgr.freeBytes / total;
    return 0;
}
s32 cardGetFreeBytes(void) { return gCardMgr.freeBytes; }

/* 0x800DD11C / 0x800DD148 - transfer lock */
void cardUnlock(void) { OSUnlockMutex(&gCardMgr.mutex2); }
s32 cardLock(void) {
    OSLockMutex(&gCardMgr.mutex2);
    return gCardMgr.dirCount;
}
