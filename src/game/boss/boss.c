#include "types.h"

/* Boss subsystem (GCN BOSS.OBJ, 0x8001A960-0x8001BC88). Function names are the
 * real ones from the Xbox build's BOSS.OBJ (shell3D.pdb), and so are
 * HealthMeterY, genang, spew_tab and boss1_items.
 *
 * The file is built with deferred inlining, so MWCC emits the functions in the
 * reverse of the order below. It is the order of the Xbox object, except that
 * SkorneSpewItems stands behind BossSpewCoins: its constants come first in the
 * GameCube pool. BossSpewCoins expands it, and the linker drops its own copy. */

/* Copy three floats as one expression. The name is made up. That this was a
 * macro is a conclusion: StartSpewItem is only short enough for automatic
 * inlining when each of its two vector copies counts as one statement. */
#define COPY_VEC3(dst, src) \
    ((dst)[0] = (src)[0], (dst)[1] = (src)[1], (dst)[2] = (src)[2])

/* ------------------------------------------------------------------ */
/* small data                                                          */
/* ------------------------------------------------------------------ */
int   gBoss3A4;         /* 0x803443A4 */
void* gBossObj;         /* 0x803443A0 (8-byte record: ptr + unk) */
int   gBossType;        /* 0x8034439C */
int   gBoss398;         /* 0x80344398 */
int   gBossKeyBlit;     /* 0x80344394 */
int   gNumSpewItems;    /* 0x80344390 */
int   HealthMeterNextX; /* 0x8034438C */
int   HealthMeterX;     /* 0x80344388 */
int   HealthMeterNum;   /* 0x80344384 */
int   gBossDying;       /* 0x80344380 */
int   gBossDead;        /* 0x8034437C */
int   gBossActive;      /* 0x80344378 */

int HealthMeterY = 8;                                  /* 0x80343B70 */
f32 genang[2] = { 0.785398163f, -0.785398163f };       /* 0x80343B74 */

/* Local view of the item that PlaceItem returns (struct item, see
 * include/game/item.h, 0xf0 bytes). Not included here, because this file still
 * has its own PlaceItem declaration. The last fields are the powerup form of
 * Item.data, with the names of the Xbox PDB. */
typedef struct SpewObjView {
    u8  _0[0x4];           /* info ptr */
    u8  objgrp[0x30];      /* 0x04 embedded OBJGRP (worldmat rows 0-2)   */
    f32 worldPos[3];       /* 0x34 objgrp.worldmat[3][0..2] world position */
    u8  _40[0xc4 - 0x40];
    s16 active;            /* 0xc4 */
    u8  _c6[0xdc - 0xc6];
    s32 properties;        /* 0xdc */
    s32 value;             /* 0xe0 */
    f32 duration;          /* 0xe4 */
    void* container;       /* 0xe8 */
    s16 nograb;            /* 0xec */
} SpewObjView;

typedef struct SpewItem {
    /* 0x0 */ SpewObjView* obj;
    /* 0x4 */ f32 vel[3];
} SpewItem;

/* The target addresses this whole block from HealthMeterBG. MWCC keeps the
 * written order only for static variables, and no other file uses these. */
static void* HealthMeterBG[3][2];      /* 0x8023E608 */
static void* HealthMeterFG[3][2];      /* 0x8023E620 */
static int   HealthMeterNPieces[3];    /* 0x8023E638 */
static f32   HealthMeterValue[3];      /* 0x8023E644 */
static f32   HealthMeterMaxValue[3];   /* 0x8023E650 */
static int   HealthMeter65C[3];        /* 0x8023E65C */
static int   HealthMeter668[3];        /* 0x8023E668 */
static SpewItem gSpewItems[32];        /* 0x8023E674, 0x200 */
f32   gBossPos[3];                     /* 0x8023E874, also used by other files */

