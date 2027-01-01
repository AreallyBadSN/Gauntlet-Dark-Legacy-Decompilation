/* Boss camera (GCN BOSSCAM.OBJ, 0x8001BC88-0x8001EAE0). Function names are the
 * real ones from the Xbox build's BOSSCAM.OBJ (shell3D.pdb). So are the names of
 * the helpers that the GameCube build expands in their callers: LimitCamVal,
 * BossCamGetCurrent, BossCamLimit, BossCamStartCalc, BossCamSelectCalc and
 * GetBossCamViewDist. Their bodies and parameters are conclusions from the
 * callers. GetPlayerViewDist is both expanded and kept.
 *
 * The file is built with deferred inlining, so MWCC emits the functions in the
 * reverse of the order below.
 *
 * Made up: the names of the struct fields, the macros, VecYaw and the locals.
 * The arrays called unused* only hold places in the stack frame. What the
 * original had there is not known. Some locals that only pass a value on, such as
 * maxVel, stopVel and x, y, z, were chosen because they fit the frame, too. */

#include "game/ml_text.h"
#include "types.h"
#include "game/camera.h"
#include "game/effect.h"
#include "game/gamemode.h"
#include "game/leveldata.h"
#include "game/player.h"

#define PI 3.141592654
#define TWO_PI 6.283185308
#define RAD2DEG(a) (1.0 / PI * (180.0 * (a)))
#define DEG2RAD(a) (1.0 / 180.0 * (PI * (a)))
#define CLAMP(v, lo, hi) ((v) < (lo) ? (lo) : (v) > (hi) ? (hi) : (v))
#define WRAP_ANGLE(a) ((a) > PI ? (a) - TWO_PI : (a) <= -PI ? TWO_PI + (a) : (a))

/* The boss camera itself: the same 0x1B0 record as NcCamera (game/newcam.h). */
typedef struct GameCam {
    f32 mat[3][4];
    f32 pos[3];          /* 0x030 */
    u8 pad_03C[4];
    f32 planes[4][4];    /* 0x040 */
    u8 pad_080[0x24];
    f32 attn[3];         /* 0x0A4 */
    f32 ref[3];          /* 0x0B0 */
    f32 attnDir[3];      /* 0x0BC */
    f32 attnDirVel[3];   /* 0x0C8 */
    f32 attnDist;        /* 0x0D4 */
    f32 attnDistVel;     /* 0x0D8 */
    f32 maxDist;         /* 0x0DC */
    f32 dir[3];          /* 0x0E0 */
    f32 yaw;             /* 0x0EC */
    f32 yawVel;          /* 0x0F0 */
    f32 dist;            /* 0x0F4 */
    f32 distVel;         /* 0x0F8 */
    f32 distFrac;        /* 0x0FC */
    f32 viewDist;        /* 0x100 */
    f32 pitch;           /* 0x104 */
    f32 pitchVel;        /* 0x108 */
    u8 pad_10C[0x1B0 - 0x10C];
} GameCam;

/* Per-level settings, level_data.bosscam. */
typedef struct bosscam_data {
    u32 flags;
    f32 yawRange;        /* 0x04 */
    f32 cosYawRange;     /* 0x08 */
    f32 minDist;         /* 0x0C */
    f32 playerMinDist;   /* 0x10 */
    f32 maxDist;         /* 0x14 */
    f32 playerMaxDist;   /* 0x18 */
    f32 minPitch;        /* 0x1C */
    f32 maxPitch;        /* 0x20 */
    f32 nearOffset[3];   /* 0x24 */
    f32 farOffset[3];    /* 0x30 */
    f32 keyOffset[3];    /* 0x3C */
    f32 wizOffset[3];    /* 0x48 */
} BossCamParams;

typedef struct BossModel {
    u8 pad_00[0x78];
    f32 radius;          /* 0x78 */
} BossModel;

typedef struct BossObj {
    u8 pad_000[4];
    BossModel* model;    /* 0x004 */
    u8 pad_008[0x44];
    f32 pos[3];          /* 0x04C */
    u8 pad_058[0x3D8 - 0x58];
    f32 mat[4][4];       /* 0x3D8 */
    f32 attn[3];         /* 0x418 */
} BossObj;

typedef struct GoodWizState {
    u8 pad_00[0x40];
    f32 pos[3];          /* 0x40 */
    u8 pad_4C[0x14];
    void* node;          /* 0x60 */
} GoodWizState;

typedef struct Transmitter {
    s32 type;
    f32 pos[3];          /* 0x04 */
    u8 pad_10[4];
    f32 pyr[3];          /* 0x14 */
} Transmitter;

typedef struct ViewWindow {
    u8 pad_000[0x24];
    f32 tanAng;          /* 0x24 */
    f32 tanHang;         /* 0x28 */
    f32 cotAng;
    f32 cotHang;
    f32 cosAng;          /* 0x34 */
    f32 cosHang;         /* 0x38 */
    u8 pad_03C[0x20];
    f32 nearZ;           /* 0x5C */
    f32 farZ;
    f32 camMat[3][4];    /* 0x64 */
    f32 camPos[3];       /* 0x94 */
} ViewWindow;

typedef struct TriggerNode {
    u8 pad_00[0x10];
    u32 flags;
} TriggerNode;

extern BossObj* gBossObj;
extern s32 gBossDead;
extern s32 gBossDying;
extern s32 gBossType;
extern s32 gBossActive;
extern s32 gBossKeyBlit;
extern s32 gFrameTicks;
extern f32 gClockFrameStep;
extern f32 gClockFrameReciprocal;
extern f32 gCameraWindowScaleX;
extern f32 gCameraWindowScaleY;
extern s64 gControllerButtons;
extern s32 gGameMode;
extern s32 gScriptedCameraState;
extern level_data* gCurLevel;
extern Player gPlayers[4];
extern Effect Effects[];
extern Transmitter* CurTransmitter;
extern ViewWindow* lbl_80344EE8;
extern GoodWizState lbl_8023E558;
extern s32 good_wiz_state;
extern void* lbl_80257630[4];
extern f32 lbl_80127D40[];
extern s32 lbl_80343C5C;
extern s32 lbl_803444E0;
extern s32 lbl_8034453C;
extern s32 lbl_803447B8;
extern s32 lbl_803447DC;
extern s32 lbl_80344A80;
extern s32 lbl_80344BF8;

