/* Messages, the inventory panels and the screen saver (GCN MESSAGE.OBJ,
 * 0x8006B210-0x8006DC2C). Named after ScreenSaver(), which the main loop calls.
 *
 * Function names are the real ones from the Xbox build's MESSAGE.OBJ
 * (shell3D.pdb), also nuke_blits and the ScreenSaver...Weap helpers, which the
 * GameCube build only expands in their callers. The names of the tables and of
 * the ssave_ values come from the same list, assigned by order, value and use.
 *
 * The file is built with deferred inlining, so MWCC emits the functions in the
 * reverse of the order below.
 *
 * drawMemCardMessage was in memcard.c. It shares "static", the two text scales
 * and the variables next to those of ScrollMessageBox with this file, and with
 * nothing in memcard.c. It is probably EmergencyDialogBox of the Xbox build.
 *
 * Not proven: create_panel, draw_inventory_panels and saverAngle (made-up names,
 * the Xbox list has no such functions), the names of the struct fields, of the
 * text font/scale pairs and of panel_cos/panel_sin, and the "unused" arrays,
 * which only stand for the size of the original stack frames. The variables
 * below are not linked from here yet: 0x60 zero bytes at 0x80113754, between
 * the strings, are still unexplained.
 *
 * Still different: ScreenSaverUpdateWeap, print_n_of_m and drawMemCardMessage
 * (registers only), animate_panel_piece (registers and the order of a few
 * instructions), ControllerMessageBox (one branch more at the end of its loop).
 */

#include "types.h"
#include "game/atree.h"
#include "game/controls.h"
#include "game/gamemode.h"
#include "game/mb_font.h"
#include "game/mbnode.h"
#include "game/mbobject.h"
#include "game/player.h"
#include "game/tower.h"

/* ---- owned by other files ---- */
typedef struct PBMODELINFO {
    /* 0x0 */ void* header;
    /* 0x4 */ u32 geo_size;
    /* 0x8 */ u32 tex_size;
    /* 0xC */ s32 unready;
} PBMODELINFO; /* 0x10 */

typedef struct PBGLOBAL_MODEL {
    /* 0x0 */ s32 count;
    /* 0x4 */ PBMODELINFO info[1];
} PBGLOBAL_MODEL;

typedef struct PBGLOBALS {
    /* 0x00 */ u8 _pad00[0x30];
    /* 0x30 */ PBGLOBAL_MODEL* model;
} PBGLOBALS;
extern PBGLOBALS* gWinGlobals;

/* The short form of ROMTEX, see mb/mb_model.c. */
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

extern Player gPlayers[4];
extern char lbl_802A5D1C[][32]; /* the folder of each model */
extern char gTextWorkBuf[];
extern char gTextFormatBuf[];
extern void* lbl_80344BF8; /* a white picture */
extern void* lbl_80344E48; /* pictures of the buttons */
extern s32 lbl_80344E44;
extern mbnode* lbl_80344ECC; /* first node of the scene */
extern mbnode* lbl_80344EDC;
extern f32* lbl_80344EE8; /* the view, camera matrix at 0x64 */
extern void* sPowerupsBuf;
extern void* gDiag_DE8;
extern s32 options_state;
extern int gGameMode;
extern s32 gGameBusy;
extern s32 lbl_80344E04;
extern s32 lbl_803445D8;
extern s32 gDrawTextY;
extern u32 gClockStepTicks;
extern s64 gControllerButtons;
extern u32 lbl_80240FB0[4]; /* buttons held */
extern u32 lbl_80240FC0[4]; /* buttons pressed */
extern s32 lbl_80124C70[9]; /* crystals needed for each color */

extern int FixMLineText(const char* src, char* dst, char** lines);
extern int DrawNormalText(char* text, int font, f32 scale);
extern int FontHeight(int font, f32 scale);
extern int TextMLines(const char* text);
extern void DrawTextSub(s32 x, s32 y, s32 font, f32 scale, u32 color, f32 z, char* text);
extern int DrawTextKeepScale(f32 scale, s32 x, s32 y, s32 font, s32 color, char* text);
extern void DrawGlowText(f32 scale, s32 x, s32 y, char* text);
extern void MBFontMsgSetAlpha(int msg, int alpha);
extern int ScrollTextNum(s32 type, s32 msg);
extern int ScrollTextWidth(s32 type, s32 msg, s32 page, f32 scale);
extern int ScrollTextHeight(s32 type, s32 msg, s32 page, s32 gap, f32 scale);
extern void DrawScrollText(s32 type, s32 x, s32 y, s32 gap, s32 font, u32 color, s32 msg, s32 page);
extern void msgUpdate(void);
extern void MBHideMarkedMessages(void);
extern void MBLockMessages(int depth);
extern void MBUnlockMessages(int depth);

extern MBBlit* MBNewBlit(char* name, s32 x, s32 y);
extern MBBlit* MBNewTempQuad(void);
extern MBBlit* MBNewTempBlit(void* tex, int x, int y, int w, int h);
extern MBBlit* MBCreateBlit(void* node, s32 tex, s32 x, s32 y, s32 w, s32 h);
extern MBBlit* MBRemoveBlit(MBBlit* blit);
extern void MBBlitOrder(MBBlit* blit, MBBlit* after);
extern void MBBlitSetAlpha(MBBlit* blit, s32 alpha);
extern void MBBlitSetColor(MBBlit* blit, u32 color);
extern void mbBlitProject(MBBlit* blit, int w, int h);
extern void mbBlitCalcWidth(MBBlit* blit, int x, int y, f32 depth);
extern void mbBlitCvtCoord(MBBlit* blit, f32 depth);
extern void mbBlitUpdateEntry(MBBlit* blit, u32 keepMask, u32 setBits);
extern void mbBlitInit3414(MBBlit* blit, s32 a);
extern void mbInitBlitEntry(MBBlit* blit, s32 tex, int row);
extern s32 MBOX_FindTexture(const char* name, void** out);
extern s32 MBOX_FindTexture_Err(const char* name, void** out, s32 err);
extern GCROMTEX* MBRomTexPtr(s32 tex);
extern void MBEndFrame(void);

extern mbnode* MBNewNode(void* parent, f32* matrix, s32 type);
extern mbnode* MBRemoveNode(mbnode* node, int children);
extern void MBNodeSetParent(void* node, void* parent);
extern void MBNodeOrder(mbnode* node, mbnode* sibling);
extern void MBTreeSetFlags(mbnode* node, int mask, int val);
extern void MBTreeClearFlags(mbnode* node, int mask, int val);
extern s32 MBWorldSphereClip(f32* pos, f32 radius);
extern void* AtreeMatch(void* header, char* name, s32 report);
extern anode* AtreeInit(void* header, atree* tree, s32 flags, s32 size);
extern void AtreeDelete(atree* tree);
extern s32 AnimateATree(atree* tree, s32 sequence, s32 last);
extern void DoTexMods(void* header);