/* Coins per world: bronze, silver, gold. 0x801189E0 */
s32 spew_tab[14][3] = {
    { 0, 0, 0 }, { 2, 1, 1 }, { 0, 5, 0 }, { 2, 1, 2 }, { 2, 0, 2 },
    { 0, 0, 0 }, { 0, 0, 4 }, { 4, 1, 0 }, { 0, 0, 0 }, { 0, 3, 2 },
    { 0, 0, 3 }, { 0, 4, 1 }, { 0, 0, 0 }, { 0, 0, 0 },
};

typedef struct BossItem {
    /* 0x00 */ char name[16];
    /* 0x10 */ s32  value;
    /* 0x14 */ s32  properties;
    /* 0x18 */ f32  duration;
} BossItem; /* 0x1c */

BossItem boss1_items[4] = {            /* 0x80118A88 */
    { "BGNTR_IC", 0, 0x4000, 240.0f },
    { "BMASK_IC", 0, 0x2000, 240.0f },
    { "BHORN_IC", 0, 0x1000, 240.0f },
    { "BGNTL_IC", 0, 0x8000, 240.0f },
};

/* ------------------------------------------------------------------ */
/* shared externs (owned by other TUs)                                */
/* ------------------------------------------------------------------ */
extern int lbl_803444E0;
extern int sMusicSubIndex;
extern int sMusicSubState;

extern void add_target(int obj);
extern void* CritterTypeLoaded(int a, int b);
struct Critter;
extern struct Critter* CritterNewInst(s32 type, s32 subtype, f32 initmat[4][4]);
extern void* CopyMat4(void* a, void* b);
extern void* PlaceItem(s32 a, s32 b, char* name, void* mat);
extern void YawVec3(void* axis, f32* out, f32 angle);
extern f32  Random(f32 a);
extern s32  StartFXSub(s32 type, f32* pos, u32 fla, u32 flb, f32 time);
extern void SfxSetDamage(f32 damage, f32 radius, f32 delay, s32 idx, s32 type, s32 owner);

extern f32         gIdentityMatrix[16];      /* item matrix template */
extern s32         lbl_8034476C;             /* coin count multiplier */
extern s32         sMusicTrackHi;            /* world index */
extern f32         gClockFrameStep;          /* physics timestep */
extern f32         lbl_80344880;             /* ground-probe height */

extern f32  FloorPos(f32 fallback, f32 radius, f32* position, s32 mode);
extern void UpdateObjWorldMat(void* p);

extern int   sprintf(char* buf, const char* fmt, ...);
extern void  ErrorPrintf(const char* fmt, ...);
extern void* MBNewBlit(char* name, int x, int flags);
extern void  MBBlitSetAlpha(void* blit, int a);

extern void StartGoodWizard(void);
extern int  GetWorldOrder(int worldIdx);
extern void PlayerGiveRune(int i, int worldOrder);
extern int  InitCustomEffect(void* buf, char* name, int c, int d);
extern int  SfxSetMorph(f32 a, int blit, int e2, int d);
extern void fn_8009F340(f32* pos);
extern void mbBlitInit3414(void* blit, int a);
typedef struct BossPlayerView {
    u8 _0[232];
    s32 state;
    u8 _ec[0x335c - 236];
} BossPlayerView;
extern BossPlayerView gPlayers[];     /* per-slot item/rune records (0x335c) */
extern void* sItemFile1Buf;

extern void mbBlitProject(void* blit, int alpha, int c);
extern void mbBlitSetupVerts(void* blit, f32 a, f32 b, f32 c, f32 d);
extern void MBBlitSetColor(void* blit, u32 color);
extern u32  gFrameTicks;                 /* meter approach rate */

struct BossObjView {
    u8  _0[0x20];
    f32 dir[3];   /* 0x20 */
    u8  _2c[4];
    f32 pos[3];   /* 0x30 */
};

/* Local view of struct Enemy (include/game/enemy.h, 0x394 bytes) with the
 * fields BossGenerateEnemy sets. */
