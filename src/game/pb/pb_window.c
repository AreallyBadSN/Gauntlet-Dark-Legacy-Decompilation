/* pb_window.c: window, camera and projection of the renderer (Xbox: PB_WINDOW.OBJ).
 *
 * Built with -inline auto,deferred: the compiler writes the functions out in
 * reverse, so they stand here from the last address to the first. Names come from
 * the Xbox symbol list. Made up, because the list has no name for them: initCamera,
 * getPitch, getYaw, initMtxPacket, shrinkWindow, shrinkClip, updateMatrices,
 * win_pkt, default_dir_light and the two *_mtx_ref arrays. By its place in the list
 * pbCameraUpdate could be pbWinSetupPosLights, that is not proven.
 */

#include "types.h"
#include "game/pbwindow.h"

#define PI 3.141592654

void sceSamp0Normalize(f32* v0, f32* v1);
void sceSamp0RotCameraMatrix(f32* m, f32* p, f32* zd, f32* yd);
void sceSamp0CopyMatrix34(f32* m0, f32* m1);
void mat44LookAt__FR5mat44R4vec4R4vec4R4vec4(void* m, void* p, void* zd, void* yd);
void mat44InvRigid__FR5mat44R5mat44(void* d, void* s);
void mat44Mult__FR5mat44R5mat44R5mat44(void* d, void* a, void* b);
#define mat44LookAt mat44LookAt__FR5mat44R4vec4R4vec4R4vec4
#define mat44InvRigid mat44InvRigid__FR5mat44R5mat44
#define mat44Mult mat44Mult__FR5mat44R5mat44R5mat44
float atan(float x);
float atan2(float y, float x);
float sin(float x);
float cos(float x);
void ErrorPrintf(const char* fmt, ...);
void __as__4vec4FRC4vec4(void* d, const void* s);   /* vec4::operator= */
void __as__4vec3FRC4vec3(void* d, const void* s);   /* vec3::operator= */
void __as__5mat44FRC5mat44(void* d, const void* s); /* mat44::operator= */
void vec3Scale__FR4vec3R4vec3f(void* d, void* v, f32 s);
void identity__5mat44Fv(void* m); /* mat44::identity */
void bulletproof_printf(const char* fmt, ...);

/* VU1NEWMTXPACKET heritage: matrix packet as consumed by the renderer */
typedef struct MTXPACKET {
    u32 hdr[4];            /* 0x00 */
    f32 mtx[4][4];         /* 0x10 */
    f32 clip2npc[4];       /* 0x50 */
    f32 npc2screen[2][4];  /* 0x60 */
    f32 clip2screen[2][4]; /* 0x80 */
} MTXPACKET;

/* main window packet variant with a larger header */
typedef struct MTXPACKET2 {
    u32 hdr[8];            /* 0x00 */
    f32 mtx[4][4];         /* 0x20 */
    f32 clip2npc[4];       /* 0x60 */
    f32 npc2screen[2][4];  /* 0x70 */
    f32 clip2screen[2][4]; /* 0x90 */
} MTXPACKET2;

/* positional light node */
typedef struct PBLIGHT {
    f32 color[4];          /* 0x00 (scaled by 128 into the packet) */
    f32 pos[4];            /* 0x10 */
    f32 radius;            /* 0x20 */
    f32 intensity;         /* 0x24 */
    struct PBLIGHT* next;  /* 0x28 */
} PBLIGHT;

typedef struct PBLIGHTPKT {
    f32 pos[3];    /* 0x00 */
    f32 invR2;     /* 0x0C */
    f32 color[3];  /* 0x10 */
    f32 intensity; /* 0x1C */
} PBLIGHTPKT; /* 0x20 */

typedef struct PBLIGHTBLOCK {
    u8 unk0[0x98];
    f32 ambient;        /* 0x98 */
    s32 dirCount;       /* 0x9C */
    s32 posCount;       /* 0xA0 */
    f32 ambientRow[4];  /* 0xA4 */
    PBLIGHT* posHead;   /* 0xB4 */
    u8 unkB8[4];        /* 0xB8 */
    f32 dirBase[1][8];  /* 0xBC (color, direction) */
    PBLIGHTPKT pkt[12]; /* 0xDC */
    f32 radius[12];     /* 0x25C */
} PBLIGHTBLOCK;

/* Xbox PDB struct PBWINDEBUG (0x30), same names and offsets */
typedef enum PBWINDBMODE {
    PBWDB_OFF,
    PBWDB_CLIP_DEBUG,
    PBWDB_ZOOM
} PBWINDBMODE;