extern f32 NormalVector(f32* vector);
extern f32 Random(f32 range);
extern int RandInt(int range);
extern void CreateDirMatrix(f32* matrix, f32* direction, f32* up);
extern void PitchMat3(f32 angle, f32* matrix);
extern void MulMat3(f32* a, f32* b, f32* out);
extern void MulVec4Mat4(f32* vector, f32* out, f32* matrix);

extern void EnablePlayerControls(void);
extern void ClearAllPlayerControls(int mode);
extern void PlayerControls(void);
extern void WritePlayerInfo(s32 player);
extern void vibrators_off(void);
extern void serve_busy(s32 flags);
extern void ClockOncePerFrame(void);
extern void sysResetService(void);
extern void LoadVU1GameLogic(void);
extern int fn_80054CDC(void);
extern int fn_80055F68(int a, int b);
extern void fn_8009D37C(void);
extern void sndTestStopAll(void);
extern s32 sndFxQueUpdate(void);
extern void AudioSysSync(s32 a);
extern void AudioMusicVolUpdate(void);
extern void AudioKillBySound(s32 sound);
extern void AudioSelect(s32 a);
extern void AudioSelectReset(void);
extern void AudioStreamStop(void);
extern void ShopMusicStart(void);
extern int strcmp(const char* a, const char* b);
extern char* strcpy(char* dst, const char* src);
extern int sprintf(char* dst, const char* fmt, ...);

#define CopyVec3(dst, src) ((dst)[0] = (src)[0], (dst)[1] = (src)[1], (dst)[2] = (src)[2])

/* ---- types ---- */
typedef struct FSCROLL_DESC {
    char* circle;
    char* mask;
} FSCROLL_DESC;

/* One picture of the inventory panel. */
typedef struct PANEL_PIECE {
    /* 0x00 */ char* name;
    /* 0x04 */ s32 x;
    /* 0x08 */ s32 y;
    /* 0x0C */ s32 group; /* not read */
    /* 0x10 */ f32 scale; /* of its "n/m" text, 0 for none */
    /* 0x14 */ s32 xtext;
    /* 0x18 */ s32 ytext;
    /* 0x1C */ s32 width; /* from the picture */
    /* 0x20 */ s32 height;
} PANEL_PIECE; /* 0x24 */

typedef struct SSAVE_WEAP {
    /* 0x00 */ f32 pos[4];
    /* 0x10 */ f32 dir[4];
    /* 0x20 */ f32 pitch;
    /* 0x24 */ s32 inside; /* 1 once it is in the picture, below 0 after a bounce */
    /* 0x28 */ s32 time;
    /* 0x2C */ s32 delay;
    /* 0x30 */ s32 endtime;
    /* 0x34 */ f32 speed;  /* set, never read */
    /* 0x38 */ f32 dpitch; /* set, never read */
    /* 0x3C */ mbnode* node;
    /* 0x40 */ atree atree;
} SSAVE_WEAP; /* 0x88 */

/* ---- data ---- */
static f32 panel_cos[60] = {
    1.0f, 0.9945f, 0.9781f, 0.9511f, 0.9135f, 0.866f, 0.809f, 0.7431f, 0.6691f, 0.5878f,
    0.5f, 0.4067f, 0.309f, 0.2079f, 0.1045f, -0.0f, -0.1045f, -0.2079f, -0.309f, -0.4067f,
    -0.5f, -0.5878f, -0.6691f, -0.7431f, -0.809f, -0.866f, -0.9135f, -0.9511f, -0.9781f, -0.9945f,
    -1.0f, -0.9945f, -0.9781f, -0.9511f, -0.9135f, -0.866f, -0.809f, -0.7431f, -0.6691f, -0.5878f,
    -0.5f, -0.4067f, -0.309f, -0.2079f, -0.1045f, 0.0f, 0.1045f, 0.2079f, 0.309f, 0.4067f,
    0.5f, 0.5878f, 0.6691f, 0.7431f, 0.809f, 0.866f, 0.9135f, 0.9511f, 0.9781f, 0.9945f,
};
static f32 panel_sin[60] = {
    0.0f, 0.1045f, 0.2079f, 0.309f, 0.4067f, 0.5f, 0.5878f, 0.6691f, 0.7431f, 0.809f,
    0.866f, 0.9135f, 0.9511f, 0.9781f, 0.9945f, 1.0f, 0.9945f, 0.9781f, 0.9511f, 0.9135f,
    0.866f, 0.809f, 0.7431f, 0.6691f, 0.5878f, 0.5f, 0.4067f, 0.309f, 0.2079f, 0.1045f,
    -0.0f, -0.1045f, -0.2079f, -0.309f, -0.4067f, -0.5f, -0.5878f, -0.6691f, -0.7431f, -0.809f,
    -0.866f, -0.9135f, -0.9511f, -0.9781f, -0.9945f, -1.0f, -0.9945f, -0.9781f, -0.9511f, -0.9135f,
    -0.866f, -0.809f, -0.7431f, -0.6691f, -0.5878f, -0.5f, -0.4067f, -0.309f, -0.2079f, -0.1045f,
};

static f32 continue_scale = 0.5f;
static char* continue_text = "Press     Button when done.";
static char* scroll_image = "Scroll_A";

static FSCROLL_DESC fscroll_descs[4] = {
    {"greenCircTrans", "greenCircTransM"},
    {"greenCircTrans", "greenCircTransM"},
    {"greenCircTrans", "greenCircTransM"},
    {"greenCircTrans", "greenCircTransM"},
};
static MBBlit* scroll_zmask[2] = {NULL, NULL};
static MBBlit* fire_zmask[2] = {NULL, NULL};
static s32 last_fscroll_type = -1;

static char* color_names[4] = {"yel", "blu", "red", "gre"}; /* not used by any function */

