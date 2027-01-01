#include "types.h"
#include "game/ml_mem.h"

/*
 * MB_MODEL: loads the models of a level. A model is a folder on the disc with
 * objects.ngc (geometry) and textures.ngc. The file gives each model a slot,
 * reserves its memory, turns the offsets in the loaded files into pointers and
 * finds objects and textures by name.
 *
 * Built with -inline auto,deferred: the compiler writes the functions in the
 * reverse of the order they have here, which is the order of the Xbox build's
 * MB_MODEL.OBJ. The struct, enum and function names come from the Xbox symbols.
 * MBOX_ReallyFindObject is called MBOX_FindObject_Sub there.
 *
 * Made-up names: GCROMTEX, bg_models, the file name arrays, the macros, the
 * swap helpers and the locals. strCopyFix stands on the Xbox list, but that it
 * is the code at the start of MBOX_FindTexture_Sub is a guess.
 */

/* ---- other files ---- */
extern MLFILE* StartFileRead(const char* wad, const char* name, int mode, int sizeHint, void* dest,
                             void (*callback)(MLFILE*));
extern int FileSize(const char* dir, const char* name);
extern int MLMReadFile(const char* dir, const char* name, int maxLen, void* dest);
extern void* AllocMem(int size);
extern void* GetMemBase(void);
extern int BytesFree(void);
extern void LockMem(int level);
extern void FreeUnlockedMem(int level);
extern void FatalError(const char* message, int code);
extern void FatalErrorf(const char* fmt, ...);
extern void ErrorPrintf(const char* fmt, ...);
extern void bulletproof_printf(const char* fmt, ...);
extern struct MBObject* MBNewObject(s32 objid, void* matrix, void* parent, u32 flags);
extern int MBSetObject(void* object, int objid);
extern void MBInitPsys(void);
extern u32 pbGetCPUTime(void);
extern void pbSetTime(int time);
extern int fn_800C7214(int model);  /* sets up the textures of a model */
extern void fn_800C7884(int level); /* frees the textures above a lock level */
extern void MBLockFonts(int level);
extern void MBResetUnlockedFonts(int level);
extern void MBResetFonts(void);
extern void MBTreeInit(void);
extern void fn_800B9E4C(void);

extern int strcmp(const char* a, const char* b);
extern int strncmp(const char* a, const char* b, u32 count);
extern char* strcpy(char* dest, const char* src);
extern char* strncpy(char* dest, const char* src, u32 count);
extern int toupper(int c);
extern void* bsearch(const void* key, const void* base, u32 count, u32 size,
                     int (*compare)(const void*, const void*));

#define MAX_MODELS 21
#define MODEL_VERSION 0xF00B000D
#define STATIC_MODEL "static"
#define NULL_OBJECT "AAANULLOBJ"

enum PBMODELSTATE {
    PBM_READY = 0,
    PBM_LOADING_TEX = 1,
    PBM_LOADING_GEOM = 2,
    PBM_LOADING_BG_TEX = 3,
    PBM_LOADING_BG_PTEX = 4,
    PBM_LOADING_BG_GEOM = 5,
    PBM_LOADING_BG = 6,
    PBM_LOADING = 7,
    PBM_ALLOCATED = 8,
    PBM_ERROR = 9,
    PBM_BAD_VERSION = 10,
    PBM_LOAD_ERROR = 11
};

/* What the Find functions do when they find nothing. */
enum { MBOX_RETURNERR = -1, MBOX_NOERR = 0, MBOX_WARN = 1 };

typedef struct OBJDEF {
    /* 0x00 */ char name[16];
    /* 0x10 */ f32 bndrad;
    /* 0x14 */ s16 index;
    /* 0x16 */ s16 nframes;
} OBJDEF; /* 0x18 */

typedef struct TEXDEF {
    /* 0x00 */ char Name[30];
    /* 0x1E */ s16 Index;
    /* 0x20 */ u16 Width;
    /* 0x22 */ u16 Height;
} TEXDEF; /* 0x24 */