typedef struct PBWINDEBUG {
    PBWINDBMODE enable;      /* 0x00 */
    int no_view_cull;        /* 0x04 */
    int scissor_fullscreen;  /* 0x08 */
    f32 win_scrn_scale;      /* 0x0C */
    f32 clip_scrn_scale;     /* 0x10 */
    u32 win_box_color;       /* 0x14 */
    u32 clip_box_color;      /* 0x18 */
    int enable_clip_box;     /* 0x1C */
    f32 x_scale;             /* 0x20 */
    f32 y_scale;             /* 0x24 */
    f32 x_offset;            /* 0x28 */
    f32 y_offset;            /* 0x2C */
} PBWINDEBUG;

extern f32 gScreenData[];     /* [3] = height */

typedef struct PBSCREEN {
    u32 flags;   /* 0x00 */
    u8 pad[0x1C];
    s32 w;       /* 0x20 */
    s32 h;       /* 0x24 */
    u8 pad2[8];
    s32 w2;      /* 0x30 */
    s32 h2;      /* 0x34 */
    f32 xoff;    /* 0x38 */
    f32 yoff;    /* 0x3C */
    s32 dirty;   /* 0x40 */
} PBSCREEN;

void pbUpdateMatricies(void);
static void debugScissor(u32* p);
void pbProjCalc(void);
void pbWinSetup(void);
void pbCameraUpdate();
static void setupMatrices(MTXPACKET2* p0, MTXPACKET* p1, MTXPACKET* p2);
void pbResetDORegs(void);
u32* fn_800C3680(void);
extern int lbl_80345028;     /* use-allocated-packet flag */
extern int lbl_80343F38;     /* cleared at end of pbWinSetup */
extern int lbl_80344DAC;     /* packet buffer end (sbss) */
extern int lbl_80344DB0;     /* packet buffer base (sbss) */
void mat44InvBasis__FR5mat44R4vec4R4vec4R4vec4(void* m, void* a, void* b, void* c);
void mat44SetRows__FR5mat44R4vec4R4vec4R4vec4R4vec4(void* m, void* a, void* b, void* c, void* d);
void pbCameraCalc(void);
static void calcMatrices(void);
static void setupClipMtxPkt(u32* p);
static void pbWinSetupDirLights(u32* p);
static void updateMatrices(void);
void MBSetCurrentWindow(int id);
static inline void initCamera(void);
void pbInitProjection(void);
static inline void shrinkClip(f32* w, f32* h, f32* s);
static inline void shrinkWindow(f32* l, f32* r, f32* t, f32* b);
static void calcZoom(void* pv);
static void initMtxPacket(u32* ref, MTXPACKET* pkt);
static void debugShrink(f32* l, f32* r, f32* t, f32* b, f32* w, f32* h);

void pbInitCamera(f32* pos, f32* look);
void MBWindowClip(f32 w, f32 h, f32 nearz, f32 farz);
void MBWindowProjection(f32 angle, f32 aspect);
void MBWindowViewport(f32 l, f32 r, f32 t, f32 b);
void pbResetWindow(void);
void pbInitWindow(void);

/* Xbox PDB type 0x37F3: 50 floats, 200 bytes. */
typedef struct PROJCALCINFO {
    f32 view_angle_horiz;
    f32 hva_ang_x;
    f32 hva_sin_x;
    f32 hva_cos_x;
    f32 hva_tan_x;
    f32 hva_cot_x;
    f32 hva_ang_y;
    f32 hva_sin_y;
    f32 hva_cos_y;
    f32 hva_tan_y;
    f32 hva_cot_y;
    f32 pr_sx;
    f32 pr_sy;
    f32 pr_a;
    f32 pr_b;
    f32 vp_sx;
    f32 vp_sy;
    f32 vp_sz;
    f32 vp_tx;
    f32 vp_ty;
    f32 vp_tz;
    f32 cs_sx;
    f32 cs_sy;
    f32 cs_sz;
    f32 cs_tx;
    f32 cs_ty;
    f32 cs_tz;
    f32 cp_sx;
    f32 cp_sy;
    f32 cp_sz;
    f32 cp_tx;
    f32 cp_ty;
    f32 cp_tz;
    f32 frm_width;
    f32 frm_height;
    f32 left_x;
    f32 right_x;
    f32 top_y;
    f32 bottom_y;
    f32 win_width;
    f32 win_height;
    f32 clip_width;
    f32 clip_height;
    f32 center_x;
    f32 center_y;
    f32 aspect;
    f32 zmin;
    f32 zmax;
    f32 FarPlane;
    f32 NearPlane;
} PROJCALCINFO;

/* ---- data of this file ---- */