static PANEL_PIECE I_Pieces[12] = {
    {"window_empty", 0, 0, 0, 0.0f, 0, 0},
    {"fangs", 56, 116, 1, 0.5f, 30, 2},
    {"feather", 56, 140, 1, 0.5f, 30, 2},
    {"claw", 56, 164, 1, 0.5f, 30, 2},
    {"orange_crystle", 6, 200, 2, 0.35f, 28, 2},
    {"red_crystle", 6, 216, 2, 0.35f, 28, 2},
    {"purple_crystle", 6, 232, 2, 0.35f, 28, 2},
    {"cyan_crystle", 6, 248, 2, 0.35f, 28, 2},
    {"green_crystle", 64, 200, 2, 0.35f, 28, 2},
    {"yellow_crystle", 64, 216, 2, 0.35f, 28, 2},
    {"white_crystle", 64, 232, 2, 0.35f, 28, 2},
    {"black_crystle", 64, 248, 2, 0.35f, 28, 2},
};
static PANEL_PIECE Shard_Pieces[9] = {
    {NULL, 0, 0},
    {"litch_piece", 0, 86},
    {"dragon_piece", 0, 124},
    {"chimera_piece", 0, 167},
    {"plague_piece", 22, 131},
    {"dryder_piece", 0, 106},
    {"genie_piece", 25, 72},
    {"yetti_piece", 0, 148},
    {"wraith_piece", 0, 63},
};
static PANEL_PIECE Panel_Pieces[4] = {
    {"s1_plyr", 0, 0},
    {"s2_plyr", 0, 256},
    {"S1_border", 0, 0},
    {"S2_border", 0, 256},
};
static PANEL_PIECE Quest_Pieces[12] = {
    {NULL, 0, 0},
    {"scimitar", 96, 32},
    {"ice_ax", 76, 32},
    {"lamp", 94, 58},
    {"billows", 77, 56},
    {"soul_savior", 98, 82},
    {NULL, 0, 0},
    {"book", 54, 32},
    {NULL, 0, 0},
    {"fire_scroll", 56, 80},
    {"lantern", 77, 81},
    {"javilin", 54, 56},
};
static s32 panel_font = 6;
static s32 panel_fx_speed = 1;
static s32 panel_fx_radius = 60;

static f32 ssave_max_z = 40.0f;
static f32 ssave_min_z = 5.0f;
static f32 ssave_dpitch = 6.2831853f;
static f32 ssave_speed = 10.0f;
static f32 ssave_rand = 0.1f;
static f32 ssave_delay = 3.0f;
static f32 ssave_endtime = 10.0f;
static char* ssave_desc[4] = {"SAVER_AXE", "SAVER_HAM", "SAVER_SWD", "SAVER_WND"};
static f32 ssave_initpos[4][3] = {
    {20.0f, 0.0f, 1.0f},
    {-20.0f, 0.0f, 1.0f},
    {0.0f, 20.0f, 1.0f},
    {0.0f, -20.0f, 1.0f},
};
static f32 ssave_initdir[4][3] = {
    {-1.0f, 0.0f, 1.0f},
    {1.0f, 0.0f, 1.0f},
    {0.0f, -1.0f, 1.0f},
    {0.0f, 1.0f, 1.0f},
};
static char* scroll_image1 = "Scroll_A";
static char* scroll_image2 = "Scroll_A";

static s32 panel_fx[4]; /* 0 comes in, 1 stands, 2 goes out */
static s32 panel_fx_timer[4];
static SSAVE_WEAP ssave_weap[4];
static u32 ssave_levels[4];
static MBBlit* shard_blits[4][9];
static MBBlit* quest_blits[4][12];
static MBBlit* panel_blits[4][4];
static MBBlit* I_blits[4][12];

s32 gModalRenderDepth;
static MBBlit* fire_image;
static s32 fscroll_base;
static s32 fscrollmask_base;
static s32 fscroll_vb;
s32 lbl_80344A44; /* the panels are there */
static s32 ssave_timer;
static s32 message_font;
static f32 message_scale;
static s32 dialog_font;
static f32 dialog_scale;
u8 gDiskErrorShown;
u8 lbl_80344A5D;
static s32 ssave_options;
static mbnode* ssave_node;

void ScreenSaver(void);
MBBlit* StartFireScroll(char* name, s32 type, s32 x, s32 y, s32 w, s32 h, s32 split, f32 depth);
int ServeFireScroll(void);
int ticks_for_firescroll(void);
static void nuke_blits(MBBlit** blits, int n);
static void ScreenSaverResetWeap(int i);
static void ScreenSaverCreateWeap(int i);
static void ScreenSaverEndWeap(int i);
static void ScreenSaverEnd(void);

/* ---- code ---- */
int ControllerMessageBox(s32 mask, s32 msg, s32 page, s32 sound)
{
    s32 x;
    s32 i;
    s32 ytext;
    s32 y;
    s32 busy = gGameBusy;
    s32 minw;
    u32 buttons;
    s32 first;
    MBBlit* blit;
    u32 color;
    s32 w;
    s32 h;
    s32 n;
    MBBlit* button;
    s32 last;
    s32 ybutton;
    s32 timer;
    s32 silent;

    if (page < 0) {
        first = 0;
        last = ScrollTextNum(0, msg) - 1;
    } else {
        first = page;
        last = page;
    }
    EnablePlayerControls();
    for (i = 0; i < 4; i++) {
        WritePlayerInfo(i);
    }
    gGameBusy = 1;
    gModalRenderDepth++;
    msgUpdate();
    MBHideMarkedMessages();
    MBLockMessages(gModalRenderDepth - 1);
    lbl_80344E04 = 1;
    minw = DrawNormalText(continue_text, 6, continue_scale) + 32;
    blit = MBNewBlit(scroll_image, 0, 0);
    button = MBCreateBlit(NULL, lbl_80344E44, 190, 8, 20, 20);
    for (page = first; page <= last; page++) {
        w = ScrollTextWidth(0, msg, page, 1.0f) + 96;
        h = ScrollTextHeight(0, msg, page, 4, 1.0f) + 96;
        w = w < minw ? minw : w > 512 ? 512 : w;
        x = 256 - w / 2;
        y = 160 - h / 2;
        ytext = y + 32;
        color = 0x160C03;
        timer = 15;
        mbBlitProject(blit, w, h);
        mbBlitCalcWidth(blit, x, y, -1.0f);
        while (1) {
            serve_busy(-5);
            silent = sndFxQueUpdate() ? 0 : 1;
            AudioSysSync(1);
            if (sound < 0) {
                silent = 1;
            }
            ClockOncePerFrame();
            sndFxQueUpdate();
            PlayerControls();
            if (lbl_803445D8 != 0) {
                ticks_for_firescroll();
            }
            ScreenSaver();
            AudioMusicVolUpdate();
            DrawScrollText(0, -256, ytext, 4, -1, color, msg, page);
            ybutton = gDrawTextY;
            mbBlitInit3414(button, 0);
            mbBlitCalcWidth(button, 190, ybutton + 8, -1.0f);
            DrawGlowText(continue_scale, -256, ybutton + 8, continue_text);
            MBEndFrame();
            if (timer <= 0) {
                buttons = 0;
                n = 0;
                for (i = 0; i < 4; i++) {
                    if ((mask & (1 << i)) && gPlayers[i].state != 0) {
                        n++;
                        buttons |= PlayerControl[i].edges;
                    }
                }
                if ((buttons & 0x8000000) || n == 0) {
                    if (sound >= 0 && !silent) {
                        AudioKillBySound(sound);
                    }
                    break;
                }
            } else if (timer > 0) {
                timer -= gClockStepTicks;
            }
            if (fn_80054CDC()) {
                break;
            }
        }
        if (!(gControllerButtons & 8)) {
            ClearAllPlayerControls(2);
        }
    }
    MBRemoveBlit(button);
    MBBlitOrder(StartFireScroll(scroll_image, -1, x, y, w, h, 0, 0.0f), blit);
    while (1) {
        serve_busy(-1);
        ClockOncePerFrame();
        sndFxQueUpdate();
        DrawScrollText(0, -256, ytext, 4, -1, color, msg, page - 1);
        if (!ServeFireScroll()) {
            break;
        }
        MBEndFrame();
    }
    MBRemoveBlit(blit);
    MBUnlockMessages(gModalRenderDepth - 1);
    gModalRenderDepth--;
    lbl_80344E04 = 0;
    gGameBusy = busy;
    for (i = 0; i < 4; i++) {
        gPlayers[i].hud_flags2 = 0;
    }
    ClearAllPlayerControls(4);
    LoadVU1GameLogic();
    return 0;
}