typedef struct BossEnemyView {
    u8  _0[0x240];
    f32 pyr[3];         /* 0x240 pitch/yaw/roll   */
    f32 ang;            /* 0x24c facing angle     */
    f32 angbak;         /* 0x250                  */
    u8  _254[0x2ec - 0x254];
    f32 birth_pos[3];   /* 0x2ec spawn position    */
    u8  _2f8[0x394 - 0x2f8];
} BossEnemyView;

extern BossEnemyView gEnemies[];
extern s32 generate_enemy(f32* pos, s32 type, s32 level, f32* dir, s32 spew,
                          void* gen, s32 imp, f32 ang);
extern f32 atan2(f32 y, f32 x);

/* Local view of struct Critter (include/game/critter.h, 0xae0 bytes) and of
 * the three header values BossDeath adds to the position. */
typedef struct BossCritterHeaderView {
    u8  _0[0xd0];
    f32 offset[3];            /* 0x0d0 meaning not verified */
} BossCritterHeaderView;

typedef struct BossCritterView {
    u8    _0[0x4];
    BossCritterHeaderView* hdr; /* 0x004 CritterHeader* */
    u8    _8[0xc - 0x8];
    f32   mtx[3][4];          /* 0x00c world transform (3x4 Mtx)          */
    u8    _3c[0x418 - 0x3c];
    f32   prevMovePathPos[3]; /* 0x418 prior-frame movePathPos snapshot   */
    u8    _424[0xac4 - 0x424];
    s16   pausecnt;           /* 0xac4 anim pause counter                 */
} BossCritterView;

void SkorneSpewItems(f32 v, f32* pos, f32* dir);

void BossInit(void) {
    int i, j;

    gBossActive = 0;
    gBossObj = 0;
    gBossDead = 0;
    gBossDying = 0;
    gBossKeyBlit = -1;
    gNumSpewItems = 0;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            HealthMeterBG[i][j] = 0;
            HealthMeterFG[i][j] = 0;
        }
    }
}

void AddBoss(f32 mat[4][4]) {
    gBossObj = 0;
    COPY_VEC3(gBossPos, mat[3]);
    if (CritterTypeLoaded(4, 0)) {
        gBossObj = CritterNewInst(4, 0, mat);
    }
}

/* Boss type 44: spawn the two escort adds beside the boss. */
void BossGenerateEnemy(struct BossObjView* o) {
    f32 pos[3];
    f32 vec[3];
    s32 i;
    BossEnemyView* e;
    f32 zero = 0.0f;
    f32 vz;

    switch (gBossType) {
    case 44:
        for (i = 0; i < 2; i++) {
            YawVec3(o->dir, vec, genang[i]);
            pos[0] = 3.0 * vec[0] + o->pos[0];
            pos[1] = 3.0 * vec[1] + o->pos[1];
            pos[2] = 3.0 * vec[2] + o->pos[2];
            e = &gEnemies[generate_enemy(pos, 27, 3, vec, -1, 0, 1, 1.0f)];
            vz = vec[2];
            e->ang = atan2(vec[0], vz);
            e->angbak = e->ang;
            e->pyr[0] = zero;
            e->pyr[1] = e->ang;
            e->pyr[2] = zero;
            COPY_VEC3(e->birth_pos, o->pos);
        }
        break;
    }
}

void BossDying(void) {
    gBossDying = 1;
}

void BossDeath(void) {
    int i;
    int j;
    BossCritterView* obj;
    int e1;
    int e2;
    f32 pos[3];
    u8 unused[40]; /* unrecovered: the target's stack frame is this much larger */

    StartGoodWizard();
    gBossDead = 1;
    for (i = 0; i < 4; i++) {
        int state = gPlayers[i].state;
        if (state == 1 || state == 8) {
            PlayerGiveRune(i, GetWorldOrder(sMusicTrackHi));
        }
    }
    obj = gBossObj;
    COPY_VEC3(pos, obj->prevMovePathPos);
    pos[0] = obj->hdr->offset[0] + pos[0];
    pos[1] = obj->hdr->offset[1] + pos[1];
    pos[2] = obj->hdr->offset[2] + pos[2];
    if (gBossType < 42) {
        e1 = InitCustomEffect(sItemFile1Buf, "BOSSKEY", 0, 0);
        e2 = InitCustomEffect(sItemFile1Buf, "BOSSKEY2", 0, 0);
        gBossKeyBlit = StartFXSub(e1, pos, 0x80000040, 0x880, 0.0f);
        SfxSetMorph(30.0f, gBossKeyBlit, e2, 0);
        fn_8009F340(pos);
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            if (HealthMeterBG[i][j] != 0) {
                mbBlitInit3414(HealthMeterBG[i][j], 1);
            }
            if (HealthMeterFG[i][j] != 0) {
                mbBlitInit3414(HealthMeterFG[i][j], 1);
            }
        }
    }
}