typedef struct SUBOBJECT {
    /* 0x0 */ u16 QWC;
    /* 0x2 */ u16 TexIdx;
    /* 0x4 */ u16 LMIdx;
    /* 0x6 */ s16 LodK;
} SUBOBJECT; /* 0x8 */

typedef struct ROMOBJECT {
    /* 0x00 */ f32 InvRad;
    /* 0x04 */ f32 BndRad;
    /* 0x08 */ u32 Flags;
    /* 0x0C */ s32 SubObjCnt;
    /* 0x10 */ u16 SubObj0_QWC;
    /* 0x12 */ u16 SubObj0_TexIdx;
    /* 0x14 */ u16 SubObj0_LMIdx;
    /* 0x16 */ s16 SubObj0_LodK;
    /* 0x18 */ SUBOBJECT* SubObjPtr;
    /* 0x1C */ u32* DataPtr;
    /* 0x20 */ s32 VertCount;
    /* 0x24 */ s32 TriCount;
    /* 0x28 */ s32 IDnum;
    /* 0x2C */ OBJDEF* ObjDef;
    /* 0x30 */ s32 Unused[4];
} ROMOBJECT; /* 0x40 */

/* A texture as it stands in objects.ngc. */
typedef struct ROMTEX {
    /* 0x00 */ u8 Format;
    /* 0x01 */ s8 LodK;
    /* 0x02 */ u8 MipMaps;
    /* 0x03 */ u8 Width64;
    /* 0x04 */ u16 WidthLog2;
    /* 0x06 */ u16 HeightLog2;
    /* 0x08 */ u16 Flags;
    /* 0x0A */ u16 TexPalIndex;
    /* 0x0C */ u32* TexBase;
    /* 0x10 */ u16 TexPalCnt;
    /* 0x12 */ u16 TexShiftIdx;
    /* 0x14 */ u16 NumFrames;
    /* 0x16 */ u16 Width;
    /* 0x18 */ u16 Height;
    /* 0x1A */ u16 Size;
    /* 0x1C */ u8 _pad1C[0x24];
} ROMTEX; /* 0x40 */

/* The short form the GameCube version keeps of it (name made up). */
typedef struct GCROMTEX {
    /* 0x0 */ u8 Format;
    /* 0x1 */ s8 Model;
    /* 0x2 */ u16 Flags;
    /* 0x4 */ u32* TexBase;
    /* 0x8 */ u16 TexShiftIdx;
    /* 0xA */ u16 Width;
    /* 0xC */ u16 Height;
    /* 0xE */ s16 Index;
} GCROMTEX; /* 0x10 */

typedef struct MODELHEADER {
    /* 0x00 */ char DirName[32];
    /* 0x20 */ char ModelName[32];
    /* 0x40 */ u32 Version;
    /* 0x44 */ u32 romobj_cnt;
    /* 0x48 */ u32 romtex_cnt;
    /* 0x4C */ u32 objdef_cnt;
    /* 0x50 */ u32 texdef_cnt;
    /* 0x54 */ ROMOBJECT* romobjs;
    /* 0x58 */ ROMTEX* romtexs;
    /* 0x5C */ OBJDEF* objdefs;
    /* 0x60 */ TEXDEF* texdefs;
    /* 0x64 */ SUBOBJECT* subobjs;
    /* 0x68 */ u32* geom;
    /* 0x6C */ u32* obj_end;
    /* 0x70 */ u8* tex_start;
    /* 0x74 */ u8* tex_end;
    /* 0x78 */ u8* texbits;
    /* 0x7C */ u16 lmtex_first;
    /* 0x7E */ u16 lmtex_num;
    /* 0x80 */ void* texinfo;
    /* 0x84 */ u32 Unused[7];
} MODELHEADER; /* 0xA0 */