/* A real call in ControllerMessageBox. Why it was not expanded there is not known. */
#pragma dont_inline on
int ticks_for_firescroll(void)
{
    return 0;
}
#pragma dont_inline off

void FireScrollReset(void)
{
    fire_zmask[0] = NULL;
}

int FireScrollActive(void)
{
    if (fire_zmask[0]) {
        return 1;
    }
    return 0;
}

/* Starts the green circle that opens or closes the screen. */
MBBlit* StartFireScroll(char* name, s32 type, s32 x, s32 y, s32 w, s32 h, s32 split, f32 depth)
{
    s32 dh;
    s32 ymask;
    s32 hmask;
    s32 wmask;
    s32 mask;
    s32 circle;
    void* node;
    f64 offset;
    f32 zimage;
    f32 zcircle;
    f32 zmask;

    fn_8009D37C();
    if (scroll_zmask[0] != NULL) {
        if (split == 1) {
            return scroll_zmask[1];
        }
        return scroll_zmask[0];
    }

    if (type < 0) {
        if (++last_fscroll_type >= 4) {
            last_fscroll_type = 0;
        }
        type = last_fscroll_type;
    }

    if (depth < 1.0) {
        depth = 1.0f;
    }
    offset = depth - 1.0;
    zmask = 0.1875 + offset;
    zcircle = 0.125 + offset;
    zimage = 0.0625 + offset;

    dh = 0;
    ymask = y;
    if (y < 0) {
        dh = y + 32;
        ymask = 0;
    }
    hmask = h + dh;
    if (split == 1) {
        wmask = w / 2;
    } else {
        wmask = w;
    }

    mask = MBOX_FindTexture(fscroll_descs[type].mask, NULL);
    scroll_zmask[0] = MBCreateBlit(NULL, mask + 1, x, ymask, wmask, hmask);
    mbBlitCvtCoord(scroll_zmask[0], zmask);
    mbBlitUpdateEntry(scroll_zmask[0], 0xFFFFFFFF, 0x10000);
    if (split == 1) {
        scroll_zmask[1] = MBCreateBlit(NULL, mask + 1, x + wmask, ymask, wmask, hmask);
        mbBlitCvtCoord(scroll_zmask[1], zmask);
        mbBlitUpdateEntry(scroll_zmask[1], 0xFFFFFFFF, 0x10020);
    }
    fscrollmask_base = mask + 1;
    node = gDiag_DE8;

    if (name[0] != '\0') {
        fire_image = MBCreateBlit(node, MBOX_FindTexture(name, NULL), x, y, w, h);
        mbBlitCvtCoord(fire_image, zimage);
        mbBlitUpdateEntry(fire_image, 0xFFFFFFFF, 0x10000);
    }

    circle = MBOX_FindTexture(fscroll_descs[type].circle, NULL);
    fire_zmask[0] = MBCreateBlit(node, circle + 1, x, ymask, wmask, hmask);
    mbBlitCvtCoord(fire_zmask[0], zcircle);
    if (split == 1) {
        fire_zmask[1] = MBCreateBlit(node, circle + 1, x + wmask, ymask, wmask, hmask);
        mbBlitCvtCoord(fire_zmask[1], zcircle);
        mbBlitUpdateEntry(fire_zmask[1], 0xFFFFFFFF, 0x20);
    }
    fscroll_base = circle + 1;
    fscroll_vb = 0;

    if (split == 1) {
        return scroll_zmask[1];
    }
    return scroll_zmask[0];
}

void EndFireScroll(void)
{
    if (fire_image) {
        fire_image = MBRemoveBlit(fire_image);
    }
    if (scroll_zmask[0]) {
        scroll_zmask[0] = MBRemoveBlit(scroll_zmask[0]);
    }
    if (scroll_zmask[1]) {
        scroll_zmask[1] = MBRemoveBlit(scroll_zmask[1]);
    }
    if (fire_zmask[0]) {
        fire_zmask[0] = MBRemoveBlit(fire_zmask[0]);
    }
    if (fire_zmask[1]) {
        fire_zmask[1] = MBRemoveBlit(fire_zmask[1]);
    }
}

/* One frame of the circle. Returns 0 when it is done. */
int ServeFireScroll(void)
{
    s32 frame;
    s32 tex;
    u8 unused[8];

    if (fire_zmask[0] == NULL) {
        return 0;
    }
    if (gControllerButtons & 8) {
        if ((lbl_80240FB0[0] & 0x2000000) || (lbl_80240FC0[0] & 0x1000000)) {
            fscroll_vb += 2;
        }
    } else {
        fscroll_vb += gClockStepTicks;
    }
    frame = fscroll_vb >> 1;
    if (frame >= 21) {
        EndFireScroll();
        return 0;
    }
    tex = fscroll_base + frame;
    mbInitBlitEntry(fire_zmask[0], tex, 0);
    if (fire_zmask[1]) {
        mbInitBlitEntry(fire_zmask[1], tex, 0);
    }
    tex = fscrollmask_base + frame;
    mbInitBlitEntry(scroll_zmask[0], tex, 0);
    if (scroll_zmask[1]) {
        mbInitBlitEntry(scroll_zmask[1], tex, 0);
    }
    if (!(gControllerButtons & 8)) {
        ClearAllPlayerControls(2);
    }
    return 1;
}