void BossActivate(BossCritterView* obj, int flag) {
    gBossActive = 1;
    if (lbl_803444E0 == 0) {
        lbl_803444E0 = 1;
        add_target((int)obj->mtx);
    }
    if (flag != 0) {
        sMusicSubIndex = 1;
        sMusicSubState = 1;
    }
}

void HealthMeterInit(void) {
    HealthMeterNum = 0;
    HealthMeterX = 0;
    HealthMeterNextX = 0;
}

int HealthMeterStart(f32 v, char* name, int n, int p, int x, int y, int flag) {
    int num;
    int i;
    char buf[32];

    num = HealthMeterNum;
    if (num >= 3) {
        ErrorPrintf("Too many health meters: %d", HealthMeterNum);
        return -1;
    }
    HealthMeterNum++;
    if (flag != 0) {
        HealthMeterX = HealthMeterNextX;
        HealthMeterNextX = HealthMeterNextX + p;
        for (i = 0; i < n; i++) {
            sprintf(buf, "%s%sMETER_BG%d", name, (*name != 0) ? "_" : "", i + 1);
            HealthMeterBG[num][i] = MBNewBlit(buf, HealthMeterX + i * 256, HealthMeterY);
            MBBlitSetAlpha(HealthMeterBG[num][i], 112);
        }
    }
    for (i = 0; i < n; i++) {
        sprintf(buf, "%s%sMETER_FG%d", name, (*name != 0) ? "_" : "", i + 1);
        HealthMeterFG[num][i] = MBNewBlit(buf, HealthMeterX + i * 256, HealthMeterY);
        MBBlitSetAlpha(HealthMeterFG[num][i], 112);
    }
    HealthMeterNPieces[num] = n;
    HealthMeterMaxValue[num] = v;
    HealthMeterValue[num] = v;
    HealthMeter65C[num] = x;
    HealthMeter668[num] = y;
    return num;
}