static PBWINDEBUG wdb = {
    PBWDB_OFF, 1, 1, 0.5f, 0.8f, 0x00FFFFFF, 0x00FF0000, 1, 1.0f, 1.0f, 0.0f, 0.0f
};
PBWINDEBUG* gWinDebug = &wdb;

/* used for the directional lights that a level does not set: color, direction */
static f32 default_dir_light[2][4] = { { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } };
static f32 unit_vec4[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

f32 gPerspProjMtx[4][4];
f32 gCameraMtx[4][4];
PBWINLIST gDefaultWinList;
f32 lbl_802C9B38[4][4]; /* directional light rotation */
f32 lbl_802C9AF8[4][4]; /* directional light colors, ambient in the last row */
u32 win_pkt[0x78];
MTXPACKET pb_scrn_clip_mtx_pkt;
MTXPACKET pb_gard_clip_mtx_pkt;
u32 scrn_clip_mtx_ref[4];
u32 gard_clip_mtx_ref[4];
PBWINDOW gWindows[1];

f32 gVpScaleY;
int lbl_8034515C; /* frames since the last print */
int lbl_80345158; /* 1: print pitch and yaw */

/* 0x800C9978 */
void pbInitWindow(void)
{
    PBWINGLOBALS* g = gWinGlobals;

    g->list = &gDefaultWinList;
    g->list->windows = gWindows;
    g->list->count = 1;
    g->list->unk8 = 0;
    g->list->unkC = 0;
    MBSetCurrentWindow(0);
    g = gWinGlobals;
    if (g->current == 0) {
        g->current = g->list->windows;
    }
    pbInitProjection();
    initCamera();
}

/* 0x800C97DC */
void pbResetWindow(void)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (g->list == 0) {
        g->list = &gDefaultWinList;
    }
    g->list->windows = gWindows;
    g->list->count = 1;
    g->list->unk8 = 0;
    g->list->unkC = 0;
    MBSetCurrentWindow(0);
    g = gWinGlobals;
    if (g->current == 0) {
        g->current = g->list->windows;
    }
    pbInitProjection();
    initCamera();
}

/* always expanded, the linker drops this copy */
void MBSetCurrentWindow(int id)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (id >= g->list->count) {
        ErrorPrintf("MBSetCurrentWindow: Bad window id.\n");
    } else {
        g->current = &g->list->windows[id];
        *gCurWindowMirror = &g->list->windows[id];
    }
}

static inline void initCamera(void)
{
    PBWINGLOBALS* g = gWinGlobals;

    g->current->cam_pos[0] = 0.0f;
    g->current->cam_pos[1] = 0.0f;
    g->current->cam_pos[2] = 0.0f;
    g->current->cam_pos[3] = 0.0f;
    g->current->cam_look[0] = 0.0f;
    g->current->cam_look[1] = 0.0f;
    g->current->cam_look[2] = -1.0f;
    g->current->cam_look[3] = 0.0f;
    g->current->cam_up[0] = 0.0f;
    g->current->cam_up[1] = 1.0f;
    g->current->cam_up[2] = 0.0f;
    g->current->cam_up[3] = 1.0f;
}

/* 0x800C97A8 */
void MBWindowViewport(f32 l, f32 r, f32 t, f32 b)
{
    PBWINGLOBALS* g = gWinGlobals;

    g->current->left = l;
    g->current->right = r;
    g->current->top = t;
    g->current->bottom = b;
    g->current->proj_dirty = 1;
}

/* 0x800C9770 */
void MBWindowProjection(f32 angle, f32 aspect)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (aspect <= 0.0f) {
        aspect = 1.0f;
    }
    g->current->aspect = aspect;
    g->current->view_angle_horiz = angle;
    g->current->proj_dirty = 1;
}

/* 0x800C971C */
void MBWindowClip(f32 w, f32 h, f32 nearz, f32 farz)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (w == 0.0) {
        w = 4095.0f;
    }
    if (h == 0.0) {
        h = 4095.0f;
    }
    g->current->near_z = nearz;
    g->current->far_z = farz;
    g->current->clip_width = w;
    g->current->clip_height = h;
    g->current->proj_dirty = 1;
}

/* 0x800C96C0 */
void pbInitCamera(f32* pos, f32* look)
{
    PBWINGLOBALS* g = gWinGlobals;

    g->current->cam_pos[0] = pos[0];
    g->current->cam_pos[1] = pos[1];
    g->current->cam_pos[2] = pos[2];
    g->current->cam_look[0] = look[0];
    g->current->cam_look[1] = look[1];
    g->current->cam_look[2] = look[2];
    g->current->cam_dirty = 1;
}