/* Draws "n/m" next to picture i of the panel. */
void print_n_of_m(s32 i, s32 n, s32 m, s32 xoff, s32 alpha)
{
    s32 dy;
    char buf[72];
    s32 dx;
    s32 y;
    s32 w;
    s32 x;
    s32 msg;
    f32 scale;

    if (n < 0 || n > m) {
        n = m;
    }
    scale = I_Pieces[i].scale;
    x = xoff + I_Pieces[i].x;
    y = I_Pieces[i].y;
    dx = I_Pieces[i].xtext;
    dy = I_Pieces[i].ytext;
    if (scale <= 0.0) {
        return;
    }
    sprintf(buf, "%d", n);
    w = DrawNormalText(buf, panel_font, scale);
    x += dx;
    y += dy;
    msg = DrawTextKeepScale(scale, x - w, y, panel_font, 0xFFFFFF, buf);
    MBFontMsgSetAlpha(msg, alpha);
    sprintf(buf, "/%d", m);
    msg = DrawTextKeepScale(scale, x, y, panel_font, 0xFFFFFF, buf);
    MBFontMsgSetAlpha(msg, alpha);
}

/* Makes the picture of one piece. The suffix may be NULL. */
MBBlit* disp_piece(PANEL_PIECE* piece, s32 xoff, char* suffix)
{
    char buf[32];
    MBBlit* blit;
    s32 tex;
    GCROMTEX* rom;

    if (piece->name == NULL) {
        return NULL;
    }
    if (suffix != NULL) {
        sprintf(buf, "%s%s", piece->name, suffix);
    } else {
        strcpy(buf, piece->name);
    }
    tex = MBOX_FindTexture_Err(buf, NULL, 1);
    blit = MBNewBlit(buf, 0, 0);
    rom = MBRomTexPtr(tex);
    mbBlitCalcWidth(blit, piece->x + xoff, piece->y, 3.0f);
    if (rom != NULL) {
        mbBlitProject(blit, rom->Width, rom->Height);
        piece->width = rom->Width;
        piece->height = rom->Height;
    }
    return blit;
}

/* Moves one piece while the panel comes in (0), stands (1) or goes out (2). t runs from 0 to 1. */
void animate_panel_piece(f32 t, PANEL_PIECE* piece, MBBlit* blit, s32 xoff, s32 fx)
{
    s32 y;
    u8 unused[8];
    f32 dy;
    s32 h;
    s32 angle;
    f32 dx;
    s32 x;
    f32 t2;
    s32 w;

    if (blit == NULL) {
        return;
    }
    switch (fx) {
    case 0:
        t2 = t * t;
        angle = (piece->y + piece->x + (s32) (60.0f * (3.0f * (t2 * t)))) % 60;
        x = (piece->x + xoff) + (1.0f - t) * (panel_fx_radius * panel_cos[angle]);
        y = piece->y + (1.0f - t) * (panel_fx_radius * panel_sin[angle]);
        mbBlitCalcWidth(blit, x, y, 3.0f);
        t = 1.0f - t2;
        w = piece->width;
        h = piece->height;
        mbBlitProject(blit, w + w * t, h + h * t);
        MBBlitSetAlpha(blit, 255.0f * t);
        break;
    case 1:
        mbBlitCalcWidth(blit, piece->x + xoff, piece->y, 3.0f);
        mbBlitProject(blit, piece->width, piece->height);
        break;
    case 2:
        x = piece->x;
        if (x > 64) {
            dx = x - 64;
        } else {
            dx = -(64 - x);
        }
        y = piece->y;
        if (y > 180) {
            dy = y - 180;
        } else {
            dy = -(180 - y);
        }
        x = (x + xoff) + 10.0f * (dx * t);
        y = y + 10.0f * (dy * t);
        mbBlitCalcWidth(blit, x, y, 3.0f);
        w = piece->width;
        h = piece->height;
        mbBlitProject(blit, w + 5.0f * (w * t), h + 5.0f * (h * t));
        MBBlitSetAlpha(blit, 255.0f * t);
        break;
    }
}

/* Draws the panel of one player. Returns 1 when it has gone. */
int draw_inventory_panel(int player)
{
    Player* pl = &gPlayers[player];
    s32 done = 0;
    s32 xoff = player * 128;
    s32 alpha = 0;
    s32 fx = panel_fx[player];
    f32 t;
    s32 i;

    if (fx == 0) {
        t = panel_fx_timer[player] / 120.0f;
    } else {
        t = panel_fx_timer[player] / 15.0f;
    }
    if (pl->state == 0) {
        return 1;
    }
    if (I_blits[player][0] == NULL) {
        u32 j;

        for (i = 0; i < 12; i++) {
            I_blits[player][i] = disp_piece(&I_Pieces[i], xoff, NULL);
        }
        for (j = 0; j < 12; j++) {
            s32 has = towerGetRuneNearStat(player, j);

            quest_blits[player][j] = disp_piece(&Quest_Pieces[j], xoff, has ? NULL : "_empty");
        }
        for (j = 0; j < 9; j++) {
            if (PlayerHasRune(player, j)) {
                shard_blits[player][j] = disp_piece(&Shard_Pieces[j], xoff, NULL);
            } else {
                shard_blits[player][j] = NULL;
            }
        }
    }
    for (i = 0; i < 12; i++) {
        animate_panel_piece(t, &I_Pieces[i], I_blits[player][i], xoff, fx);
    }
    {
        u32 j;

        for (j = 0; j < 12; j++) {
            animate_panel_piece(t, &Quest_Pieces[j], quest_blits[player][j], xoff, fx);
        }
        for (j = 0; j < 9; j++) {
            animate_panel_piece(t, &Shard_Pieces[j], shard_blits[player][j], xoff, fx);
        }
    }
    switch (fx) {
    case 0:
        alpha = 255.0f * (1.0f - t);
        break;
    case 1:
        alpha = 0;
        break;
    case 2:
        alpha = 255.0f * t;
        break;
    }
    print_n_of_m(1, pl->save.stuff[pl->character].completion1[0], 12, xoff, alpha);
    print_n_of_m(2, pl->save.stuff[pl->character].completion1[1], 20, xoff, alpha);
    print_n_of_m(3, pl->save.stuff[pl->character].completion1[2], 28, xoff, alpha);
    for (i = 0; i < 8; i++) {
        print_n_of_m(i + 4, pl->save.stuff[pl->character].completion2[i + 1], lbl_80124C70[i + 1], xoff, alpha);
    }
    switch (panel_fx[player]) {
    case 0:
        panel_fx_timer[player] += panel_fx_speed * gClockStepTicks;
        if (panel_fx_timer[player] >= 120) {
            panel_fx[player] = 1;
        }
        break;
    case 2:
        panel_fx_timer[player] += panel_fx_speed * gClockStepTicks;
        if (panel_fx_timer[player] >= 15) {
            done = 1;
        }
        break;
    }
    if (panel_fx[player] != 2) {
        MBNewTempBlit(lbl_80344E48, xoff + 16, 280, 16, 16);
        DrawGlowText(0.5f, xoff + 40, 280, "Continue");
    }
    DrawTextKeepScale(0.45f, -(xoff + 64), 8, 6, 0, "Inv");
    return done;
}