typedef struct PBMODELINFO {
    /* 0x0 */ MODELHEADER* header;
    /* 0x4 */ u32 geo_size;
    /* 0x8 */ u32 tex_size;
    /* 0xC */ enum PBMODELSTATE unready;
} PBMODELINFO; /* 0x10 */

typedef struct PBGLOBAL_MODEL {
    /* 0x0 */ s32 count;
    /* 0x4 */ PBMODELINFO info[MAX_MODELS];
} PBGLOBAL_MODEL; /* 0x154 */

typedef struct PBGLOBALS {
    /* 0x00 */ u8 _pad00[0x30];
    /* 0x30 */ PBGLOBAL_MODEL* model;
} PBGLOBALS;
extern PBGLOBALS* gWinGlobals;

/* A model that is loaded while the game goes on. */
typedef struct modelinfo {
    /* 0x00 */ MLFILE* objects;
    /* 0x04 */ MLFILE* textures;
    /* 0x08 */ MLFILE* lightmaps;
    /* 0x0C */ s32 state;
    /* 0x10 */ s32 done;
    /* 0x14 */ s32 counter;
} modelinfo; /* 0x18 */

extern u8 lbl_80129740[];     /* the "static" model, part of the program */
static const char objectsFile[] = "objects.ngc";
static const char texturesFile[] = "textures.ngc";

extern s32 gClockFrameNumber;
extern s32 mlmMemUsed;

modelinfo bg_models[MAX_MODELS];
char lbl_802A5D1C[MAX_MODELS][32]; /* the folder of each model */
s32 lbl_802A5D0C[4];               /* number of models at each lock level */
u8 lbl_802A5CF0[0x1C];             /* not used by any function */

s32 lbl_80344E8C; /* number of models */
s32 lbl_80344E88; /* the model that is loaded in the background, or -1 */

static void strCopyFix(char* dest, const char* src) {
    while (*src == ' ' || *src == '\t' || *src == '\n') {
        src++;
    }
    while (*src != '\0' && *src != ' ' && *src != '\t' && *src != '\n') {
        *dest = toupper(*src);
        src++;
        dest++;
    }
    *dest = '\0';
}

static int objcmp(const void* a, const void* b) {
    if (a == NULL || b == NULL) {
        return -1;
    }
    return strncmp(((const OBJDEF*)a)->name, ((const OBJDEF*)b)->name, 15);
}

/* Finds an object by name in the models first to last. MBOX_FindObject_Sub on the Xbox. */
int MBOX_ReallyFindObject(const char* name, int first, int last, int err) {
    PBGLOBALS* globals = gWinGlobals;
    MODELHEADER* header;
    int index;
    OBJDEF* defs;
    OBJDEF* def = NULL;
    int model;
    int objid;
    char key[16];

    if (first < 0) {
        first = 0;
    }
    if (last < 0 || last >= lbl_80344E8C) {
        last = lbl_80344E8C - 1;
    }
    if (name == NULL || *name == '\0') {
        strcpy(key, NULL_OBJECT);
    } else {
        strncpy(key, name, 16);
    }

    for (model = first; model <= last; model++) {
        if (globals->model->info[model].unready == PBM_READY) {
            header = globals->model->info[model].header;
            defs = header->objdefs;
            def = bsearch(key, defs, header->objdef_cnt, sizeof(OBJDEF), objcmp);
            if (def != NULL) {
                break;
            }
        }
    }

    if (def == NULL) {
        if (err == MBOX_RETURNERR) {
            return -1;
        }
        strcpy(key, NULL_OBJECT);
        for (model = 0; model < lbl_80344E8C; model++) {
            if (globals->model->info[model].unready == PBM_READY) {
                header = globals->model->info[model].header;
                defs = header->objdefs;
            def = bsearch(key, defs, header->objdef_cnt, sizeof(OBJDEF), objcmp);
                if (def != NULL) {
                    break;
                }
            }
        }
    }
    if (def == NULL) {
        FatalErrorf("MBOX_FindObject: %s(%s)", name, key);
    }

    header = globals->model->info[model].header;
    if (header->objdef_cnt == 0) {
        index = def - header->objdefs;
    } else {
        index = def->index;
    }
    objid = (index & 0xFFFF) | (model << 16);
    return objid;
}