/* 0x800C9638 */
void pbCameraCalc(void)
{
    PBWINGLOBALS* g = gWinGlobals;
    PBWINDOW* w;

    sceSamp0Normalize(g->current->cam_look, g->current->cam_look);
    w = g->current;
    mat44LookAt(w->camera, w->cam_pos, w->cam_look, w->cam_up);
    w = g->current;
    sceSamp0RotCameraMatrix((f32*) gCameraMtx, w->cam_pos, w->cam_look, w->cam_up);
    mat44InvRigid(g->current->icamera, g->current->camera);
    g->current->cam_dirty = 0;
}

static inline f32 sqrtf(f32 x)
{
    volatile f32 y;

    if (x > 0.0f) {
        f64 guess = __frsqrte(x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32) (x * guess);
        return y;
    }
    return x;
}

static inline f32 getPitch(f32 slope)
{
    f32 angle = atan(slope);

    return angle;
}

static inline f32 getYaw(f32 x, f32 z)
{
    return atan2(x, z);
}

/* 0x800C9448: positional lights, then pitch and yaw of the camera */
void pbCameraUpdate()
{
    PBWINGLOBALS* g = gWinGlobals;
    PBLIGHT* l;
    PBLIGHTPKT* pk;
    int count;
    f32 dist;

    count = 0;
    for (l = g->lights->posHead; l != 0; l = l->next) {
        pk = &g->lights->pkt[count];
        __as__4vec3FRC4vec3(pk->pos, l->pos);
        vec3Scale__FR4vec3R4vec3f(pk->color, l->color, 128.0f);
        pk->invR2 = 1.0f / (l->radius * l->radius);
        pk->intensity = l->intensity * g->lights->ambient;
        g->lights->radius[count] = l->radius;
        count++;
    }
    g->lights->posCount = count;

    dist = sqrtf(g->current->cam_look[0] * g->current->cam_look[0] + g->current->cam_look[2] * g->current->cam_look[2]);
    g->current->cam_pitch = getPitch(g->current->cam_look[1] / dist);
    g->current->cam_yaw = getYaw(g->current->cam_look[0], g->current->cam_look[2]);
    g->current->cam_pitch *= 1.0 / PI;
    g->current->cam_yaw *= 1.0 / (2.0 * PI);
    if (lbl_80345158 != 0) {
        lbl_8034515C++;
        if (lbl_8034515C > 20) {
            lbl_8034515C = 0;
            bulletproof_printf("=== cam_pitch/yaw = %4.2Lf  %4.2Lf\n", g->current->cam_pitch, g->current->cam_yaw);
        }
    }
}

/* 0x800C92B8 */
static void setupMatrices(MTXPACKET2* p0, MTXPACKET* p1, MTXPACKET* p2)
{
    PBWINGLOBALS* g = gWinGlobals;
    PBWINDOW* w;

    w = g->current;
    mat44Mult(w->world_npc, w->projection, w->camera);
    w = g->current;
    mat44Mult(w->world_screen, w->viewport, w->world_npc);
    w = g->current;
    mat44Mult(w->world_clip, w->clipport, w->world_npc);
    __as__4vec4FRC4vec4(p0->clip2npc, g->current->clip2npc);
    __as__4vec4FRC4vec4(p1->clip2npc, g->current->clip2npc);
    __as__4vec4FRC4vec4(p2->clip2npc, unit_vec4);
    __as__4vec4FRC4vec4(p0->npc2screen[0], g->current->npc2screen[0]);
    __as__4vec4FRC4vec4(p1->npc2screen[0], g->current->npc2screen[0]);
    __as__4vec4FRC4vec4(p2->npc2screen[0], g->current->npc2screen[0]);
    __as__4vec4FRC4vec4(p0->npc2screen[1], g->current->npc2screen[1]);
    __as__4vec4FRC4vec4(p1->npc2screen[1], g->current->npc2screen[1]);
    __as__4vec4FRC4vec4(p2->npc2screen[1], g->current->npc2screen[1]);
    __as__4vec4FRC4vec4(p0->clip2screen[0], g->current->clip2screen[0]);
    __as__4vec4FRC4vec4(p1->clip2screen[0], g->current->clip2screen[0]);
    __as__4vec4FRC4vec4(p2->clip2screen[0], g->current->npc2screen[0]);
    __as__4vec4FRC4vec4(p0->clip2screen[1], g->current->clip2screen[1]);
    __as__4vec4FRC4vec4(p1->clip2screen[1], g->current->clip2screen[1]);
    __as__4vec4FRC4vec4(p2->clip2screen[1], g->current->npc2screen[1]);
    __as__5mat44FRC5mat44(p0->mtx, g->current->world_clip);
    __as__5mat44FRC5mat44(p1->mtx, g->current->world_clip);
    __as__5mat44FRC5mat44(p2->mtx, g->current->world_npc);
}