void init_panel_blits(int player)
{
    panel_fx[player] = 0;
    panel_fx_timer[player] = 0;
    panel_blits[player][0] = NULL;
    I_blits[player][0] = NULL;
}

void init_inventory_panel(int player)
{
    panel_fx[player] = 2;
    panel_fx_timer[player] = 0;
}

void end_inventory_panel(int player)
{
    nuke_blits(panel_blits[player], 4);
    nuke_blits(I_blits[player], 12);
    nuke_blits(quest_blits[player], 12);
    nuke_blits(shard_blits[player], 9);
}

static void create_panel(int player, char* label)
{
    int i;

    if (panel_blits[player][0] == NULL) {
        for (i = 0; i < 4; i++) {
            if (i == 2 || i == 3) {
                label[0] = '\0';
            } else {
                label[0] = '1' + player;
                label[1] = '\0';
            }
            panel_blits[player][i] = disp_piece(&Panel_Pieces[i], player * 128, label);
        }
    }
}

void draw_panels(void)
{
    int i;
    char label[4];
    u8 unused[8];

    if (FireScrollActive()) {
        return;
    }
    if (!lbl_80344A44) {
        for (i = 0; i < 4; i++) {
            init_panel_blits(i);
            create_panel(i, label);
        }
    }
    for (i = 0; i < 4; i++) {
        draw_inventory_panel(i);
    }
    lbl_80344A44 = 1;
}

static int draw_inventory_panels(void)
{
    int i;
    int done = 1;

    for (i = 0; i < 4; i++) {
        if (!draw_inventory_panel(i)) {
            done = 0;
        }
    }
    return done;
}

/* Lets the four panels go out. */
void draw_fullscreen_inventory(void)
{
    int i;
    int done = 0;

    for (i = 0; i < 4; i++) {
        init_inventory_panel(i);
    }
    while (!done) {
        serve_busy(-1);
        ClockOncePerFrame();
        sndFxQueUpdate();
        done = draw_inventory_panels();
        MBEndFrame();
    }
    for (i = 0; i < 4; i++) {
        init_inventory_panel(i);
    }
    lbl_80344A44 = 0;
    LoadVU1GameLogic();
}

static void nuke_blits(MBBlit** blits, int n)
{
    int i;

    for (i = 0; i < n; i++) {
        if (*blits != NULL) {
            MBRemoveBlit(*blits);
        }
        *blits = NULL;
        blits++;
    }
}

static void ScreenSaverResetWeap(int i)
{
    ssave_weap[i].pos[0] = ssave_initpos[i][0];
    ssave_weap[i].pos[1] = ssave_initpos[i][1];
    ssave_weap[i].pos[2] = ssave_initpos[i][2];
    ssave_weap[i].time = 0;
    ssave_weap[i].delay = (s32) (60.0 * (ssave_delay * (0.5 + Random(1.0f)))) + 1;
    ssave_weap[i].endtime = 60.0 * (ssave_endtime * (0.5 + Random(1.0f)));
    ScreenSaverEndWeap(i);
}

static void ScreenSaverCreateWeap(int i)
{
    ssave_weap[i].node = MBNewNode(ssave_node, NULL, 0);
    ssave_weap[i].atree.root = AtreeInit(AtreeMatch(sPowerupsBuf, ssave_desc[i], 0), &ssave_weap[i].atree, 0, 0);
    if (ssave_weap[i].atree.root != NULL && ssave_weap[i].atree.root->obj != NULL) {
        MBNodeSetParent(ssave_weap[i].atree.root->obj, ssave_weap[i].node);
    }
    ssave_weap[i].pos[0] = ssave_initpos[i][0];
    ssave_weap[i].pos[1] = ssave_initpos[i][1];
    ssave_weap[i].pos[2] = ssave_initpos[i][2];
    ssave_weap[i].dir[0] = ssave_initdir[i][0];
    ssave_weap[i].dir[1] = ssave_initdir[i][1];
    ssave_weap[i].dir[2] = ssave_initdir[i][2];
    ssave_weap[i].dir[3] = ssave_weap[i].pos[3] = 0.0f;
}

static void ScreenSaverStartWeap(int i)
{
    if (ssave_weap[i].node == NULL) {
        ScreenSaverCreateWeap(i);
    }
    CopyVec3(ssave_weap[i].pos, ssave_initpos[i]);
    CopyVec3(ssave_weap[i].dir, ssave_initdir[i]);
    NormalVector(ssave_weap[i].dir);
    ssave_weap[i].pitch = 0.0f;
    ssave_weap[i].inside = 0;
    ssave_weap[i].speed = ssave_speed * (0.9 + Random(0.2f));
    ssave_weap[i].dpitch = ssave_dpitch * (0.9 + Random(0.2f));
    ssave_weap[i].delay = 0;
    MBTreeClearFlags(ssave_weap[i].node, 2, 0);
}

static f32 saverAngle(f32 angle)
{
    f64 a = angle;

    if (a > 3.14159265) {
        a -= 6.2831853;
    } else if (a <= -3.14159265) {
        a = 6.2831853 + a;
    }
    return a;
}