void HealthMeterUpdate(f32 v, int meter) {
    int i;
    int flags;
    int flags2;
    int a1;
    int a2;
    f32 pct;
    f32 cv;

    if (v < 0.0f) {
        v = 0.0f;
    }
    if (HealthMeterValue[meter] > v) {
        f32 nv = HealthMeterValue[meter] - (f32)(gFrameTicks * 3);
        HealthMeterValue[meter] = nv;
        if (nv < v) {
            HealthMeterValue[meter] = v;
        }
    } else if (HealthMeterValue[meter] < v) {
        f32 nv = HealthMeterValue[meter] + (f32)(gFrameTicks * 3);
        HealthMeterValue[meter] = nv;
        if (nv > v) {
            HealthMeterValue[meter] = v;
        }
    }
    flags = HealthMeter65C[meter];
    flags2 = HealthMeter668[meter];
    if (HealthMeterNPieces[meter] == 2) {
        if (HealthMeterFG[meter][0] == 0 || HealthMeterFG[meter][1] == 0) {
            return;
        }
        pct = (f32)(2.0 * (HealthMeterValue[meter] / HealthMeterMaxValue[meter]));
        if (pct >= 1.0) {
            cv = -1.0f;
        } else {
            cv = (f32)(pct * (f32)(256 - flags) + (f32)flags);
        }
        a1 = (int)cv;
        pct = (f32)(pct - 1.0);
        if (pct <= 0.0) {
            cv = 0.0f;
        } else {
            cv = (f32)(pct * (f32)(256 - flags2));
        }
        a2 = (int)cv;
        mbBlitProject(HealthMeterFG[meter][0], a1, 0);
        if (a1 < 0) {
            mbBlitSetupVerts(HealthMeterFG[meter][0], -1.0f, 1.0f, -1.0f, -1.0f);
        } else {
            mbBlitSetupVerts(HealthMeterFG[meter][0], -1.0f,
                             (f32)(0.00390625 * (f32)a1), -1.0f, -1.0f);
        }
        mbBlitProject(HealthMeterFG[meter][1], a2, 0);
        mbBlitSetupVerts(HealthMeterFG[meter][1], -1.0f,
                         (f32)(0.00390625 * a2), -1.0f, -1.0f);
    } else {
        if (HealthMeterFG[meter][0] == 0) {
            return;
        }
        pct = HealthMeterValue[meter] / HealthMeterMaxValue[meter];
        if (pct <= 0.0) {
            cv = 0.0f;
        } else {
            cv = (f32)(pct * (f32)(256 - (flags + flags2)));
        }
        a1 = (int)cv;
        mbBlitProject(HealthMeterFG[meter][0], a1, 0);
        mbBlitSetupVerts(HealthMeterFG[meter][0], -1.0f,
                         (f32)(0.00390625 * a1), -1.0f, -1.0f);
    }
    for (i = 0; i < HealthMeterNPieces[meter]; i++) {
        if (HealthMeterBG[meter][i] != 0) {
            if (((BossCritterView*)gBossObj)->pausecnt > 0) {
                MBBlitSetColor(HealthMeterBG[meter][i], 0xff8080ff);
            } else {
                MBBlitSetColor(HealthMeterBG[meter][i], 0xffffffff);
            }
        }
    }
}

/* Throw one item out of the boss. Returns its slot, or -1. */
static int StartSpewItem(int b, int c, char* name, int value, int properties,
                         f32 duration, f32* pos, f32* vel) {
    f32 mat[4][4];

    if (gNumSpewItems >= 32) {
        return -1;
    }
    CopyMat4(gIdentityMatrix, mat);
    COPY_VEC3(mat[3], pos);
    gSpewItems[gNumSpewItems].obj = PlaceItem(b, c, name, mat);
    if (gSpewItems[gNumSpewItems].obj == 0) {
        return -1;
    }
    COPY_VEC3(gSpewItems[gNumSpewItems].vel, vel);
    if (b == 1) {
        gSpewItems[gNumSpewItems].obj->value = value;
        gSpewItems[gNumSpewItems].obj->properties = properties;
        gSpewItems[gNumSpewItems].obj->duration = duration;
        gSpewItems[gNumSpewItems].obj->nograb = 120;
    }
    gNumSpewItems++;
    return gNumSpewItems - 1;
}

/* Slow one velocity component down. The name is made up, the Xbox list has no
 * such function, so the original may have written this out twice. */
static inline void clampAxis(f32* p, f32 lim) {
    if (*p > lim) {
        *p = *p - lim * *p;
    } else if (*p < -lim) {
        *p = *p - lim * *p;
    } else {
        *p = 0.0f;
    }
}