int MBOX_FindObject(const char* name) {
    return MBOX_ReallyFindObject(name, -1, -1, MBOX_NOERR);
}

int MBOX_SetObject(void* object, const char* name) {
    return MBSetObject(object, MBOX_ReallyFindObject(name, -1, -1, MBOX_WARN));
}

struct MBObject* MBOX_NewObject(const char* name, void* matrix, void* parent, u32 flags) {
    return MBNewObject(MBOX_ReallyFindObject(name, -1, -1, MBOX_WARN), matrix, parent, flags);
}

static int texidxcmp(const void* a, const void* b) {
    return ((const TEXDEF*)a)->Index - ((const TEXDEF*)b)->Index;
}

TEXDEF* MBOX_GetTexDef(int texidx) {
    TEXDEF key;
    int model = texidx >> 16;
    PBGLOBALS* globals = gWinGlobals;
    int index = texidx & 0xFFFF;
    MODELHEADER* header;

    if (model >= lbl_80344E8C) {
        return NULL;
    }
    if (globals->model->info[model].unready != PBM_READY) {
        return NULL;
    }
    if (globals->model->info[model].header->texdef_cnt == 0) {
        return NULL;
    }
    key.Index = index;
    header = globals->model->info[model].header;
    return bsearch(&key, header->texdefs, header->texdef_cnt, sizeof(TEXDEF), texidxcmp);
}

/* The name of a texture. */
char* MBOX_GetTextureName(int texidx) {
    TEXDEF* def = MBOX_GetTexDef(texidx);

    return def != NULL ? def->Name : "???";
}

static int texcmp(const void* a, const void* b) {
    return strncmp(((const TEXDEF*)a)->Name, ((const TEXDEF*)b)->Name, 30);
}

/* Finds a texture by name in the models first to last. */
int MBOX_FindTexture_Sub(const char* name, TEXDEF** texdef, int first, int last, int err) {
    PBGLOBALS* globals = gWinGlobals;
    TEXDEF* def = NULL;
    int model;
    int texidx;
    int index;
    char key[36];

    strCopyFix(key, name);
    if (first < 0) {
        first = 0;
    }
    if (last < 0 || last >= lbl_80344E8C) {
        last = lbl_80344E8C - 1;
    }
    for (model = first; model <= last; model++) {
        if (globals->model->info[model].unready == PBM_READY) {
            MODELHEADER* header = globals->model->info[model].header;
            def = bsearch(key, header->texdefs, header->texdef_cnt, sizeof(TEXDEF), texcmp);
            if (def != NULL) {
                break;
            }
        }
    }
    if (def == NULL) {
        if (err == MBOX_RETURNERR) {
            return -1;
        }
        if (texdef != NULL) {
            *texdef = NULL;
        }
        return 0;
    }
    index = def->Index & 0xFFFF;
    texidx = index | (model << 16);
    if (texdef != NULL) {
        *texdef = def;
    }
    return texidx;
}

int MBOX_FindTexture_Err(const char* name, TEXDEF** texdef, int err) {
    return MBOX_FindTexture_Sub(name, texdef, 0, lbl_80344E8C - 1, err);
}

int MBOX_FindTexture(const char* name, TEXDEF** texdef) {
    return MBOX_FindTexture_Sub(name, texdef, 0, lbl_80344E8C - 1, MBOX_NOERR);
}

void MBOX_ResetModels(void) {
    PBGLOBALS* globals = gWinGlobals;

    MBResetFonts();
    fn_800C7884(0);
    globals->model->count = lbl_80344E8C = 0;
    lbl_80344E88 = -1;
}