extern void* memset(void* dst, int val, size_t n);
extern size_t strlen(const char* s);
extern s32 sprintf(char* s, const char* fmt, ...);
extern f64 __frsqrte(f64 x);
extern f64 __fabs(f64 x);
extern f32 sin(f32 x);
extern f32 cos(f32 x);
extern f32 atan2(f32 y, f32 x);
extern f32 NormalVector(f32* vec);
extern f32 NormalVector2D(f32* vec);
extern f64 SlowNormalVector2D(f32* vec);
extern void YawVec3(f32* axis, f32* out, f32 angle);
extern void PitchVec3(f32* in, f32* out, f32 angle);
extern void GetYawPitch(f32* dir, f32* yaw, f32* pitch);
extern void ExtractYPR(void* mtx, f32* pyr);
extern void MulBodyVecMat4(f32* in, f32* out, void* mtx);
extern void MulVecMat4(f32* in, f32* out, void* mtx);
extern void LookInDirection(f32* dir, void* mtx);
extern void CamReset(GameCam* camera);
extern void CalcFrustrumNormals(f32* dir, f32* attn, f32* planes, f32 yaw);
extern void DoShake(f32* pos, f32* attn);
extern f32 GetPlayerAvgPos(f32* out, f32* max, f32* min, s32 mode);
extern void StdCamFreeze(void);
extern void StdCamReturn(void);
extern void do_camera(void);
extern void chg_target_state(s32 mode);
extern void DisablePlayerControls(void);
extern void EnablePlayerControls(void);
extern void vibrators_off(void);
extern void MBCameraUpdate(f32* position, void* matrix);
extern void* MBNewTempBlit(s32 texture, s32 x, s32 y, s32 width, s32 height);
extern void MBBlitSetColor(void* blit, u32 color);
extern void mbBlitCvtCoord(void* blit, f32 depth);
extern void mbBlitInit3414(void* blit, s32 enabled);
extern void FatalError(char* fmt, u32 code);
extern s32 fn_800629B0(void);
extern s32 fn_8006DC2C(Player* ps, f32* dpos, s32 arg);
extern void fn_8006DC64(GameCam* camera, Player* ps, f32* dpos, s32 arg);
extern Transmitter* fn_8006FBAC(f32* pos);
extern s32 camera_debug_supervisor(s32 a, f32* dpos);

/* Tuning values. The comments give the Xbox names, assigned by order, value and
 * use. The Xbox has two more in front of the last pair (CAMMAXPOSVEL, CAMPOSACCEL). */
f32 lbl_80343B80 = 160.0f;      /* BOSS_MIN_FLIP_ANGLE, degrees */
f32 lbl_80343B84 = 0.85f;       /* BOSS_DIST_FACTOR */
f32 lbl_80343B88 = 1.5707964f;  /* CAMMAXYAWVEL */
f32 lbl_80343B8C = 0.5235988f;  /* CAMYAWACCEL */
f32 lbl_80343B90 = 1.5707964f;  /* CAMMAXPITCHVEL */
f32 lbl_80343B94 = 0.2617994f;  /* CAMPITCHACCEL */
f32 lbl_80343B98 = 200.0f;      /* CAMMAXDISTVEL */
f32 lbl_80343B9C = 75.0f;       /* CAMDISTACCEL */
f32 lbl_80343BA0 = 20.0f;       /* CAMMAXDIRVEL */
f32 lbl_80343BA4 = 20.0f;       /* CAMDIRACCEL */
s32 lbl_80343BA8 = 48;          /* BORDER_HT */

/* Zero-initialised variables come out in reverse order (deferred inlining). */
GameCam* gGameCamera;
BossCamParams* lbl_803443D0;
s32 gPointViewClipFlags;
s32 gPointViewNearPlane;
TriggerNode* lbl_803443C4;
s32 lbl_803443C0;
s32 lbl_803443BC;
s32 lbl_803443B8;
s32 gTriggerCameraState;
s32 lbl_803443B0;
s32 lbl_803443AC;
s32 lbl_803443A8;

GameCam gGameCameraData;
u8 gBossCamData[0x60];
f32 lbl_8023E8C0[3];
f32 lbl_8023E880[4][4];

f32 PointViewDist(f32* point, f32 dist);
void CamLimitPlayerDpos(GameCam* camera, Player* ps, f32* dpos, s32 arg);