static void pbWinSetupDirLights(u32* p)
{
    PBWINGLOBALS* g = gWinGlobals;
    f32* dirs[3];
    int i;

    for (i = 0; i < g->lights->dirCount; i++) {
        dirs[i] = (f32*) g->lights->dirBase[i];
    }
    for (; i < 3; i++) {
        dirs[i] = default_dir_light[0];
    }
    mat44InvBasis__FR5mat44R4vec4R4vec4R4vec4(p + 0x2C, dirs[0] + 4, dirs[1] + 4, dirs[2] + 4);
    mat44SetRows__FR5mat44R4vec4R4vec4R4vec4R4vec4(p + 0x3C, dirs[0], dirs[1], dirs[2],
                                                   g->lights->ambientRow);
    sceSamp0CopyMatrix34((f32*) lbl_802C9B38, (f32*) (p + 0x2C));
    __as__5mat44FRC5mat44(lbl_802C9AF8, p + 0x3C);
}

static void calcMatrices(void)
{
    PBWINGLOBALS* g = gWinGlobals;

    sceSamp0Normalize(g->current->cam_look, g->current->cam_look);
    mat44LookAt(g->current->camera, g->current->cam_pos, g->current->cam_look, g->current->cam_up);
    sceSamp0RotCameraMatrix((f32*) gCameraMtx, g->current->cam_pos, g->current->cam_look, g->current->cam_up);
    mat44InvRigid(g->current->icamera, g->current->camera);
    g->current->cam_dirty = 0;
}

static void initMtxPacket(u32* ref, MTXPACKET* pkt)
{
    ref[0] = 0x3000000A;
    ref[1] = (u32) pkt;
    ref[2] = 0x01000404;
    ref[3] = 0x10000000;
    pkt->hdr[0] = 0;
    pkt->hdr[1] = 0;
    pkt->hdr[2] = 0;
    pkt->hdr[3] = 0x6C090000;
}

static void setupClipMtxPkt(u32* p)
{
    initMtxPacket(gard_clip_mtx_ref, &pb_gard_clip_mtx_pkt);
    initMtxPacket(scrn_clip_mtx_ref, &pb_scrn_clip_mtx_pkt);
    setupMatrices((MTXPACKET2*) p, &pb_gard_clip_mtx_pkt, &pb_scrn_clip_mtx_pkt);
}

/* 0x800C8E4C: the matrix packet of the frame (the PlayStation 2 registers are still in it) */
void pbWinSetup(void)
{
    PBWINGLOBALS* g = gWinGlobals;
    u32* p;
    void* fb = g->framebuf;
    int x0, x1, y0, y1;

    pbResetDORegs();
    if (lbl_80345028 != 0) {
        p = fn_800C3680();
    } else {
        p = win_pkt;
    }

    p[0] = 0x7000001D;
    p[1] = 0;
    p[2] = 0x11000000;
    p[3] = 0x03000000;
    p[4] = 0x02000000;
    p[5] = 0x01000404;
    p[6] = 0;
    p[7] = 0x6C110000;

    p[0x4C] = 0x64010000;
    p[0x4D] = ((u32*) fb)[8];
    p[0x4E] = (&lbl_80344DAC - &lbl_80344DB0) >> 3;
    p[0x4F] = 0x17000000;
    p[0x50] = 0;
    p[0x51] = 0;
    p[0x52] = 0;
    p[0x53] = 0x50000009;
    p[0x54] = 0x8008;
    p[0x55] = 0x10000000;
    *(u64*) &p[0x56] = 0xE;
    *(u64*) &p[0x58] = 0;
    *(u64*) &p[0x5C] = 0xFFFFFF;
    p[0x60] = 0x71603524;
    p[0x61] = 0x60712435;
    *(u64*) &p[0x64] = 0;
    *(u64*) &p[0x68] = 0;
    *(u64*) &p[0x6C] = 0;
    *(u64*) &p[0x5A] = 0x22;
    *(u64*) &p[0x5E] = 0x3D;
    *(u64*) &p[0x62] = 0x44;
    *(u64*) &p[0x66] = 0x49;
    *(u64*) &p[0x6A] = 0x4A;
    *(u64*) &p[0x6E] = 0x4B;
    *(u64*) &p[0x72] = 0x40;
    *(u64*) &p[0x76] = 0x41;

    x0 = g->current->left;
    x1 = g->screen->w - g->current->right;
    y0 = g->current->top;
    y1 = g->screen->h - g->current->bottom;
    if (x0 < 0) {
        x0 = 0;
    }
    if (x0 > g->screen->w) {
        x0 = g->screen->w;
    }
    if (x1 < x0) {
        x1 = x0;
    }
    if (x1 > g->screen->w) {
        x1 = g->screen->w;
    }
    if (y0 < 0) {
        y0 = 0;
    }
    if (y0 > g->screen->h) {
        y0 = g->screen->h;
    }
    if (y1 < y0) {
        y1 = y0;
    }
    if (y1 > g->screen->h) {
        y1 = g->screen->h;
    }
    p[0x70] = x0 | (x1 << 16);
    p[0x71] = y0 | (y1 << 16);
    p[0x74] = x0 | (x1 << 16);
    p[0x75] = y0 | (y1 << 16);

    if (gWinDebug->enable != PBWDB_OFF) {
        debugScissor(p);
    }

    pbProjCalc();

    pbWinSetupDirLights(p);
    pbCameraUpdate(p);
    calcMatrices();
    setupClipMtxPkt(p);
    lbl_80343F38 = 0;
}