/* Forgets every model that was loaded after the lock of this level. */
void MBOX_ResetUnlockedModels(int level) {
    PBGLOBALS* globals = gWinGlobals;

    fn_800C7884(level);
    FreeUnlockedMem(level);
    MBResetUnlockedFonts(level);
    lbl_80344E8C = lbl_802A5D0C[level];
    globals->model->count = lbl_80344E8C;
    MBTreeInit();
    lbl_80344E88 = -1;
    if (level == 1) {
        fn_800B9E4C();
        MBInitPsys();
    }
}

void MBOX_LockModels(int level) {
    LockMem(level);
    MBLockFonts(level);
    lbl_802A5D0C[level] = lbl_80344E8C;
}

int MBOX_AllocModelMem(int objsize, int texsize, const char* desc) {
    PBGLOBALS* globals = gWinGlobals;
    u8* base;
    int size;
    int pad;
    int memused;
    int memfree;
    int model;

    model = globals->model->count++;
    lbl_80344E8C = globals->model->count;
    globals->model->info[model].unready = PBM_ALLOCATED;
    globals->model->info[model].header = NULL;
    globals->model->info[model].geo_size = 0;
    globals->model->info[model].tex_size = 0;
    objsize = (objsize + 255) & ~255;
    texsize = (texsize + 15) & ~15;
    if (strcmp(desc, STATIC_MODEL) != 0) {
        size = objsize + texsize;
        memfree = BytesFree();
        memused = mlmMemUsed;
        if (model >= MAX_MODELS) {
            FatalError("MBOX_AllocModel: > max models", 0x800000);
        }
        if (size > memfree) {
            FatalError("Not enough mem to alloc model", 0x800000);
        }
        base = GetMemBase();
        pad = 256 - ((u32)base & 255);
        size += pad;
        base += pad;
        AllocMem(size);
        texsize = memfree - BytesFree() - objsize;
        globals->model->info[model].header = (MODELHEADER*)base;
    } else {
        globals->model->info[model].header = (MODELHEADER*)lbl_80129740;
    }
    globals->model->info[model].geo_size = objsize;
    globals->model->info[model].tex_size = texsize;
    bulletproof_printf("==== ALLOC model[%d]=%-16s, MEM:%06dk -> ", model, desc != NULL ? desc : "<NO DESC>",
                       memused >> 10);
    bulletproof_printf("%06dK  [GEO=%dK TEX=%dK]\n", mlmMemUsed >> 10, objsize >> 10, texsize >> 10);
    return model;
}

int MBOX_AllocModel(const char* dir) {
    int objsize = FileSize(dir, objectsFile);
    int texsize = FileSize(dir, texturesFile);

    return MBOX_AllocModelMem(objsize, texsize, dir);
}

/* The files come from a PC, so their numbers stand the other way round. */
static inline u16 Swap16(u16 value) {
    u8* src = (u8*)&value;

    return src[0] | (src[1] << 8);
}

static inline u32 Swap32(u32 value) {
    u32 result;
    u8* src = (u8*)&value;
    u8* dest = (u8*)&result;

    dest[0] = src[3];
    dest[1] = src[2];
    dest[2] = src[1];
    dest[3] = src[0];
    return result;
}

static inline f32 SwapF32(f32 value) {
    u32 result = Swap32(*(u32*)&value);

    return *(f32*)&result;
}

#define SWAP16(x) ((x) = Swap16(x))
#define SWAP32(x) (*(u32*)&(x) = Swap32(*(u32*)&(x)))
#define SWAPF32(x) ((x) = SwapF32(x))
#define RELOCATE(type, x) ((x) = (type)((u32)header + (u32)(x)))