void ProcessSpewItems(void) {
    SpewObjView* obj;
    int i;
    f32 lim;
    f32 y;
    f32 floor;
    f32 h;

    for (i = 0; i < gNumSpewItems; i++) {
        obj = gSpewItems[i].obj;
        if (obj == NULL) {
            continue;
        }
        if (obj->active & 0x100) {
            gSpewItems[i].obj = NULL;
            continue;
        }
        obj->worldPos[0] += gClockFrameStep * gSpewItems[i].vel[0];
        obj->worldPos[1] += gClockFrameStep * gSpewItems[i].vel[1];
        obj->worldPos[2] += gClockFrameStep * gSpewItems[i].vel[2];
        lim = 0.5 * gClockFrameStep;
        y = obj->worldPos[1];
        h = 10.0f;
        if (gSpewItems[i].vel[1] <= 0.0f) {
            floor = 1.0 + FloorPos(lbl_80344880, 1.0f, obj->worldPos, 0);
            h = y - floor;
            if (h < 0.1) {
                gSpewItems[i].vel[1] = 0.4 * -gSpewItems[i].vel[1];
                if (gSpewItems[i].vel[1] < 0.1) {
                    gSpewItems[i].vel[1] = 0.0f;
                }
                obj->worldPos[1] = floor;
                lim = 4.0 * gClockFrameStep;
            }
        }
        if (h >= 0.1) {
            gSpewItems[i].vel[1] -= 32.0f * gClockFrameStep;
        }
        clampAxis(&gSpewItems[i].vel[0], lim);
        clampAxis(&gSpewItems[i].vel[2], lim);
        UpdateObjWorldMat(gSpewItems[i].obj->objgrp);
    }
}

void BossSpewCoins(f32 v, f32* pos, f32* dir) {
    f32 vec[3];
    f32 step;
    f32 angle;
    int i;
    int n;
    int h;

    h = StartFXSub(0, pos, 34, 0, 5.0f);
    SfxSetDamage(1000.0f, 1000.0f, 0.0f, h, 0, 0);

    if (gBossType == 42) {
        SkorneSpewItems(v, pos, dir);
    } else if (lbl_8034476C != 0) {
        n = lbl_8034476C * spew_tab[sMusicTrackHi][0];
        if (n != 0) {
            step = 2.0f * v / (f32)n;
            angle = -v + 0.5 * step;
            for (i = 0; i < n; i++) {
                vec[0] = dir[0] * (0.85 + Random(0.1f));
                vec[1] = dir[1] * (0.85 + Random(0.1f));
                vec[2] = dir[2] * (0.85 + Random(0.1f));
                YawVec3(dir, vec, angle);
                StartSpewItem(1, 1, "COIN_BRONZE", 500, 0, 0.0f, pos, vec);
                angle += step;
            }
        }
        n = lbl_8034476C * spew_tab[sMusicTrackHi][1];
        if (n != 0) {
            step = 2.0f * v / (f32)n;
            angle = -v + 0.5 * step;
            for (i = 0; i < n; i++) {
                vec[0] = dir[0] * (0.8 + Random(0.1f));
                vec[1] = dir[1] * (0.8 + Random(0.1f));
                vec[2] = dir[2] * (0.8 + Random(0.1f));
                YawVec3(dir, vec, angle);
                StartSpewItem(1, 1, "COIN_SILVER", 1000, 0, 0.0f, pos, vec);
                angle += step;
            }
        }
        n = lbl_8034476C * spew_tab[sMusicTrackHi][2];
        if (n != 0) {
            step = 2.0f * v / (f32)n;
            angle = -v + 0.5 * step;
            for (i = 0; i < n; i++) {
                vec[0] = dir[0] * (0.75 + Random(0.1f));
                vec[1] = dir[1] * (0.75 + Random(0.1f));
                vec[2] = dir[2] * (0.75 + Random(0.1f));
                /* the game turns vec itself here, not dir as above */
                YawVec3(vec, vec, angle);
                StartSpewItem(1, 1, "COIN_GOLD", 5000, 0, 0.0f, pos, vec);
                angle += step;
            }
        }
    }
}

void SkorneSpewItems(f32 v, f32* pos, f32* dir) {
    f32 vec[3];
    f32 step;
    f32 angle;
    int i;

    step = 2.0f * v / 4.0f;
    angle = -v + 0.5 * step;
    for (i = 0; i < 4; i++) {
        YawVec3(dir, vec, angle);
        StartSpewItem(1, 9, boss1_items[i].name, boss1_items[i].value,
                      boss1_items[i].properties, boss1_items[i].duration, pos, vec);
        angle += step;
    }
}