/* 0x800C84CC: scissor, projection, viewport and clip matrices from the window settings */
void pbProjCalc(void)
{
    PBWINGLOBALS* g = gWinGlobals;
    PROJCALCINFO p;
    u8 unused[16]; /* only fills the stack frame, the original locals are not known */

    p.frm_width = (f32) g->screen->w;
    p.frm_height = (f32) g->screen->h;

    p.left_x = g->current->left + (g->current->left < 0.0f ? p.frm_width : 0.0f);
    p.right_x = (g->current->right < 0.0f ? 0.0f : p.frm_width) - g->current->right;
    p.top_y = g->current->top + (g->current->top < 0.0f ? p.frm_height : 0.0f);
    p.bottom_y = (g->current->bottom < 0.0f ? 0.0f : p.frm_height) - g->current->bottom;

    p.view_angle_horiz = g->current->view_angle_horiz;
    p.clip_width = g->current->clip_width;
    p.clip_height = g->current->clip_height;
    p.zmin = (f32) g->screen->w2;
    p.zmax = (f32) g->screen->h2;
    p.FarPlane = g->current->far_z;
    p.NearPlane = g->current->near_z;

    g->current->scissor[0].i = (s32) p.left_x;
    g->current->scissor[1].i = (s32) p.right_x;
    g->current->scissor[2].i = (s32) p.top_y;
    g->current->scissor[3].i = (s32) p.bottom_y;

    if (gWinDebug->enable != PBWDB_OFF) {
        debugShrink(&p.left_x, &p.right_x, &p.top_y, &p.bottom_y, &p.clip_width, &p.clip_height);
    }

    p.win_width = p.right_x - p.left_x;
    p.win_height = p.bottom_y - p.top_y;
    p.center_x = 0.5f * ((p.left_x + p.right_x) - p.frm_width);
    p.center_y = 0.5f * ((p.top_y + p.bottom_y) - p.frm_height);
    p.center_x = p.center_x + g->screen->xoff;
    p.center_y = p.center_y + g->screen->yoff;
    p.aspect = (g->current->aspect * p.win_width) / p.win_height;
    if ((g->screen->flags & 2) != 0) {
        p.aspect *= 2.0f;
    }

    p.hva_ang_x = (PI / 360.0) * p.view_angle_horiz;
    p.hva_sin_x = sin(p.hva_ang_x);
    p.hva_cos_x = cos(p.hva_ang_x);
    p.hva_tan_x = p.hva_sin_x / p.hva_cos_x;
    p.hva_tan_y = p.hva_tan_x / p.aspect;
    p.hva_ang_y = atan(p.hva_tan_y);
    p.hva_sin_y = sin(p.hva_ang_y);
    p.hva_cos_y = cos(p.hva_ang_y);
    p.hva_cot_x = 1.0f / p.hva_tan_x;
    p.hva_cot_y = 1.0f / p.hva_tan_y;
    p.pr_sx = p.hva_cot_x;
    p.pr_sy = p.hva_cot_y;
    p.pr_a = ((-2.0f * p.NearPlane) * p.FarPlane) / (p.FarPlane - p.NearPlane);
    p.pr_b = (p.NearPlane + p.FarPlane) / (p.FarPlane - p.NearPlane);

    g->current->hva_sin_x = p.hva_sin_x;
    g->current->hva_cos_x = p.hva_cos_x;
    g->current->hva_sin_y = p.hva_sin_y;
    g->current->hva_cos_y = p.hva_cos_y;
    identity__5mat44Fv(g->current->projection);
    g->current->projection[0][0] = p.pr_sx;
    g->current->projection[1][1] = -p.pr_sy;
    g->current->projection[2][2] = p.pr_b;
    g->current->projection[2][3] = 1.0f;
    g->current->projection[3][2] = p.pr_a;
    g->current->projection[3][3] = 0.0f;

    p.vp_sx = 0.5f * p.win_width;
    p.vp_sy = 0.5f * p.win_height;
    p.vp_sz = 0.5f * (p.zmin - p.zmax);
    p.vp_tx = p.center_x;
    p.vp_ty = p.center_y;
    p.vp_tz = 0.5f * (p.zmin + p.zmax);

    if (gWinDebug->enable != PBWDB_OFF) {
        calcZoom(&p);
    }

    identity__5mat44Fv(g->current->viewport);
    g->current->viewport[0][0] = p.vp_sx;
    g->current->viewport[1][1] = p.vp_sy;
    g->current->viewport[2][2] = p.vp_sz;
    g->current->viewport[3][0] = p.vp_tx;
    g->current->viewport[3][1] = p.vp_ty;
    g->current->viewport[3][2] = p.vp_tz;
    g->current->npc2screen[0][0] = p.vp_sx;
    g->current->npc2screen[0][1] = p.vp_sy;
    g->current->npc2screen[0][2] = p.vp_sz;
    g->current->npc2screen[0][3] = 1.0f;
    g->current->npc2screen[1][0] = p.vp_tx;
    g->current->npc2screen[1][1] = p.vp_ty;
    g->current->npc2screen[1][2] = p.vp_tz;
    g->current->npc2screen[1][3] = 0.0f;

    p.cp_sx = p.win_width / p.clip_width;
    p.cp_sy = p.win_height / p.clip_height;
    p.cp_sz = 1.0f;
    identity__5mat44Fv(g->current->clipport);
    g->current->clipport[0][0] = p.cp_sx;
    g->current->clipport[1][1] = p.cp_sy;
    g->current->clipport[2][2] = p.cp_sz;
    g->current->npc2clip[0] = p.cp_sx;
    g->current->npc2clip[1] = p.cp_sy;
    g->current->npc2clip[2] = p.cp_sz;
    g->current->npc2clip[3] = 1.0f;
    g->current->clip2npc[0] = 1.0f / p.cp_sx;
    g->current->clip2npc[1] = 1.0f / p.cp_sy;
    g->current->clip2npc[2] = 1.0f / p.cp_sz;
    g->current->clip2npc[3] = 1.0f;

    p.cs_sx = p.vp_sx / p.cp_sx;
    p.cs_sy = p.vp_sy / p.cp_sy;
    p.cs_sz = p.vp_sz / p.cp_sz;
    p.cs_tx = p.vp_tx;
    p.cs_ty = p.vp_ty;
    p.cs_tz = p.vp_tz;
    identity__5mat44Fv(g->current->clip_screen);
    g->current->clip_screen[0][0] = p.cs_sx;
    g->current->clip_screen[1][1] = p.cs_sy;
    g->current->clip_screen[2][2] = p.cs_sz;
    g->current->clip_screen[3][0] = p.cs_tx;
    g->current->clip_screen[3][1] = p.cs_ty;
    g->current->clip_screen[3][2] = p.cs_tz;
    g->current->clip2screen[0][0] = p.cs_sx;
    g->current->clip2screen[0][1] = p.cs_sy;
    g->current->clip2screen[0][2] = p.cs_sz;
    g->current->clip2screen[0][3] = 1.0f;
    g->current->clip2screen[1][0] = p.cs_tx;
    g->current->clip2screen[1][1] = p.cs_ty;
    g->current->clip2screen[1][2] = p.cs_tz;
    g->current->clip2screen[1][3] = 0.0f;

    mat44Mult(g->current->view_screen, g->current->viewport, g->current->projection);

    gVpScaleY = p.vp_sy / (448.0f * gScreenData[3] / gScreenData[3] / 2.0f);

    gPerspProjMtx[3][3] = 0.0f;
    gPerspProjMtx[3][1] = 0.0f;
    gPerspProjMtx[3][0] = 0.0f;
    gPerspProjMtx[2][1] = 0.0f;
    gPerspProjMtx[2][0] = 0.0f;
    gPerspProjMtx[1][3] = 0.0f;
    gPerspProjMtx[1][2] = 0.0f;
    gPerspProjMtx[1][0] = 0.0f;
    gPerspProjMtx[0][3] = 0.0f;
    gPerspProjMtx[0][2] = 0.0f;
    gPerspProjMtx[0][1] = 0.0f;
    gPerspProjMtx[0][0] = g->current->projection[0][0];
    gPerspProjMtx[1][1] = -g->current->projection[1][1];
    gPerspProjMtx[2][2] = g->current->far_z / (g->current->far_z - g->current->near_z);
    gPerspProjMtx[3][2] = -1.0f;
    gPerspProjMtx[2][3] = (g->current->near_z * g->current->far_z) / (g->current->far_z - g->current->near_z);
    g->current->proj_dirty = 0;
    g->screen->dirty = 0;
}