/* Turns the offsets in a loaded objects.ngc into pointers. */
static void SetupModel(int model, const char* name) {
    PBGLOBALS* globals = gWinGlobals;
    PBMODELINFO* info = &globals->model->info[model];
    MODELHEADER* header = info->header;
    u8 swap = 1;
    ROMTEX* tex;
    u32 i;
    int j;

    SWAP32(header->Version);
    if (header->Version != MODEL_VERSION) {
        swap = 0;
        SWAP32(header->Version);
    }
    if (swap) {
        SWAP32(header->romobj_cnt);
        SWAP32(header->romtex_cnt);
        SWAP32(header->objdef_cnt);
        SWAP32(header->texdef_cnt);
        SWAP32(header->romobjs);
        SWAP32(header->romtexs);
        SWAP32(header->objdefs);
        SWAP32(header->texdefs);
        SWAP32(header->subobjs);
        SWAP32(header->geom);
        SWAP32(header->obj_end);
        SWAP32(header->tex_start);
        SWAP32(header->tex_end);
        SWAP32(header->texbits);
        SWAP16(header->lmtex_first);
        SWAP16(header->lmtex_num);
    }
    if (header->Version != MODEL_VERSION) {
        ErrorPrintf("model[%d]=%s has a bad version (%08x) (want %08x)\n", model, header->ModelName,
                    header->Version, MODEL_VERSION);
    }
    strncpy(header->ModelName, name, 32);
    header->ModelName[31] = '\0';

    RELOCATE(ROMOBJECT*, header->romobjs);
    RELOCATE(ROMTEX*, header->romtexs);
    RELOCATE(OBJDEF*, header->objdefs);
    RELOCATE(TEXDEF*, header->texdefs);
    RELOCATE(SUBOBJECT*, header->subobjs);
    RELOCATE(u32*, header->geom);
    RELOCATE(u8*, header->texbits);
    RELOCATE(u32*, header->obj_end);
    header->tex_start = (u8*)((u32)header + globals->model->info[model].geo_size);
    header->tex_end =
        (u8*)((u32)header + globals->model->info[model].geo_size + globals->model->info[model].tex_size);

    tex = header->romtexs;
    if (swap) {
        GCROMTEX* gctex = (GCROMTEX*)tex;

        for (i = 0; i < header->romobj_cnt; i++) {
            ROMOBJECT* obj = &header->romobjs[i];

            SWAPF32(obj->InvRad);
            SWAPF32(obj->BndRad);
            SWAP32(obj->Flags);
            SWAP32(obj->SubObjCnt);
            SWAP16(obj->SubObj0_QWC);
            SWAP16(obj->SubObj0_TexIdx);
            SWAP16(obj->SubObj0_LMIdx);
            SWAP16(*(u16*)&obj->SubObj0_LodK);
            SWAP32(obj->SubObjPtr);
            SWAP32(obj->DataPtr);
            SWAP32(obj->VertCount);
            SWAP32(obj->TriCount);
            SWAP32(obj->IDnum);
            SWAP32(obj->ObjDef);
        }
        for (i = 0; i < header->romtex_cnt; i++) {
            ROMTEX* src = &tex[i];

            SWAP16(src->Flags);
            SWAP32(src->TexBase);
            SWAP16(src->TexShiftIdx);
            SWAP16(src->Width);
            SWAP16(src->Height);
        }
        for (i = 0; i < header->romtex_cnt; i++) {
            ROMTEX* src = &tex[i];
            GCROMTEX* dest = &gctex[i];

            dest->Format = src->Format;
            dest->Flags = src->Flags;
            dest->TexBase = src->TexBase;
            dest->TexShiftIdx = src->TexShiftIdx;
            dest->Width = src->Width;
            dest->Height = src->Height;
        }
        header->texinfo = &gctex[header->romtex_cnt];
        for (i = 0; i < header->objdef_cnt; i++) {
            OBJDEF* def = &header->objdefs[i];

            SWAPF32(def->bndrad);
            SWAP16(*(u16*)&def->index);
            SWAP16(*(u16*)&def->nframes);
        }
        for (i = 0; i < header->texdef_cnt; i++) {
            TEXDEF* def = &header->texdefs[i];

            SWAP16(*(u16*)&def->Index);
            SWAP16(def->Width);
            SWAP16(def->Height);
        }
    }

    for (j = header->texdef_cnt - 1; j >= 0; j--) {
        if (header->texdefs[j].Name[0] != '\0') {
            break;
        }
        header->texdef_cnt--;
    }

    for (i = 0; i < header->romobj_cnt; i++) {
        ROMOBJECT* obj = &header->romobjs[i];

        obj->ObjDef = NULL;
        if (obj->SubObjCnt < 1 || obj->SubObj0_QWC < 1 || obj->DataPtr == NULL ||
            (obj->SubObjCnt > 1 && obj->SubObjPtr == NULL)) {
            obj->SubObjCnt = 0;
        } else {
            RELOCATE(SUBOBJECT*, obj->SubObjPtr);
            RELOCATE(u32*, obj->DataPtr);
            if (swap) {
                for (j = 0; j < obj->SubObjCnt - 1; j++) {
                    SUBOBJECT* sub = &obj->SubObjPtr[j];

                    SWAP16(sub->QWC);
                    SWAP16(sub->TexIdx);
                    SWAP16(sub->LMIdx);
                    SWAP16(*(u16*)&sub->LodK);
                }
            }
        }
    }

    for (i = 0; i < header->objdef_cnt; i++) {
        header->romobjs[header->objdefs[i].index].ObjDef = &header->objdefs[i];
    }
}