static void ScreenSaverUpdateWeap(int i)
{
    f32 mat[4][4];
    f32 unused[4];
    f32 pos[4];
    f32 dt;
    f32 dist;
    s32 clip;

    dt = (f32) gClockStepTicks / 30.0;
    dist = dt * ssave_speed;
    ssave_weap[i].time += gClockStepTicks;
    if (ssave_weap[i].time < ssave_weap[i].delay) {
        return;
    }
    if (ssave_weap[i].delay > 0) {
        ScreenSaverStartWeap(i);
    }
    ssave_weap[i].pos[0] = ssave_weap[i].pos[0] + dist * ssave_weap[i].dir[0];
    ssave_weap[i].pos[1] = ssave_weap[i].pos[1] + dist * ssave_weap[i].dir[1];
    ssave_weap[i].pos[2] = ssave_weap[i].pos[2] + dist * ssave_weap[i].dir[2];
    ssave_weap[i].pitch += -ssave_dpitch * dt;
    ssave_weap[i].pitch = saverAngle(ssave_weap[i].pitch);
    CreateDirMatrix(mat[0], ssave_weap[i].dir, NULL);
    PitchMat3(ssave_weap[i].pitch, mat[0]);
    MulMat3(mat[0], lbl_80344EE8 + 25, ssave_weap[i].node->mat[0]);
    MulVec4Mat4(ssave_weap[i].pos, pos, lbl_80344EE8 + 25);
    if (ssave_weap[i].pos[2] > ssave_max_z) {
        clip = 5;
    } else if (ssave_weap[i].pos[2] < ssave_min_z) {
        clip = 6;
    } else {
        clip = MBWorldSphereClip(pos, -1.0f);
    }
    if (ssave_weap[i].inside > 0) {
        switch (clip) {
        case 1:
            ssave_weap[i].dir[0] = 0.5 + Random(0.5f);
            ssave_weap[i].dir[1] += -ssave_rand + ssave_rand * Random(2.0f);
            break;
        case 2:
            ssave_weap[i].dir[0] = -(0.5 + Random(0.5f));
            ssave_weap[i].dir[1] += -ssave_rand + ssave_rand * Random(2.0f);
            break;
        case 3:
            ssave_weap[i].dir[1] = -(0.5 + Random(0.5f));
            ssave_weap[i].dir[0] += -ssave_rand + ssave_rand * Random(2.0f);
            break;
        case 4:
            ssave_weap[i].dir[1] = 0.5 + Random(0.5f);
            ssave_weap[i].dir[0] += -ssave_rand + ssave_rand * Random(2.0f);
            break;
        case 5:
            ssave_weap[i].dir[2] = -(0.5 + Random(0.5f));
            if (ssave_weap[i].time > ssave_weap[i].endtime) {
                ScreenSaverResetWeap(i);
                return;
            }
            break;
        case 6:
            ssave_weap[i].dir[2] = 0.5 + Random(0.5f);
            break;
        }
        if (clip != 0) {
            NormalVector(ssave_weap[i].dir);
            ssave_weap[i].inside = -10;
        }
    } else if (ssave_weap[i].inside < 0) {
        ssave_weap[i].inside = gClockStepTicks;
    } else if (clip == 0) {
        ssave_weap[i].inside = 1;
    }
    ssave_weap[i].node->mat[3][0] = pos[0];
    ssave_weap[i].node->mat[3][1] = pos[1];
    ssave_weap[i].node->mat[3][2] = pos[2];
    AnimateATree(&ssave_weap[i].atree, 0, 0);
}

static void ScreenSaverEndWeap(int i)
{
    AtreeDelete(&ssave_weap[i].atree);
    ssave_weap[i].node = MBRemoveNode(ssave_weap[i].node, 1);
}

static void ScreenSaverInitWeap(int i)
{
    int delay;

    ScreenSaverCreateWeap(i);
    ScreenSaverResetWeap(i);
    delay = i * 30 + RandInt(15);
    ssave_weap[i].delay = delay + 1;
}

static void ScreenSaverStart(void)
{
    mbnode* node;
    s32 i;
    u8 unused[12];

    AudioSelectReset();
    AudioStreamStop();
    ssave_options = options_state;
    options_state = 100;
    for (node = lbl_80344ECC; node != NULL; node = node->next) {
        if (node->type != MB_SORT_OBJECTS_NODE && node->type != MB_PSYS_DRAW_NODE && node != lbl_80344EDC) {
            MBTreeSetFlags(node, 2, 0);
        }
    }
    ssave_node = MBNewNode(NULL, NULL, 0);
    MBNodeOrder(lbl_80344ECC, ssave_node);
    for (i = 0; i < 4; i++) {
        ScreenSaverInitWeap(i);
    }
}

static void ScreenSaverEnd(void)
{
    mbnode* node;
    s32 i;

    for (i = 0; i < 4; i++) {
        ScreenSaverEndWeap(i);
    }
    MBRemoveNode(ssave_node, 1);
    for (node = lbl_80344ECC; node != NULL; node = node->next) {
        MBTreeClearFlags(node, 2, 0);
    }
    ClearAllPlayerControls(-2);
    options_state = ssave_options;
    switch (gGameMode) {
    case MG_SHOP:
        ShopMusicStart();
        break;
    case MG_PLAYER_SELECT:
        AudioSelect(1);
        break;
    }
}

static void ScreenSaverUpdate(void)
{
    int i;

    for (i = 0; i < 4; i++) {
        ScreenSaverUpdateWeap(i);
    }
}

/* Starts after ten minutes without a button. */
void ScreenSaver(void)
{
    int i;
    int done = 0;

    if ((gGameMode & MODE_GROUP_ATTRACT) || gGameMode == MG_GAMEMOVIE || gGameMode == MG_ENDING ||
        !fn_80055F68(0, 0)) {
        ssave_timer = 0;
        return;
    }
    ssave_timer += gClockStepTicks;
    for (i = 0; i < 4; i++) {
        if (ssave_levels[i] != PlayerControl[i].levels) {
            ssave_timer = 0;
        }
    }
    if (gControllerButtons & 0x100000000LL) {
        ssave_timer = 36000;
    }
    if ((u32) ssave_timer < 36000) {
        for (i = 0; i < 4; i++) {
            ssave_levels[i] = PlayerControl[i].levels;
        }
    } else {
        ScreenSaverStart();
        while (!done) {
            serve_busy(-1);
            ClockOncePerFrame();
            if (sPowerupsBuf != NULL) {
                DoTexMods(sPowerupsBuf);
            }
            ScreenSaverUpdate();
            PlayerControls();
            for (i = 0; i < 4; i++) {
                if (PlayerControl[i].levels != ssave_levels[i]) {
                    done = 1;
                }
            }
            MBEndFrame();
        }
        ScreenSaverEnd();
        ssave_timer = 0;
    }
}