static void calcZoom(void* pv)
{
    PROJCALCINFO* p = (PROJCALCINFO*) pv;
    if (gWinDebug->enable == PBWDB_ZOOM) {
        f32 sx = p->vp_sx;
        f32 sy = p->vp_sy;
        f32 ex;
        f32 ey;

        p->vp_sx = sx * gWinDebug->x_scale;
        p->vp_sy *= gWinDebug->y_scale;
        ex = gWinDebug->x_scale - 1.0f;
        ey = gWinDebug->y_scale - 1.0f;
        ex -= 2.0f * gWinDebug->x_offset;
        ey -= 2.0f * gWinDebug->y_offset;
        p->vp_tx += sx * ex;
        p->vp_ty += sy * ey;
    }
}

/* The window edges, shrunk around the middle of the screen. The body is a
   conclusion: debugScissor and debugShrink do the same steps. */
static inline void shrinkWindow(f32* l, f32* r, f32* t, f32* b)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (gWinDebug->enable != PBWDB_OFF) {
        f32 sc = 0.5 * (1.0 - gWinDebug->win_scrn_scale);

        if (0.0 != gWinDebug->win_scrn_scale) {
            *l = g->screen->w * sc;
            *r = g->screen->w * (1.0f - sc);
            *t = g->screen->h * sc;
            *b = g->screen->h * (1.0f - sc);
        }
    }
}