void MBLoadTexturesWait(const char* dir, int model) {
    PBGLOBALS* globals = gWinGlobals;
    PBMODELINFO* info = &globals->model->info[model];
    u32 size = MLMReadFile(dir, texturesFile, info->tex_size, info->header->tex_start);

    size = (size + 15) & ~15;
    if (size > info->tex_size) {
        ErrorPrintf("tex %s load size (%x) > alloc size (%x)\n", dir, size, info->tex_size);
    }
    fn_800C7214(model);
}

/* Loads a model and waits for it. */
int MBOX_LoadModelFixed(const char* dir, int maxsize, int unused1, int unused2, int model) {
    PBGLOBALS* globals = gWinGlobals;
    PBMODELINFO* info;
    MODELHEADER* header;
    u32 size;

    if (model < 0) {
        model = MBOX_AllocModel(dir);
    }
    info = &globals->model->info[model];
    header = info->header;
    info->unready = PBM_LOADING_GEOM;
    strncpy(lbl_802A5D1C[model], dir, 32);
    lbl_802A5D1C[model][31] = '\0';
    if (strcmp(dir, STATIC_MODEL) != 0) {
        size = MLMReadFile(dir, objectsFile, maxsize, header);
        bulletproof_printf("=== LFIXED model[%d]=%-15s, size=0x%08x\n", model, dir, info->geo_size);
        if (size > info->geo_size) {
            ErrorPrintf("model[%d]=%s load size (%x) > alloc size (%x)\n", model, dir, size, info->geo_size);
        }
    }
    strncpy(header->ModelName, dir, 32);
    header->ModelName[31] = '\0';
    SetupModel(model, dir);
    if (info->unready != PBM_LOADING_GEOM) {
        return model;
    }
    info->unready = PBM_LOADING_TEX;
    if (strcmp(dir, STATIC_MODEL) == 0) {
        fn_800C7214(model);
    } else {
        MBLoadTexturesWait(dir, model);
    }
    if (info->unready != PBM_LOADING_TEX) {
        return model;
    }
    info->unready = PBM_READY;
    return model;
}

int MBOX_LoadModel(const char* dir) {
    return MBOX_LoadModelFixed(dir, 0, 0, 0, -1);
}

/* The number of the model that is loaded in the background plus one, or 0. */
int MBBackgroundLoading(void) {
    if (lbl_80344E88 >= 0) {
        return lbl_80344E88 + 1;
    }
    return 0;
}