/* One message on the whole screen, drawn once. */
void ScrollMessageBox(char* msg)
{
    char* lines[17];
    u8 unused[48];
    PBGLOBALS* globals;
    s32 busy;
    MBBlit* blit;
    PBMODELINFO* model;
    s32 nlines;
    s32 i;
    s32 size; /* width of the widest line, then the height of one */
    s32 e04;
    s32 boxw;
    s32 boxh;
    s32 x;
    s32 y;
    s32 w;
    f32 z;
    f32 zfade;
    MBBlit* quad;
    MBBlit* fade;

    gDiskErrorShown = 1;
    globals = gWinGlobals;
    busy = gGameBusy;
    blit = NULL;
    lbl_80344A5D = 1;
    e04 = lbl_80344E04;
    model = NULL;
    z = 0.9f;
    zfade = 1.0f;
    sysResetService();
    sndTestStopAll();
    vibrators_off();
    gGameBusy = 1;
    gModalRenderDepth++;
    msgUpdate();
    MBHideMarkedMessages();
    MBLockMessages(gModalRenderDepth - 1);
    lbl_80344E04 = 0;
    if (gWinGlobals != NULL && globals->model != NULL) {
        model = globals->model->info;
    }
    if (model != NULL && model->unready == 0 && strcmp(lbl_802A5D1C[0], "static") == 0) {
        blit = MBNewBlit(scroll_image1, 0, 0);
    } else {
        quad = MBNewTempQuad();
    }
    if (lbl_802A4AA4[6] != NULL) {
        message_font = 6;
        message_scale = 0.5f;
    } else {
        message_font = 0;
        message_scale = 1.3f;
    }
    nlines = FixMLineText(msg, gTextWorkBuf, lines);
    size = 0;
    for (i = 0; i < nlines; i++) {
        char* line = lines[i];
        s32 font = message_font;

        w = DrawNormalText(line, font, message_scale);
        if (w > size) {
            size = w;
        }
    }
    boxw = size + 96;
    size = FontHeight(message_font, message_scale);
    boxh = (size + 4) * TextMLines(msg) + 60;
    if (boxw < 256) {
        boxw = 256;
    } else if (boxw > 512) {
        boxw = 512;
    }
    x = 256 - boxw / 2;
    y = 160 - boxh / 2;
    if (blit != NULL) {
        mbBlitProject(blit, boxw, boxh);
        mbBlitCalcWidth(blit, x, y, z);
    } else {
        mbBlitProject(quad, boxw, boxh);
        mbBlitCalcWidth(quad, x, y, z);
        MBBlitSetColor(quad, -1);
    }
    y += 32;
    strcpy(gTextFormatBuf, msg);
    for (i = 0; i < nlines; i++) {
        s32 font = message_font;

        DrawTextSub(-256, y, font, message_scale, 0x160C03, z, lines[i]);
        y += size;
    }
    fade = MBNewTempBlit(lbl_80344BF8, 0, 0, 640, 480);
    mbBlitProject(fade, 640, 480);
    mbBlitCalcWidth(fade, 0, 0, zfade);
    MBBlitSetColor(fade, 0xFF000000);
    MBEndFrame();
    if (blit != NULL) {
        MBRemoveBlit(blit);
    }
    MBUnlockMessages(gModalRenderDepth - 1);
    gGameBusy = busy;
    gModalRenderDepth--;
    lbl_80344E04 = e04;
}

/* One frame of a message with a column of options to choose from. EmergencyDialogBox on the Xbox? */
void drawMemCardMessage(const char* msg, char** options, s32 noptions, s32 selected)
{
    PBGLOBALS* globals = gWinGlobals;
    s32 nlines;
    MBBlit* blit = NULL;
    s32 boxh;
    MBBlit* quad;
    s32 busy = gGameBusy;
    s32 boxw;
    s32 i;
    s32 y;
    char* lines[16];
    s32 w;
    s32 x;
    s32 wmax;
    s32 lineh;
    u8 unused[48];
    PBMODELINFO* model = NULL;

    gDiskErrorShown = 1;
    lbl_80344A5D = 1;
    sysResetService();
    vibrators_off();
    gGameBusy = 1;
    gModalRenderDepth++;
    msgUpdate();
    MBHideMarkedMessages();
    MBLockMessages(gModalRenderDepth - 1);
    if (gWinGlobals != NULL && globals->model != NULL) {
        model = globals->model->info;
    }
    if (model != NULL && model->unready == 0 && strcmp(lbl_802A5D1C[0], "static") == 0) {
        blit = MBNewBlit(scroll_image2, 0, 0);
    } else {
        quad = MBNewTempQuad();
    }
    if (lbl_802A4AA4[6] != NULL) {
        dialog_font = 6;
        dialog_scale = 0.5f;
    } else {
        dialog_font = 0;
        dialog_scale = 1.3f;
    }
    nlines = FixMLineText(msg, gTextWorkBuf, lines);
    wmax = 0;
    for (i = 0; i < nlines; i++) {
        w = DrawNormalText(lines[i], dialog_font, dialog_scale);
        if (w > wmax) {
            wmax = w;
        }
    }
    boxw = wmax + 96;
    lineh = FontHeight(dialog_font, dialog_scale) + 3;
    boxh = (lineh + 6) * (noptions + TextMLines(msg)) + 60;
    if (boxw < 256) {
        boxw = 256;
    } else if (boxw > 512) {
        boxw = 512;
    }
    x = 256 - boxw / 2;
    y = 160 - boxh / 2;
    if (blit != NULL) {
        mbBlitProject(blit, boxw, boxh);
        mbBlitCalcWidth(blit, x, y, 1.0f);
    } else {
        mbBlitProject(quad, boxw, boxh);
        mbBlitCalcWidth(quad, x, y, 1.0f);
        MBBlitSetColor(quad, -1);
    }
    y += 32;
    strcpy(gTextFormatBuf, msg);
    for (i = 0; i < nlines; i++) {
        DrawTextSub(-256, y, dialog_font, dialog_scale, 0x160C03, 1.0f, lines[i]);
        y += lineh;
    }
    y += 3;
    for (i = 0; i < noptions; i++) {
        if (i == selected) {
            DrawTextSub(-256, y, dialog_font, dialog_scale, 0xFFFFFF, 1.0f, options[i]);
        } else {
            DrawTextSub(-256, y, dialog_font, dialog_scale, 0x160C03, 1.0f, options[i]);
        }
        y += lineh;
    }
    MBEndFrame();
    if (blit != NULL) {
        MBRemoveBlit(blit);
    }
    MBUnlockMessages(gModalRenderDepth - 1);
    gGameBusy = busy;
    gModalRenderDepth--;
}