static inline void shrinkClip(f32* w, f32* h, f32* s)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (0.0 != *s) {
        *w = g->screen->w * *s;
        *h = g->screen->h * *s;
    }
}

static void debugShrink(f32* l, f32* r, f32* t, f32* b, f32* w, f32* h)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (gWinDebug->enable != PBWDB_OFF) {
        f32 sc = 0.5 * (1.0 - gWinDebug->win_scrn_scale);

        if (0.0 != gWinDebug->win_scrn_scale) {
            *l = g->screen->w * sc;
            *r = g->screen->w * (1.0f - sc);
            *t = g->screen->h * sc;
            *b = g->screen->h * (1.0f - sc);
        }
        shrinkClip(w, h, &gWinDebug->clip_scrn_scale);
    }
}

/* 0x800C838C */
static void debugScissor(u32* p)
{
    PBWINGLOBALS* g = gWinGlobals;
    int x0, x1, y0, y1;
    f32 left, right, top, bottom;
    u8 unused[8]; /* only fills the stack frame, the original locals are not known */

    if (gWinDebug->enable != PBWDB_OFF) {
        if (gWinDebug->scissor_fullscreen != 0) {
            x0 = 0;
            y0 = 0;
            x1 = g->screen->w;
            y1 = g->screen->h;
        } else if (gWinDebug->win_scrn_scale) {
            shrinkWindow(&left, &right, &top, &bottom);
            x0 = left;
            x1 = right;
            y0 = top;
            y1 = bottom;
        }
        p[0x70] = x0 | (x1 << 16);
        p[0x71] = y0 | (y1 << 16);
        p[0x74] = x0 | (x1 << 16);
        p[0x75] = y0 | (y1 << 16);
    }
}

static void updateMatrices(void)
{
    PBWINGLOBALS* g = gWinGlobals;

    mat44Mult(g->current->world_npc, g->current->projection, g->current->camera);
    mat44Mult(g->current->world_screen, g->current->viewport, g->current->world_npc);
    mat44Mult(g->current->world_clip, g->current->clipport, g->current->world_npc);
}

/* 0x800C82C0 */
void pbUpdateMatricies(void)
{
    pbProjCalc();
    pbCameraCalc();
    updateMatrices();
}

/* Name and place from the Xbox list. Nothing calls it from outside, so the linker
   drops this copy. It is the first function the compiler writes out, and that gives
   the constants of the file their order. */
void pbInitProjection(void)
{
    MBWindowViewport(0.0f, 0.0f, 0.0f, 0.0f);
    MBWindowProjection(90.0f, 1.0f);
    MBWindowClip(2047.0f, 2047.0f, 1.0f, 65536.0f);
}