static void BGLoadObjects(MLFILE* file) {
    if (file->done != FINFO_READY) {
        file->destbuf += file->destbufsize;
    }
}

static void BGLoadTextures(MLFILE* file) {
    if (file->done != FINFO_READY) {
        file->destbuf += file->destbufsize;
    }
}

int MBOX_BGLoadModelStart(const char* dir, int model) {
    PBGLOBALS* globals = gWinGlobals;
    PBMODELINFO* info;

    pbSetTime(0);
    if (lbl_80344E88 >= 0) {
        FatalError("MBOX_BGLoadModelStart: bg_model >= 0", 0x800000);
    }
    if (model < 0) {
        model = MBOX_AllocModel(dir);
    }
    info = &globals->model->info[model];
    info->unready = PBM_LOADING_BG;
    bulletproof_printf("============ BGLOAD model[%d]=%s alloc=%x\n", model, dir, info->geo_size);
    lbl_80344E88 = model;
    bg_models[model].objects = NULL;
    bg_models[model].textures = NULL;
    bg_models[model].lightmaps = NULL;
    bg_models[model].state = 0;
    bg_models[model].done = 0;
    bg_models[model].counter = pbGetCPUTime();
    strncpy(lbl_802A5D1C[model], dir, 32);
    lbl_802A5D1C[model][31] = '\0';
    lbl_80344E88 = model;
    return model;
}

/* Does the next step of the background load. Returns 1 when there is nothing left to do. */
int MBOX_BGLoadModelDone(void) {
    PBGLOBALS* globals = gWinGlobals;
    modelinfo* bg;
    PBMODELINFO* info;
    int model;
    void* dest;
    int size;

    if (lbl_80344E88 < 0) {
        return 1;
    }
    info = &globals->model->info[lbl_80344E88];
    bg = &bg_models[lbl_80344E88];
    model = lbl_80344E88;
    switch (bg->state) {
    case 0:
        dest = info->header;
        size = globals->model->info[model].geo_size;
        info->unready = PBM_LOADING_GEOM;
        bg->objects = StartFileRead(lbl_802A5D1C[model], objectsFile, 0, size, dest, BGLoadObjects);
        bg->state = 1;
        bulletproof_printf("MBOX loading(%d): %s/objects.ps2 [Time=%d]\n", model, lbl_802A5D1C[model],
                           gClockFrameNumber);
        break;
    case 1:
        if (bg->objects->done != FINFO_IN_USE) {
            bg->objects->done = FINFO_FREE;
            SetupModel(model, lbl_802A5D1C[model]);
            bg->objects = NULL;
            bg->state = 2;
            bg->counter = pbGetCPUTime();
            if (info->unready >= PBM_ERROR) {
                return 1;
            }
            info->unready = PBM_LOADING_BG_PTEX;
        }
        break;
    case 2:
        size = info->tex_size;
        dest = (u8*)info->header + info->geo_size;
        info->unready = PBM_LOADING_BG_TEX;
        bg->textures = StartFileRead(lbl_802A5D1C[model], texturesFile, 0, size, dest, BGLoadTextures);
        bg->state = 3;
        bulletproof_printf("MBOX loading(%d): %s/textures.ps2 [Time=%d]\n", model, lbl_802A5D1C[model],
                           gClockFrameNumber);
        break;
    case 3:
        if (bg->textures->done != FINFO_IN_USE) {
            bg->textures->done = FINFO_FREE;
            bg->textures = NULL;
            bg->state = 4;
            bg->counter = pbGetCPUTime();
            fn_800C7214(model);
            if (info->unready >= PBM_ERROR) {
                return 1;
            }
            info->unready = PBM_READY;
        }
        break;
    case 4:
        bulletproof_printf("MBOX loading(%d) %s: done [TIME=%d]\n", model, lbl_802A5D1C[model],
                           gClockFrameNumber);
        lbl_80344E88 = -1;
        bg->done = 1;
        return 1;
    }
    return 0;
}