static inline f32 sqrtf(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte(x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline f32 VecYaw(f32 x, f32 z) {
    return atan2(x, z);
}

static inline f32 fabsf(f32 x) {
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}

static f32 LimitCamVal2(f32 value, f32 target, f32 minVel, f32 maxVel, f32 accel, f32 stopScale,
                        f32* vel, s32 wrap) {
    f32 stopVel;
    f32 dv;
    f32 delta;
    f32 ad;
    f32 av;
    f32 v;
    f32 nv;
    f32 lim;

    delta = target - value;
    dv = accel * gClockFrameStep;
    if (wrap != 0) {
        delta = WRAP_ANGLE(delta);
    }
    ad = fabsf(delta);
    v = *vel;
    av = fabsf(v);
    stopVel = stopScale * maxVel;
    lim = gClockFrameStep * stopVel;
    if (stopScale > 0.0 && av < lim && ad < lim) {
        nv = 0.0f;
    } else if (ad < gClockFrameStep * (av + dv)) {
        nv = delta * gClockFrameReciprocal;
    } else {
        if (av / accel >= ad / av) {
            if (v > 0.0) {
                v -= dv;
                if (v < 0.0) {
                    v = 0.0f;
                }
            } else {
                v += dv;
                if (v > 0.0) {
                    v = 0.0f;
                }
            }
        } else if (delta > 0.0) {
            v += dv;
        } else {
            v -= dv;
        }
        nv = CLAMP(v, minVel, maxVel);
    }
    *vel = nv;
    value += nv * gClockFrameStep;
    return value;
}

static f32 LimitCamVal(f32 value, f32 target, f32 maxVel, f32 accel, f32 stopScale, f32* vel, s32 wrap) {
    f32 v;

    v = LimitCamVal2(value, target, -maxVel, maxVel, accel, stopScale, vel, wrap);
    return v;
}

void GameCameraInit(void) {
    gGameCamera = &gGameCameraData;
    lbl_803443A8 = 0;
    CamReset(gGameCamera);
    gCameraWindowScaleX = 1.0f;
    gCameraWindowScaleY = 1.0f;
}

/* Direction from the boss and the players to a point: the mean of the two
 * longest horizontal directions.  Returns how many were looked at. */
static f32 GetActualAvgVec(f32* out, f32* pos, s32 useBoss) {
    f32 v[3];
    f32 v1[3];
    f32 v2[3];
    f32 unused[3];
    f32 count;
    f32 len1;
    f32 len2;
    f32 len;
    f32 yaw1;
    f32 yaw2;
    f32 avg;
    s32 i;
    s32 n;

    count = 0.0f;
    len1 = 0.0f;
    len2 = 0.0f;
    n = 0;
    for (i = -1; i < 4; i++) {
        if (i < 0) {
            if (useBoss == 0) continue;
            v[0] = pos[0] - gBossObj->pos[0];
            v[1] = pos[1] - gBossObj->pos[1];
            v[2] = pos[2] - gBossObj->pos[2];
        } else {
            Player* ps = &gPlayers[i];
            if (ps->state != 1) continue;
            if (ps->hud_flags & 0x20) {
                v[0] = pos[0] - ps->saved_pos[0];
                v[1] = pos[1] - ps->saved_pos[1];
                v[2] = pos[2] - ps->saved_pos[2];
            } else {
                v[0] = pos[0] - ps->pos[0];
                v[1] = pos[1] - ps->pos[1];
                v[2] = pos[2] - ps->pos[2];
            }
        }
        len = NormalVector2D(v);
        if (len > len1) {
            if (len1 > 0.0) {
                v2[0] = v1[0];
                v2[1] = v1[1];
                v2[2] = v1[2];
                len2 = len1;
            }
            len1 = len;
            v1[0] = v[0];
            v1[1] = v[1];
            v1[2] = v[2];
            n++;
        } else if (len > len2) {
            len2 = len;
            v2[0] = v[0];
            v2[1] = v[1];
            v2[2] = v[2];
            n++;
        }
        count += 1.0;
    }
    if (n == 0) {
        count = 0.0f;
    } else {
        if (n == 1) {
            avg = VecYaw(v1[0], v1[2]);
            if (gControllerButtons & 1) {
                dbgTextPrintfCell(0xFFFF00, 1, 34, "YAW1: %.2f VEC1: %.2f %.2f %.2f ", RAD2DEG(avg), v1[0], v1[1], v1[2]);
            }
        } else {
            yaw1 = VecYaw(v1[0], v1[2]);
            yaw2 = VecYaw(v2[0], v2[2]);
            avg = 0.5 * (yaw1 + yaw2);
            avg = WRAP_ANGLE(avg);
            if (__fabs(WRAP_ANGLE(avg - yaw1)) > 1.570796327) {
                avg = WRAP_ANGLE(PI + avg);
            }
            if (__fabs(WRAP_ANGLE(yaw1 - yaw2)) > DEG2RAD(lbl_80343B80)) {
                if (__fabs(WRAP_ANGLE(gGameCamera->yaw - avg)) > 1.570796327) {
                    avg = WRAP_ANGLE(PI + avg);
                }
            }
            if (gControllerButtons & 1) {
                dbgTextPrintfCell(0xFFFF00, 1, 34, "YAW1: %.2f VEC1: %.2f %.2f %.2f ", RAD2DEG(yaw1), v1[0], v1[1], v1[2]);
                dbgTextPrintfCell(0xFFFF00, 1, 35, "YAW2: %.2f VEC2: %.2f %.2f %.2f ", RAD2DEG(yaw2), v2[0], v2[1], v2[2]);
            }
        }
        out[0] = -sin(avg);
        out[1] = 0.0f;
        out[2] = -cos(avg);
    }
    return count;
}

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
/* Add the boss to a mean position of `count` players, or take the middle of
 * the box around all of them. */
static void GetBossAvgPos(f32* out, f32 count, f32* min, f32* max, s32 mode) {
    f32* bpos = gBossObj->pos;
    s32 i;

    if (count <= 0.0) {
        out[0] = bpos[0];
        out[1] = bpos[1];
        out[2] = bpos[2];
    } else if (mode == 0) {
        f32 r;
        count += 1.0;
        r = 1.0 / count;
        out[0] *= (count - 1.0) * r;
        out[1] *= (count - 1.0) * r;
        out[2] *= (count - 1.0) * r;
        out[0] = bpos[0] * r + out[0];
        out[1] = bpos[1] * r + out[1];
        out[2] = bpos[2] * r + out[2];
    } else {
        f32 hi[3];
        f32 lo[3];

        if (max != NULL) {
            lo[0] = max[0];
            lo[1] = max[1];
            lo[2] = max[2];
        } else {
            lo[0] = -1.0e20f;
            lo[1] = -1.0e20f;
            lo[2] = -1.0e20f;
        }
        if (min != NULL) {
            hi[0] = min[0];
            hi[1] = min[1];
            hi[2] = min[2];
        } else {
            hi[0] = 1.0e20f;
            hi[1] = 1.0e20f;
            hi[2] = 1.0e20f;
        }
        for (i = 0; i < 3; i++) {
            hi[i] = MIN(hi[i], bpos[i]);
            lo[i] = MAX(lo[i], bpos[i]);
            out[i] = 0.5 * (hi[i] + lo[i]);
        }
    }
}

/* The smallest view distance of all players.  The position is summed in one
 * expression: only then the function is short enough for automatic inlining. */
static f32 GetPlayerViewDist(GameCam* cam) {
    f32 d;
    f32 best = 1.0e20f;
    f32 pt[3];
    f32 x;
    f32 y;
    f32 z;
    s32 i;

    for (i = 0; i < 4; i++) {
        Player* ps = &gPlayers[i];
        if (ps->state == 1) {
            x = ps->col_pos[0] + ps->dpos[0], pt[0] = x,
            y = ps->col_pos[1] + ps->dpos[1], pt[1] = y,
            z = ps->col_pos[2] + ps->dpos[2], pt[2] = z;
            d = ps->col_height;
            MulBodyVecMat4(pt, lbl_8023E8C0, cam);
            d = PointViewDist(lbl_8023E8C0, d);
            if (d < best) {
                best = d;
            }
        }
    }
    return best;
}

static void BossCameraStart(void) {
    lbl_803443D0 = gCurLevel->bosscam;
    if (lbl_803443D0 != NULL) {
        lbl_803443D0->cosYawRange = cos(lbl_803443D0->yawRange);
        if (0.0f == lbl_803443D0->playerMaxDist) {
            lbl_803443D0->playerMaxDist = lbl_803443D0->maxDist;
        }
        if (lbl_803443D0->farOffset[1] >= 999998.0) {
            lbl_803443D0->farOffset[0] = lbl_803443D0->nearOffset[0];
            lbl_803443D0->farOffset[1] = lbl_803443D0->nearOffset[1];
            lbl_803443D0->farOffset[2] = lbl_803443D0->nearOffset[2];
        }
        gGameCamera->maxDist = 1.5 * lbl_803443D0->playerMaxDist;
        if (lbl_80343C5C != 0) {
            gGameCamera->maxDist *= lbl_80343B84;
        }
    }
    gGameCamera->yawVel = 0.0f;
    gGameCamera->distVel = 0.0f;
    gGameCamera->pitchVel = 0.0f;
    gGameCamera->attnDir[0] = 0.0f;
    gGameCamera->attnDir[1] = 0.0f;
    gGameCamera->attnDir[2] = 0.0f;
    gGameCamera->attnDirVel[0] = 0.0f;
    gGameCamera->attnDirVel[1] = 0.0f;
    gGameCamera->attnDirVel[2] = 0.0f;
    gGameCamera->attnDist = 0.0f;
    gGameCamera->attnDistVel = 0.0f;
    gGameCamera->viewDist = 0.0f;
}

/* Take distance and angles from where the view is now. */
static inline void BossCamGetCurrent(void) {
    f32 d[3];

    d[0] = gGameCamera->attn[0] - lbl_80344EE8->camPos[0];
    d[1] = gGameCamera->attn[1] - lbl_80344EE8->camPos[1];
    d[2] = gGameCamera->attn[2] - lbl_80344EE8->camPos[2];
    gGameCamera->dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    GetYawPitch(d, &gGameCamera->yaw, &gGameCamera->pitch);
}

static void BossCamLimitAttn(f32* target) {
    char buf[36];
    f32 v[3];
    f32 len;
    f32 maxVel;
    s32 i;
    s32 col;

    v[0] = target[0] - gGameCamera->ref[0];
    v[1] = target[1] - gGameCamera->ref[1];
    v[2] = target[2] - gGameCamera->ref[2];
    if ((len = NormalVector(v)) <= 0.001) {
        gGameCamera->attnDist = 0.0f;
        gGameCamera->attnDistVel = 0.0f;
        gGameCamera->attnDir[0] = 0.0f;
        gGameCamera->attnDir[1] = 0.0f;
        gGameCamera->attnDir[2] = 0.0f;
        gGameCamera->attnDirVel[0] = 0.0f;
        gGameCamera->attnDirVel[1] = 0.0f;
        gGameCamera->attnDirVel[2] = 0.0f;
        gGameCamera->attn[0] = target[0];
        gGameCamera->attn[1] = target[1];
        gGameCamera->attn[2] = target[2];
        gGameCamera->ref[0] = target[0];
        gGameCamera->ref[1] = target[1];
        gGameCamera->ref[2] = target[2];
    } else if (gGameCamera->attnDist <= 0.0) {
        maxVel = lbl_80343B98;
            gGameCamera->attnDist = LimitCamVal(gGameCamera->attnDist, len, maxVel, lbl_80343B9C, 0.0f,
                                                &gGameCamera->attnDistVel, 0);
        gGameCamera->attnDir[0] = v[0];
        gGameCamera->attnDir[1] = v[1];
        gGameCamera->attnDir[2] = v[2];
        gGameCamera->attnDirVel[0] = 0.0f;
        gGameCamera->attnDirVel[1] = 0.0f;
        gGameCamera->attnDirVel[2] = 0.0f;
        gGameCamera->attn[0] = gGameCamera->attnDir[0] * gGameCamera->attnDist + gGameCamera->ref[0];
        gGameCamera->attn[1] = gGameCamera->attnDir[1] * gGameCamera->attnDist + gGameCamera->ref[1];
        gGameCamera->attn[2] = gGameCamera->attnDir[2] * gGameCamera->attnDist + gGameCamera->ref[2];
    } else {
        if (v[0] * gGameCamera->attnDir[0] + v[1] * gGameCamera->attnDir[1] + v[2] * gGameCamera->attnDir[2] < 0.965) {
            gGameCamera->attnDist = 0.0f;
            gGameCamera->ref[0] = gGameCamera->attn[0];
            gGameCamera->ref[1] = gGameCamera->attn[1];
            gGameCamera->ref[2] = gGameCamera->attn[2];
        } else {
            maxVel = lbl_80343B98;
            gGameCamera->attnDist = LimitCamVal(gGameCamera->attnDist, len, maxVel, lbl_80343B9C, 0.0f,
                                                &gGameCamera->attnDistVel, 0);
        }
        for (i = 0; i < 3; i++) {
            gGameCamera->attnDir[i] = LimitCamVal(gGameCamera->attnDir[i], v[i], lbl_80343BA0,
                                                   lbl_80343BA4, 0.0f, &gGameCamera->attnDirVel[i], 0);
        }
        gGameCamera->attn[0] = gGameCamera->attnDir[0] * gGameCamera->attnDist + gGameCamera->ref[0];
        gGameCamera->attn[1] = gGameCamera->attnDir[1] * gGameCamera->attnDist + gGameCamera->ref[1];
        gGameCamera->attn[2] = gGameCamera->attnDir[2] * gGameCamera->attnDist + gGameCamera->ref[2];
    }

    if (gControllerButtons & 16) {
        sprintf(buf, " ATN:%.2Lf %.2Lf %.2Lf", target[0], target[1], target[2]);
        col = strlen(buf) + 2;
        if (gControllerButtons & 1) {
            col = 63 - col;
            dbgTextPrintfCell(0xFFFF00, col, 34, " REF:%.2f %.2f %.2f", gGameCamera->ref[0], gGameCamera->ref[1], gGameCamera->ref[2]);
            dbgTextPrintfCell(0xFFFF00, col, 35, buf);
        }
    }
}

static inline void BossCamLimit(f32 yaw, f32 pitch, f32 dist) {
    gGameCamera->yaw = LimitCamVal(gGameCamera->yaw, yaw, lbl_80343B88, lbl_80343B8C,
                                    0.1f, &gGameCamera->yawVel, 1);
    gGameCamera->dist = LimitCamVal2(gGameCamera->dist, dist, 0.25 * -lbl_80343B98, lbl_80343B98, lbl_80343B9C,
                                     0.1f, &gGameCamera->distVel, 0);
    gGameCamera->pitch = LimitCamVal(gGameCamera->pitch, pitch, lbl_80343B90, lbl_80343B94,
                                      0.1f, &gGameCamera->pitchVel, 1);
    if ((gControllerButtons & 1) && (gControllerButtons & 16)) {
        dbgTextPrintfCell(0xFFFF00, 1, 33, "BCAM DY:%.2f DD:%.2f DP:%.2f ", RAD2DEG(yaw), dist, RAD2DEG(pitch));
    }
}

/* Follow the players (the boss is not active yet). */
static void BossCamPlayerCalc(void) {
    f32 count;
    f32 avg[3];
    f32 diff;
    f32 maxDist;
    f32 yaw;
    f32 pitch;
    f32 dist;
    f32 vd;
    u32 flags;
    Transmitter* tr;

    lbl_803444E0 = 0;
    maxDist = 1.5 * lbl_803443D0->playerMaxDist;
    gGameCamera->maxDist = maxDist;
    if (lbl_80343C5C != 0) {
        gGameCamera->maxDist *= lbl_80343B84;
    }
    count = GetPlayerAvgPos(avg, NULL, NULL, 2);
    if (lbl_803447B8 != 0) {
        tr = CurTransmitter;
    } else {
        tr = fn_8006FBAC(avg);
    }
    if (tr != NULL) {
        yaw = tr->pyr[1] - PI;
        yaw = WRAP_ANGLE(yaw);
    } else {
        yaw = 0.0f;
    }
    if (tr != NULL) {
        pitch = -tr->pyr[0];
    } else {
        pitch = 0.0f;
    }
    flags = lbl_803443D0->flags & ~0x300;
    gGameCamera->viewDist = GetPlayerViewDist(gGameCamera);
    vd = gGameCamera->viewDist;
    dist = gGameCamera->dist;
    if (vd < 0.0f) {
        flags |= 0x200;
        dist += 10.0;
    } else if (vd < 2.0 && dist < maxDist) {
        flags |= 0x200;
        dist += 2.0 * (2.5 - vd);
    } else if (vd < 2.25 && dist < maxDist && (lbl_803443D0->flags & 0x200)) {
        flags |= 0x200;
        dist += 2.0 * (2.5 - vd);
    } else if (vd > 2.5) {
        flags |= 0x100;
        dist -= 2.0 * (vd - 2.5);
    } else if (vd > 2.25 && (lbl_803443D0->flags & 0x100)) {
        flags |= 0x100;
        dist -= 2.0 * (vd - 2.25);
    }
    lbl_803443D0->flags = flags;
    dist = CLAMP(dist, lbl_803443D0->playerMinDist, 2.0 * maxDist);
    diff = dist - gGameCamera->dist;
    if (lbl_803447B8 != 0) {
        if (fabsf(diff) < 5.0) {
            lbl_803447B8 = 0;
        }
    }
    if (lbl_803443A8 == 0) {
        gGameCamera->attn[0] = avg[0];
        gGameCamera->attn[1] = avg[1];
        gGameCamera->attn[2] = avg[2];
        gGameCamera->ref[0] = avg[0];
        gGameCamera->ref[1] = avg[1];
        gGameCamera->ref[2] = avg[2];
        BossCamGetCurrent();
    } else {
        gGameCamera->attn[0] = avg[0];
        gGameCamera->attn[1] = avg[1];
        gGameCamera->attn[2] = avg[2];
        gGameCamera->ref[0] = avg[0];
        gGameCamera->ref[1] = avg[1];
        gGameCamera->ref[2] = avg[2];
        BossCamLimit(yaw, pitch, dist);
    }
}

#define VEC_LEN(v) sqrtf((v)[0] * (v)[0] + (v)[1] * (v)[1] + (v)[2] * (v)[2])

static inline f32 GetBossCamViewDist(GameCam* cam, f32* pos, f32 radius) {
    f32 dist;
    f32 bossDist;
    f32 d;

    dist = GetPlayerViewDist(cam);
    MulBodyVecMat4(pos, lbl_8023E8C0, cam);
    bossDist = PointViewDist(lbl_8023E8C0, radius);
    d = bossDist;
    if (d < dist) {
        dist = d;
    }
    return dist;
}

static void BossCamBossCalc(void) {
    f32 bossrad;
    f32 unusedHigh[4];
    f32 yaw;
    f32 unusedMid[2];
    f32 pitch;
    f32 bossmat[3];
    f32 npavg[3];
    f32 dvec[3];
    f32 newattn[3];
    f32 offset[3];
    f32 length;
    f32 tmax[3];
    f32 tmin[3];
    f32 tmax2[3];
    f32 tmin2[3];
    f32 maxdist;
    f32 diff;
    f32 viewdist;
    f32 dist;
    f32 dot;
    f32 dot2;
    f32 side;
    f32 side2;
    f32 weight;
    f32 range;
    f32* focus;
    f32* source;
    s32 transition;
    f32 (*bossdir)[4];
    u32 flags;
    s32 selectMode;
    s32 i;

    lbl_803447B8 = 0;
    transition = 0;
    bossdir = gBossObj->mat;
    gGameCamera->maxDist = lbl_803443D0->maxDist;
    if (lbl_80343C5C != 0) {
        gGameCamera->maxDist *= lbl_80343B84;
    }
    for (i = 0; i < 3; i++) {
        offset[i] = gGameCamera->distFrac * (lbl_803443D0->farOffset[i] - lbl_803443D0->nearOffset[i]) +
                    lbl_803443D0->nearOffset[i];
    }

    if (lbl_803443A8 != 0) {
        selectMode = 1;
        if (good_wiz_state != 0 && lbl_8023E558.node != NULL) {
            focus = lbl_8023E558.pos;
            selectMode = 2;
            bossrad = 4.0f;
            newattn[0] = focus[0] + lbl_803443D0->wizOffset[0];
            newattn[1] = focus[1] + lbl_803443D0->wizOffset[1];
            newattn[2] = focus[2] + lbl_803443D0->wizOffset[2];
        } else if (gBossKeyBlit >= 0 && Effects[gBossKeyBlit].node != NULL) {
            focus = (f32*)((u8*)Effects[gBossKeyBlit].node + 48);
            selectMode = 2;
            bossrad = 5.0f;
            newattn[0] = focus[0] + lbl_803443D0->keyOffset[0];
            newattn[1] = focus[1] + lbl_803443D0->keyOffset[1];
            newattn[2] = focus[2] + lbl_803443D0->keyOffset[2];
        } else if (good_wiz_state != 0 || gBossDying != 0) {
            focus = newattn;
            bossrad = 5.0f;
            newattn[0] = gGameCamera->attn[0];
            newattn[1] = gGameCamera->attn[1];
            newattn[2] = gGameCamera->attn[2];
        } else if (gBossObj != NULL && gBossObj->model != NULL) {
            if (lbl_803443D0->flags & 0x10) {
                weight = GetPlayerAvgPos(bossmat, tmax, tmin, 1);
                GetBossAvgPos(bossmat, weight, tmax, tmin, 1);
                source = bossmat;
            } else if (lbl_803443D0->flags & 1) {
                source = gBossObj->pos;
            } else {
                source = gBossObj->attn;
            }
            newattn[0] = source[0] + offset[0];
            newattn[1] = source[1] + offset[1];
            newattn[2] = source[2] + offset[2];
            focus = gBossObj->pos;
            bossrad = gBossObj->model->radius;
        } else {
            focus = newattn;
            bossrad = 5.0f;
            newattn[0] = gBossObj->attn[0] + offset[0];
            newattn[1] = gBossObj->attn[1] + offset[1];
            newattn[2] = gBossObj->attn[2] + offset[2];
        }
        dvec[0] = gGameCamera->attn[0] - newattn[0];
        dvec[1] = gGameCamera->attn[1] - newattn[1];
        dvec[2] = gGameCamera->attn[2] - newattn[2];
        length = VEC_LEN(dvec);
        if (gClockFrameStep > 0.0 && length > lbl_80343B98 * gClockFrameStep) {
            transition = selectMode;
        }
    } else {
        focus = newattn;
        newattn[0] = gBossObj->attn[0] + offset[0];
        newattn[1] = gBossObj->attn[1] + offset[1];
        newattn[2] = gBossObj->attn[2] + offset[2];
        bossrad = gBossObj->model->radius;
    }

    if (lbl_803443D0->flags & 0x20) {
        weight = GetPlayerAvgPos(bossmat, tmax2, tmin2, 1);
        if (lbl_803443D0->flags & 8) {
            GetBossAvgPos(bossmat, weight, tmax2, tmin2, 1);
        }
        bossmat[0] = gGameCamera->attn[0] - bossmat[0];
        bossmat[1] = gGameCamera->attn[1] - bossmat[1];
        bossmat[2] = gGameCamera->attn[2] - bossmat[2];
        if (NormalVector2D(bossmat) < 1.0) {
            weight = 0.0f;
        }
    } else {
        weight = GetActualAvgVec(bossmat, gGameCamera->attn, lbl_803443D0->flags & 8);
    }

    if (weight == 0.0) {
        yaw = gGameCamera->yaw;
    } else {
        if (lbl_803443A8 != 0) {
            dvec[0] = gGameCamera->pos[0] - gGameCamera->attn[0];
            dvec[1] = 0.0f;
            dvec[2] = gGameCamera->pos[2] - gGameCamera->attn[2];
            SlowNormalVector2D(dvec);
            if (!(lbl_803443D0->flags & 4)) {
                dot = bossmat[0] * bossdir[2][0] + bossmat[2] * bossdir[2][2];
                if (dot >= lbl_803443D0->cosYawRange) {
                    side = dvec[0] * bossmat[0] + dvec[2] * bossmat[2];
                } else {
                    side = -1.0f;
                }
            } else {
                side = dot = -1.0f;
            }
            if (!(lbl_803443D0->flags & 2)) {
                npavg[0] = -1.0 * bossmat[0];
                npavg[1] = -1.0 * bossmat[1];
                npavg[2] = -1.0 * bossmat[2];
                dot2 = npavg[0] * bossdir[2][0] + npavg[2] * bossdir[2][2];
                if (dot2 >= lbl_803443D0->cosYawRange) {
                    side2 = dvec[0] * npavg[0] + dvec[2] * npavg[2];
                } else {
                    side2 = -1.0f;
                }
                if (side2 > side) {
                    bossmat[0] = npavg[0];
                    bossmat[1] = npavg[1];
                    bossmat[2] = npavg[2];
                    dot = dot2;
                }
            }
        } else {
            dot = bossmat[0] * bossdir[2][0] + bossmat[2] * bossdir[2][2];
        }
        if (dot < lbl_803443D0->cosYawRange) {
            f32 baseYaw = VecYaw(bossdir[2][0], bossdir[2][2]);
            if (bossmat[2] * bossdir[2][0] - bossmat[0] * bossdir[2][2] >= 0.0) {
                yaw = baseYaw - lbl_803443D0->yawRange;
            } else {
                yaw = baseYaw + lbl_803443D0->yawRange;
            }
            yaw += PI;
            yaw = WRAP_ANGLE(yaw);
        } else {
            yaw = VecYaw(bossmat[0], bossmat[2]);
            yaw += PI;
            yaw = WRAP_ANGLE(yaw);
        }
    }

    if (lbl_803443A8 == 0) {
        dvec[0] = gGameCamera->attn[0] - lbl_80344EE8->camPos[0];
        dvec[1] = gGameCamera->attn[1] - lbl_80344EE8->camPos[1];
        dvec[2] = gGameCamera->attn[2] - lbl_80344EE8->camPos[2];
        bossrad = VEC_LEN(dvec);
        gGameCamera->viewDist = 0.0f;
    } else {
        flags = lbl_803443D0->flags & ~0x300;
        maxdist = lbl_803443D0->maxDist;
        gGameCamera->viewDist = GetBossCamViewDist(gGameCamera, focus, bossrad);
        if (good_wiz_state != 0) {
            maxdist *= 2.0;
        }
        viewdist = gGameCamera->viewDist;
        dist = gGameCamera->dist;
        if (viewdist < 0.0f) {
            flags |= 0x200;
            dist += 10.0;
        } else if (viewdist < 2.0 && dist < maxdist) {
            flags |= 0x200;
            dist += 2.0 * (2.5 - viewdist);
        } else if (viewdist < 2.25 && dist < maxdist && (lbl_803443D0->flags & 0x200)) {
            flags |= 0x200;
            dist += 2.0 * (2.5 - viewdist);
        } else if (viewdist > 4.0) {
            flags |= 0x100;
            dist -= viewdist - 2.5;
        } else if (viewdist > 2.5 && (lbl_803443D0->flags & 0x100)) {
            flags |= 0x100;
            dist -= viewdist - 2.5;
        }
        lbl_803443D0->flags = flags;
        bossrad = CLAMP(dist, lbl_803443D0->minDist, 2.0 * maxdist);
    }

    range = lbl_803443D0->maxDist - lbl_803443D0->minDist;
    diff = gGameCamera->dist - bossrad;
    if (range > 0.01) {
        gGameCamera->distFrac = (gGameCamera->dist - lbl_803443D0->minDist) / range;
    } else {
        gGameCamera->distFrac = 1.0f;
    }
    gGameCamera->distFrac = CLAMP(gGameCamera->distFrac, 0.0, 1.0);
    if (fabsf(diff) < 10.0) {
        pitch = gGameCamera->distFrac * (lbl_803443D0->maxPitch - lbl_803443D0->minPitch) + lbl_803443D0->minPitch;
        pitch = -pitch;
    } else {
        pitch = gGameCamera->pitch;
    }

    if (lbl_803443A8 == 0) {
        gGameCamera->attn[0] = newattn[0];
        gGameCamera->attn[1] = newattn[1];
        gGameCamera->attn[2] = newattn[2];
        gGameCamera->ref[0] = newattn[0];
        gGameCamera->ref[1] = newattn[1];
        gGameCamera->ref[2] = newattn[2];
        BossCamGetCurrent();
    } else if (transition != 0) {
        BossCamLimitAttn(newattn);
        dvec[0] = gGameCamera->attn[0] - gGameCamera->pos[0];
        dvec[1] = gGameCamera->attn[1] - gGameCamera->pos[1];
        dvec[2] = gGameCamera->attn[2] - gGameCamera->pos[2];
        bossrad = VEC_LEN(dvec);
        GetYawPitch(dvec, &yaw, &pitch);
        gGameCamera->yaw = yaw;
        gGameCamera->pitch = pitch;
        if (bossrad > gGameCamera->dist || transition >= 2) {
            gGameCamera->dist = bossrad;
        }
        if ((gControllerButtons & 1) && (gControllerButtons & 16)) {
            dbgTextPrintfCell(0xFFFF00, 1, 33, "BCAM DY:%.2f DD:%.2f DP:%.2f", RAD2DEG(yaw), bossrad, RAD2DEG(pitch));
        }
    } else {
        BossCamLimitAttn(newattn);
        BossCamLimit(yaw, pitch, bossrad);
    }
}

static inline void BossCamStartCalc(void) {
    f32 avg[3];
    f32 dir[3];
    f32 d2;
    f32 dist;
    f32 yaw;
    f32 pitch;
    Transmitter* tr;

    if (gBossObj == NULL) {
        FatalError("BossCamStartCalc called with no boss", 0x800000);
    }
    tr = CurTransmitter;
    lbl_803447B8 = 1;
    GetPlayerAvgPos(avg, NULL, NULL, 1);
    dir[0] = avg[0] - tr->pos[0];
    dir[1] = avg[1] - tr->pos[1];
    dir[2] = avg[2] - tr->pos[2];
    d2 = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2];
    dist = sqrtf(d2);
    GetYawPitch(dir, &yaw, &pitch);
    gGameCamera->attn[0] = avg[0];
    gGameCamera->attn[1] = avg[1];
    gGameCamera->attn[2] = avg[2];
    gGameCamera->ref[0] = avg[0];
    gGameCamera->ref[1] = avg[1];
    gGameCamera->ref[2] = avg[2];
    gGameCamera->yaw = yaw;
    gGameCamera->pitch = pitch;
    gGameCamera->dist = dist;
}

static inline void BossCamSelectCalc(void) {
    if (gBossActive == 0) {
        BossCamPlayerCalc();
    } else {
        BossCamBossCalc();
    }
}

s32 BossCameraUpdate(void) {
    if (lbl_803447B8 == 0) {
        gScriptedCameraState = 0;
    }
    gCameraWindowScaleY = 0.0f;
    if (lbl_803443A8 == 0) {
        BossCameraStart();
    }
    if (gGameMode == MG_LEVEL_ADVANCE || gGameMode == MG_WORLD_SELECT || gGameMode == MG_GWIZ_SPEECH) {
        if (lbl_803443A8 == 0) {
            lbl_803443A8 = 1;
        }
    } else {
        if (lbl_803443D0 == NULL) {
            return 0;
        }
        if (lbl_803443A8 == 0) {
            BossCamStartCalc();
        } else if (gCurLevel->bosscam != NULL) {
            BossCamSelectCalc();
        }
    }
    gGameCamera->yaw = WRAP_ANGLE(gGameCamera->yaw);
    gGameCamera->pitch = WRAP_ANGLE(gGameCamera->pitch);
    YawVec3(lbl_80127D40, gGameCamera->dir, -gGameCamera->yaw);
    PitchVec3(gGameCamera->dir, gGameCamera->dir, -gGameCamera->pitch);
    DoShake(gGameCamera->pos, gGameCamera->attn);
    gGameCamera->pos[0] = gGameCamera->dir[0] * -gGameCamera->dist + gGameCamera->attn[0];
    gGameCamera->pos[1] = gGameCamera->dir[1] * -gGameCamera->dist + gGameCamera->attn[1];
    gGameCamera->pos[2] = gGameCamera->dir[2] * -gGameCamera->dist + gGameCamera->attn[2];
    LookInDirection(gGameCamera->dir, gGameCamera);
    lbl_8034453C = 0;
    gCameras[0].attn[0] = gGameCamera->attn[0];
    gCameras[0].attn[1] = gGameCamera->attn[1];
    gCameras[0].attn[2] = gGameCamera->attn[2];
    gCameras[0].wpos[0] = gGameCamera->pos[0];
    gCameras[0].wpos[1] = gGameCamera->pos[1];
    gCameras[0].wpos[2] = gGameCamera->pos[2];
    ExtractYPR(gGameCamera, gCameras[0].pyr);
    gCameras[0].pyr[1] += PI;
    gCameras[0].pyr[1] = WRAP_ANGLE(gCameras[0].pyr[1]);
    MBCameraUpdate(gGameCamera->pos, gGameCamera);
    lbl_803443A8 = 1;
    if ((gControllerButtons & 1) && (gControllerButtons & 16)) {
        dbgTextPrintfCell(0xFFFF00, 1, 32, "BCAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
                          RAD2DEG(gGameCamera->yaw), RAD2DEG(gGameCamera->pitch), gGameCamera->dist, gGameCamera->viewDist,
                          gGameCamera->attn[0], gGameCamera->attn[1], gGameCamera->attn[2]);
    }
    return 1;
}

void BossCameraInit(void) {
    lbl_803443AC = 0;
    memset(gBossCamData, 0, sizeof(gBossCamData));
}

/* Distance of a camera-space point to the nearest side of the view.  The side
 * and the sides it lies behind are kept in the two gPointView variables. */
f32 PointViewDist(f32* point, f32 dist) {
    ViewWindow* view = lbl_80344EE8;
    s32 flags = 0;
    s32 worst = 0;
    f32 best = 1.0e20f;
    f32 zx, zy;
    f32 d;

    d = point[2] - view->nearZ - dist;
    if (d < best) {
        best = d;
        worst = 1;
        if (d < 0.0) flags |= 1;
    }
    zx = point[2] * view->tanAng;
    zy = point[2] * view->tanHang;
    d = view->cosAng * (point[0] + zx) - dist;
    if (d < best) {
        best = d;
        worst = 0x10;
        if (d < 0.0) flags |= 0x10;
    }
    d = view->cosAng * (zx - point[0]) - dist;
    if (d < best) {
        best = d;
        worst = 0x20;
        if (d < 0.0) flags |= 0x20;
    }
    d = view->cosHang * (point[1] + zy) - dist;
    if (d < best) {
        best = d;
        worst = 0x200;
        if (d < 0.0) flags |= 0x200;
    }
    d = view->cosHang * (zy - point[1]) - dist;
    if (d < best) {
        best = d;
        worst = 0x100;
        if (d < 0.0) flags |= 0x100;
    }
    gPointViewNearPlane = worst;
    gPointViewClipFlags = flags;
    return best;
}

/* Keep a player inside the view: cut the part of his step that leads out. */
void CamLimitPlayerDpos(GameCam* cam, Player* ps, f32* dpos, s32 arg) {
    f32 unusedHigh[3];
    f32 pos[3];
    f32 d[3];
    f32 cur[3];
    f32 unusedLow[4];
    f32 dist0;
    f32 dist;
    s32 flags;

    if (lbl_80343C5C != 0) {
        CalcFrustrumNormals(cam->dir, cam->attn, cam->planes[0], cam->yaw);
        fn_8006DC64(cam, ps, dpos, arg);
        return;
    }
    if (cam->dist > cam->maxDist) {
        arg = 0;
    }
    dist0 = 1.5 * ps->col_height;
    MulBodyVecMat4(ps->col_pos, lbl_8023E8C0, cam);
    dist0 = PointViewDist(lbl_8023E8C0, dist0);
    pos[0] = ps->col_pos[0] + dpos[0];
    pos[1] = ps->col_pos[1] + dpos[1];
    pos[2] = ps->col_pos[2] + dpos[2];
    dist = 1.5 * ps->col_height;
    MulBodyVecMat4(pos, lbl_8023E8C0, cam);
    dist = PointViewDist(lbl_8023E8C0, dist);
    if (dist < 0.0 && dist < dist0) {
        flags = gPointViewClipFlags;
        if (arg == 0 || ((flags & 0x30) && (flags & 0x300)) || (flags & 1)) {
            dpos[0] = 0.0f;
            dpos[1] = 0.0f;
            dpos[2] = 0.0f;
        } else if (flags != 0) {
            MulBodyVecMat4(ps->col_pos, cur, cam);
            d[0] = lbl_8023E8C0[0] - cur[0];
            d[1] = lbl_8023E8C0[1] - cur[1];
            d[2] = lbl_8023E8C0[2] - cur[2];
            if (flags & 0x30) {
                d[0] = 0.0f;
            } else if (flags & 0x300) {
                d[1] = 0.0f;
            }
            if (d[2] < 0.0f && (flags & 0x230)) {
                d[2] = 0.0f;
            } else if (d[2] > 0.0f && (flags & 0x130)) {
                d[2] = 0.0f;
            }
            lbl_8023E8C0[0] = cur[0] + d[0];
            lbl_8023E8C0[1] = cur[1] + d[1];
            lbl_8023E8C0[2] = cur[2] + d[2];
            MulVecMat4(lbl_8023E8C0, pos, cam);
            dpos[0] = pos[0] - ps->col_pos[0];
            dpos[1] = pos[1] - ps->col_pos[1];
            dpos[2] = pos[2] - ps->col_pos[2];
        }
    }
}

s32 CameraLimitPlayerDpos(s32 player, f32* dpos, s32 arg) {
    s32 ret = 1;
    Player* ps = &gPlayers[player];
    f32 y = dpos[1];

    if (lbl_803443A8 != 0) {
        if (!(gBossDead || gBossDying) || (gBossType != 41 && gBossType != 37 && gBossType != 36) ||
            !fn_800629B0() || lbl_803443B0 != 0) {
            CamLimitPlayerDpos(gGameCamera, ps, dpos, arg);
            dpos[1] = y;
        }
    } else if (lbl_80344A80 == 2) {
        ret = fn_8006DC2C(ps, dpos, arg);
    } else {
        ret = camera_debug_supervisor(ps->index, dpos);
        dpos[1] = y;
    }
    return ret;
}

void TriggerCameraActivate(TriggerNode* node, f32* pos, f32* pyr, s32 duration, s32 delay, s32 hold) {
    f32 dir[3];

    if (duration >= 0) {
        lbl_803443BC = duration != 0 ? duration * 6 : 40;
        gTriggerCameraState = 2;
    } else {
        lbl_803443BC = 1000000;
        gTriggerCameraState = 2;
    }
    if (gTriggerCameraState == 2) {
        DisablePlayerControls();
    }
    lbl_803443B8 = delay;
    lbl_803443C0 = hold;
    lbl_803443C4 = node;
    YawVec3(lbl_80127D40, dir, PI - pyr[1]);
    PitchVec3(dir, dir, pyr[0]);
    lbl_8023E880[3][0] = pos[0];
    lbl_8023E880[3][1] = pos[1];
    lbl_8023E880[3][2] = pos[2];
    LookInDirection(dir, lbl_8023E880);
    vibrators_off();
}

void TriggerCameraEnd(void) {
    lbl_803443B8 = 0;
    lbl_803443BC = 0;
    lbl_803443C0 = 0;
    lbl_803443C4 = NULL;
}

s32 TriggerCamUpdate(void) {
    void* blit;
    s32 i;

    if (gTriggerCameraState == 0) {
        return 0;
    }
    if (lbl_803443B8 > 0) {
        lbl_803443B8 -= gFrameTicks;
        return 0;
    }
    StdCamFreeze();
    MBCameraUpdate(lbl_8023E880[3], lbl_8023E880);
    gCameras[0].attn[0] = lbl_8023E880[3][0];
    gCameras[0].attn[1] = lbl_8023E880[3][1];
    gCameras[0].attn[2] = lbl_8023E880[3][2];
    gCameras[0].mat[3][0] = lbl_8023E880[3][0];
    gCameras[0].mat[3][1] = lbl_8023E880[3][1];
    gCameras[0].mat[3][2] = lbl_8023E880[3][2];

    blit = MBNewTempBlit(lbl_80344BF8, 0, 0, 512, lbl_80343BA8);
    MBBlitSetColor(blit, 0);
    mbBlitCvtCoord(blit, 0.5f);
    blit = MBNewTempBlit(lbl_80344BF8, 0, 304, 512, 80);
    MBBlitSetColor(blit, 0);
    mbBlitCvtCoord(blit, 0.5f);
    if (lbl_803447DC != 0) {
        for (i = 0; i < 4; i++) {
            mbBlitInit3414(lbl_80257630[i], 1);
        }
    }

    lbl_803443BC -= gFrameTicks;
    if (lbl_803443BC <= 0) {
        if (lbl_803443C0 > 0) {
            lbl_803443C0 -= gFrameTicks;
        } else if (lbl_803443C4 == NULL || (lbl_803443C4->flags & 0x08000000) == 0) {
            if (gTriggerCameraState == 2) {
                EnablePlayerControls();
            }
            gTriggerCameraState = 0;
            if (lbl_803447DC != 0) {
                for (i = 0; i < 4; i++) {
                    mbBlitInit3414(lbl_80257630[i], 0);
                }
            }
            if (gControllerButtons & 2) {
                StdCamReturn();
            } else {
                do_camera();
            }
            gCameras[0].attn[0] = gCameras[0].attn_dest[0];
            gCameras[0].attn[1] = gCameras[0].attn_dest[1];
            gCameras[0].attn[2] = gCameras[0].attn_dest[2];
            chg_target_state(10);
        }
    }
    return gTriggerCameraState;
}
