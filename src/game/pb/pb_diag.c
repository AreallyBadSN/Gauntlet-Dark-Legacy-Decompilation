#include "game/ml_text.h"
#include "types.h"
#include "game/mbobject.h"

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* GDL diagnostic / debug HUD overlay (GCN PB_DIAG.OBJ region,
 * 0x800A573C-0x800A87C8). The Xbox shell3D PDB stubs this module out
 * (pbDiagMenu/pbDiagMenuDraw are 1-byte no-ops there), so most GCN names
 * are provisional/descriptive. This module draws the audio/frame/object/
 * texture diagnostic screens and a debug menu, driven by pad input via the
 * `buttons` control-state block. pbDiagCtrlInt / pbDiagCtrlFloat adjust a
 * menu value from D-pad/stick input with key-repeat + wrap.
 *
 * Status (stock GC 1.2.5): all 15 function bodies are present; 11 have
 * byte-exact native instruction bodies. Audio, SoundRow, Object and Menu
 * retain code residuals (Object and Menu two instructions each). The file's
 * own tables, pad words and texts are defined here; the small variables
 * (gDiag_*) and the table of track names are still extern. The TU remains
 * NonMatching: data placement and complete native equivalence
 * are still open; the default link uses the extracted fallback object. */

typedef struct WinGlobals {
    u8 _pad0[0x30];
    u32* f30;
} WinGlobals;

typedef struct DiagList {
    /* 0x00 */ struct AtreeRow* rows;
    /* 0x04 */ u8 _pad4[0x10];
    /* 0x14 */ s32 count;       /* number of entries */
} DiagList;

typedef struct DiagMenu {
    /* 0x00 */ s16 count;
    /* 0x02 */ u8 _pad2[2];
    /* 0x04 */ struct DiagMenuRow* rows;
} DiagMenu;

typedef struct DiagMenuRow {
    char name[32];
    s32 offset;
} DiagMenuRow;


/* --- this file's own data (names are ours) --- */
s32 pbDiagDrawObject(void);
s32 pbDiagDrawTexture(void);
s32 pbDiagDrawInfo(void);
s32 pbDiagDrawAudio(void);
extern s32 fn_800A5734(void);    /* leaves the diagnostic menu */

typedef struct DiagBgColor {
    s32 r;
    s32 g;
    s32 b;
} DiagBgColor;

typedef struct DiagMenuEntry {
    char name[8];
    s32 (*fn)(void);
} DiagMenuEntry;

static DiagBgColor sBgColor[9] = {
    {0, 0, 0}, {64, 64, 64}, {127, 0, 0}, {0, 127, 0}, {0, 0, 127},
    {255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {200, 200, 200}
};
static s32 sBlitColor[9] = {
    0x00000000, 0x00202020, 0x00300000, 0x00003000, 0x00000030,
    0x00FF0000, 0x0000FF00, 0x000000FF, 0x00C8C8C8
};
static f32 sStartPos[3] = {0.0f, -3.0f, -15.0f};
static DiagMenuEntry sDiagMenu[5] = {
    {"Objects", pbDiagDrawObject},
    {"Texture", pbDiagDrawTexture},
    {"Anims", pbDiagDrawInfo},
    {"Audio", pbDiagDrawAudio},
    {"Exit", fn_800A5734}
};
/* corners of the preview tiles and their sizes */
static s16 sTilePos[7][4][2] = {
    {{256, 0}, {511, 0}, {511, 255}, {256, 255}},
    {{256, 256}, {383, 256}, {383, 383}, {256, 383}},
    {{384, 256}, {447, 256}, {447, 319}, {384, 319}},
    {{448, 256}, {479, 256}, {479, 287}, {448, 287}},
    {{448, 288}, {463, 288}, {463, 303}, {448, 303}},
    {{448, 304}, {455, 304}, {455, 311}, {448, 311}},
    {{448, 312}, {451, 312}, {451, 315}, {448, 315}}
};
static s16 sTileSize[6][2] = {
    {256, 256}, {128, 128}, {64, 64}, {32, 32}, {16, 16}, {8, 8}
};
static char* sClampNames[4] = {"WRAP", "CLAMP S", "CLAMP T", "CLAMP ST"};

/* one row of an animation list */
typedef struct AtreeRow {
    char name[32];
    u8  _pad20[2];
    s16 spd;                /* 0x22 */
    u8  _pad24[12];
} AtreeRow;                 /* 0x30 */

/* the preview tree on the animation screen */
typedef struct DiagAtree {
    void** node;            /* 0x00 */
    AtreeRow* rows;         /* 0x04 */
    u8  _pad08[12];
    s16 frameCount;         /* 0x14 */
    u8  _pad16[6];
    f32 animT;              /* 0x1C */
    u8  _pad20[24];
    u16 dirty;              /* 0x38 */
    u8  _pad3A[14];
} DiagAtree;                /* 0x48 */

static u32 buttons[4];          /* pad words: held */
static u32 sPadPressed[4];
static u32 sPadRepeat[4];
static s32 gDiagBtns_B8[16];    /* chosen object per model file */
static s32 gDiagBtns_F8[16];    /* chosen texture per model file */
static s32 gDiagMenuList[24];   /* chosen tree per atree list */
static s32 sDiagListSels[24];   /* chosen animation per atree list */
static f32 sDiagPyr[3];
static f32 sDiagPos[3];
static u32 sDiagBlits[16];
static DiagAtree sDiagAtree;
static s32 sDiagClocks[256];
static f32 sDiagStartPos[3];

/* window globals pointer (owned by pb_window, gWinGlobals) */
extern WinGlobals* gWinGlobals;

/* chosen atree list */
extern s32 gDiagMenuIdx;        /* gDiagMenuIdx */

/* diag state (sdata/sbss, owned by this TU) */
extern s32 gDiagTurbo;          /* gDiagTurbo */
extern void* gDiagWhiteObj;     /* gDiagWhiteObj */
extern s32 gDiag_D4;            /* gDiag_D4 */
extern s32 gDiag_D8;            /* gDiag_D8 */
extern s32 gDiag_DC;            /* gDiag_DC */
extern s32 gDiagListSel;        /* gDiagListSel (menu-A highlight index) */
extern s32 gDiag_E0;            /* gDiag_E0 */
extern s32 gDiag_E4;            /* gDiag_E4 */
extern s32 gDiagRepeatDelay;    /* gDiagRepeatDelay */
extern s32 gDiagRepeatRate;     /* gDiagRepeatRate */
extern s32 gDiag_F0;            /* gDiag_F0 */
extern s32 gDiag_F4;            /* gDiag_F4 */
extern u32 lbl_80240FC0[];      /* pb frame/screen state block */
extern f32 gDiag_E68;           /* color-bar animation speed scale */
f32 pbDiagCtrlFloat(s32 axis, s32 pad, f32 val, f32 inc, f32 min, f32 max);

/* string-row list: count at +0x4C, row base at +0x5C, 24-byte rows */
typedef struct DiagStrRows {
    u8 _pad00[76];
    u32 count;              /* 0x4C */
    u8 _pad50[12];
    char* strs;             /* 0x5C */
} DiagStrRows;

typedef struct DiagRow {       /* 24-byte string row */
    char name[22];
    s16  val;
} DiagRow;

extern u32 gDiag_FC;
extern s32 gDiag_D0C;
extern s32 gDiag_F0;
extern s32 gDiag_DEC;
extern s32 gDiag_E6C;
extern s32 gDiag_E70;
extern u64 gControllerButtons;  /* low half = sFlags@803445CC */
extern f32 gIdentityMatrix[];
extern void MBSetAmbient(int idx, f32 v);
extern int  MBAddLight(f32* dir, f32* color, f32 intensity);
extern void MBWindowViewport(f32 a, f32 b, f32 c, f32 d);
extern s32 MBOX_NewObject(char* name, f32* mtx, int a, int b);
extern void* MBOX_FindTexture_Err(char* name, int a, int b);
extern s32 MBCreateBlit(s32 a, void* tex, int b, int c, int d, int e);
extern void mbBlitCvtCoord(s32 blit, f32 v);
extern void MBBlitSetColor(s32 blit, s32 color);
extern void MBSetObject(s32 obj, void* data);
extern void MBTreeSetAltTex(s32 obj, int idx, void* tex, int a);
extern void CreatePYRMatrix(s32 obj, void* pyr);
extern u8* MBOX_ReallyFindObject(void* entry, int a, int b, int c);
void pbDiagDrawColorBars(void);
void pbDiagDrawStrRow(DiagStrRows* p);
s32 pbDiagCtrlInt(s32 axis, s32 pad, s32 val, s32 inc, s32 min, s32 max);

/* object record view (also the DiagStrRows passed to pbDiagDrawStrRow) */
typedef struct DiagObjView {
    u8   _pad00[32];
    char name[44];          /* 0x20 */
    s32  count;             /* 0x4C */
    u8   _pad50[12];
    DiagRow* rows;          /* 0x5C: 24-byte rows */
} DiagObjView;


extern u32 gDiag_FC;
extern s32 gDiag_D0C;            /* gDiag_FC */
extern u32 gDiag_D00;           /* gDiag_D00 */
extern u32 gDiag_D04;           /* gDiag_D04 */
extern s32 gDiag_D08;           /* gDiag_D08 */

/* --- text / draw primitives + subsystem init (other TUs) --- */
extern void AudioStopSelect(void);
extern void AudioSelectReset(void);
extern void MBTreeInit(void);
extern void DebugCamInit(void); /* newcam.c: init the pb-diag debug camera */
extern void* MBOX_FindTexture(const char* name, int arg);
extern int strlen(const char* s);

void pbResetDiag(void);

/* audio bank table (owned by the sound driver): counts + column arrays */
typedef struct AudioBankTable {
    s32 count;              /* 0x00: number of banks */
    u8  _pad04[8];
    struct AudioRomMode* banks;              /* 0x0C: bank records, stride 9364 */
    struct AudioSubEntry* subs;               /* 0x10: sub-sound records, stride 44 */
    struct VoiceRec* voices;             /* 0x14: voice records, stride 28 */
} AudioBankTable;

extern AudioBankTable* sAudioBankTable;
extern s32 gDiag_D28;           /* selected bank */
extern s32 gDiag_D2C;           /* selected sound */
extern s32 gDiag_D30;           /* selected voice row */
extern s32 gDiag_D34;           /* selected sub-sound */
extern s32 gDiag_D38;           /* focused column (0/1/2) */
extern int sprintf(char* dst, const char* fmt, ...);
extern int printf(const char* fmt, ...);

extern s32 gDiag_D3C;           /* audio column selector */
extern s32 gDiag_D40;           /* volume A */
extern s32 gDiag_D44;           /* volume B */
extern s32 gDiag_D48;           /* master volume */
extern s32 gDiag_D4C;           /* voice slot (-1 = auto) */
extern s32 gDiag_D50;           /* pan */
extern s32 gDiag_D54;           /* last started voice mask */
extern s32 gDiag_D58;           /* autoplay mode (0/1/2/3/4/16/64) */
extern f32 gDiag_D5C;           /* next-advance time */
extern u16 gDiag_D60;           /* last queue/start status */
extern s32 sAudioQueBusy;
extern s32 sAudioMute;
extern f32 sMusicFadeBase;
extern u32 lbl_80126C10[];      /* track names; this file's data too, not moved yet */
extern void audio_init(void);
extern void AudioEmptyCb2(void);
extern s32 RandInt(void);
extern f32 Random(f32 range);
extern void AudioClearTracks(void);
extern s32 AudioBankQueueName(u8* snd, u8* name, int a);
extern s32 sndFxStartVoice(s32 slot, u32 id, s32 volA, s32 a, s32 volB, s32 pan);
extern s32 AudioSetMode(u8* bank);
extern void AudioKillMask(u32 mask);
extern void sndFxResetVoices(void);
void pbDiagDrawSoundRow(void);

/* audio browser: bank/sound/voice playback console over the sound driver.
 * Layout cross-verified against game/audio/audio.c's independently
 * reconstructed AudioRomRoot/AudioRomModeBankEntry/AudioRomBankEntry (same
 * audatps2.rom data, loaded once via AudioLoadRom): this TU's
 * `sAudioBankTable->banks` (stride 9364) is audio.c's `AudioRomRoot.modes`,
 * an array of "mode" records (name[16] + bankCount + 32 SndSlots entries);
 * `sAudioBankTable->subs` (stride 44) is audio.c's `AudioRomRoot.banks`
 * (AudioRomBankEntry); the local field names below predate the
 * cross-reference and are kept for source-diff stability. `numParts` and
 * `soundCount` name two fields AudioLoadRom's byte-swap pass touches but
 * never itself reads (its own comments leave them unnamed "_014/_018"
 * style); the names here come from this TU's own loop-bound usage. */
typedef struct SndSlots {
    char name[20];
    s32 f014;        /* 0x14 (20): matches audio.c's own unnamed field at
                       * this exact offset in AudioRomModeBankEntry (also
                       * byte-swapped by AudioLoadRom but never itself
                       * interpreted there); this TU's case-2 voice-row
                       * cursor bound reads it (pbDiagDrawAudio) but the
                       * value's real meaning is unconfirmed. */
    s32 numParts;    /* 0x18 (24): valid slots[] entries (loop bound) */
    s32 slots[64];   /* 0x1C (28): ROM sub-bank ids, one per part */
    s32 loadedPart;  /* 0x11C (284): currently-loaded part index */
    s32 loadedHandle;/* 0x120 (288) */
} SndSlots;            /* 0x124 (292): one of AudioRomMode.banks[32] */

/* sAudioBankTable->banks[] element (9364-byte stride: name + count + 32
 * SndSlots entries, verified by AudioLoadRom's 9364-byte mode stride). */
typedef struct AudioRomMode {
    char     name[16];  /* 0x00 */
    s32      bankCount; /* 0x10 (16): valid banks[] entries */
    SndSlots banks[32]; /* 0x14 (20) */
} AudioRomMode;          /* 0x2494 (9364) */

/* sAudioBankTable->subs[] element (44-byte stride, audio.c's
 * AudioRomBankEntry: firstSound@38/loadState@40/handle@42 verified there;
 * soundCount@36 sits in what audio.c leaves as unread padding but this
 * TU's D30-windowing loops (pbDiagDrawAudio/pbDiagDrawSoundRow) both read
 * it as the voice[]-range count owned by this sub-bank entry). */
typedef struct AudioSubEntry {
    u8  _pad0[16];
    char name[20];   /* 0x10 (16) */
    s16 soundCount;  /* 0x24 (36): voice[] entries owned by this sub-bank */
    s16 firstSound;  /* 0x26 (38): first voice[] index */
    s16 loadState;   /* 0x28 (40) */
    u16 handle;      /* 0x2A (42) */
} AudioSubEntry;       /* 0x2C (44) */

typedef struct VoiceRec {
    char name[20];
    f32 dur;        /* 0x14 */
    u8  _pad18[4];
} VoiceRec;         /* 28-byte voice record */

s32 pbDiagDrawAudio(void)
{
    AudioRomMode* bank;
    VoiceRec* voice;
    SndSlots* snd;
    AudioSubEntry* sub;
    s32 v;
    u32 id;
    u32 w;
    f64 hold;
    f32 dur;
    char buf[64];
    u8 _spare[84];

    if (gDiag_E4 != gDiag_E0) {
        v = 0;
        gDiag_D34 = v;
        gDiag_D30 = v;
        gDiag_D2C = v;
        gDiag_D28 = v;
        gDiag_D38 = 2;
        gDiag_D3C = v;
        gDiag_D40 = 127;
        gDiag_D44 = 127;
        gDiag_D48 = -1;
        gDiag_D4C = -1;
        gDiag_D50 = v;
        gDiag_D54 = v;
        gDiag_D58 = v;
        audio_init();
        AudioEmptyCb2();
        gDiag_D60 = v;
        gDiag_D5C = 0.0f;
    }
    fn_800C008C(0x0000FF00, -1, 1, "AUDIO VIEW");
    fn_800C008C(0x00FF0000, 2, 4, "MODE    PART/BANK      Sound NAME         NUM       LENGTH");
    pbDiagDrawSoundRow();
    bank = &sAudioBankTable->banks[gDiag_D28];
    snd = &bank->banks[gDiag_D2C];
    sub = &sAudioBankTable->subs[snd->slots[gDiag_D34]];
    voice = &sAudioBankTable->voices[sub->firstSound];
    if (gDiag_D58 != 0 && sMusicFadeBase >= gDiag_D5C) {
        if (gDiag_D58 >= 2 && gDiag_D58 <= 4) {
            gDiag_D30 = gDiag_D30 + 1;
        } else if (gDiag_D58 > 4) {
            gDiag_D30 = gDiag_D30 + (RandInt() + 1);
        }
        while (gDiag_D30 >= sub->soundCount) {
            gDiag_D30 = gDiag_D30 - sub->soundCount;
            if (gDiag_D34 < snd->numParts - 1) {
                gDiag_D34 = gDiag_D34 + 1;
            } else {
                v = (gDiag_D2C + 1) % bank->bankCount;
                gDiag_D34 = 0;
                gDiag_D2C = v;
            }
            snd = &bank->banks[gDiag_D2C];
            sub = &sAudioBankTable->subs[bank->banks[gDiag_D2C].slots[gDiag_D34]];
        }
        voice = &sAudioBankTable->voices[sub->firstSound];
        if (voice[gDiag_D30].dur > 0.0) {
            if (snd->loadedPart != gDiag_D34) {
                AudioClearTracks();
                gDiag_D60 = AudioBankQueueName((u8*)snd, (u8*)sub->name, 0);
            }
            id = gDiag_D30 | (sAudioBankTable->banks[gDiag_D28].banks[gDiag_D2C].slots[gDiag_D34] << 16);
            v = sndFxStartVoice(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
            gDiag_D60 = v;
            gDiag_D54 = (v >> 8) & 0xFF;
            if (gDiag_D58 <= 2) {
                dur = voice[gDiag_D30].dur;
                hold = 10.0;
                hold = (hold < dur) ? hold : dur;
                gDiag_D5C = (f32)(sMusicFadeBase + hold);
            } else if (gDiag_D58 == 4) {
                gDiag_D5C = (f32)(0.1 + sMusicFadeBase);
            } else {
                gDiag_D5C = (f32)(1.0 + sMusicFadeBase + Random(2.0f));
            }
        }
    }
    sprintf(buf, "VOL:%03d", gDiag_D40);
    fn_800C008C((gDiag_D3C == 0) ? 0x0000FF00 : 0x00FFFFFF, 2, 37, buf);
    sprintf(buf, "PAN:%03d", gDiag_D44);
    fn_800C008C((gDiag_D3C == 1) ? 0x0000FF00 : 0x00FFFFFF, 16, 37, buf);
    sprintf(buf, "MASTERVOL:%03d", gDiag_D48);
    fn_800C008C((gDiag_D3C == 2) ? 0x0000FF00 : 0x00FFFFFF, 26, 37, buf);
    sprintf(buf, "TESTMODE:%2d  ", gDiag_D58);
    fn_800C008C(0x00FF0000, 45, 37, buf);
    sprintf(buf, "TRACK:%s", lbl_80126C10[gDiag_D4C + 1]);
    fn_800C008C((gDiag_D3C == 3) ? 0x0000FF00 : 0x00FFFFFF, 2, 38, buf);
    sprintf(buf, "PRI:%03d", gDiag_D50);
    fn_800C008C((gDiag_D3C == 4) ? 0x0000FF00 : 0x00FFFFFF, 16, 38, buf);
    switch (gDiag_D38 = pbDiagCtrlInt(0, 0, gDiag_D38, 1, 0, 3)) {
    case 0:
        v = pbDiagCtrlInt(1, 0, gDiag_D28, 1, 0, sAudioBankTable->count);
        if (v != gDiag_D28) {
            gDiag_D28 = v;
            gDiag_D30 = 0;
            gDiag_D34 = 0;
            gDiag_D2C = 0;
            gDiag_D60 = AudioSetMode((u8*)&sAudioBankTable->banks[v]);
        }
        break;
    case 1:
        if (gDiagRepeatDelay != 0) {
            break;
        }
        w = buttons[0];
        if (w & 0xC0) {
            gDiagRepeatDelay = gDiagRepeatRate;
            if (gDiag_D34 < snd->numParts - 1) {
                gDiag_D34 = gDiag_D34 + 1;
                sub = &sAudioBankTable->subs[snd->slots[gDiag_D34]];
            } else {
                gDiag_D2C = (gDiag_D2C + 1) % bank->bankCount;
                gDiag_D34 = 0;
                snd = &bank->banks[gDiag_D2C];
                sub = &sAudioBankTable->subs[snd->slots[0]];
            }
        } else if (w & 0x30) {
            gDiagRepeatDelay = gDiagRepeatRate;
            if (gDiag_D34 > 0) {
                gDiag_D34 = gDiag_D34 - 1;
                sub = &sAudioBankTable->subs[snd->slots[gDiag_D34]];
            } else {
                gDiag_D2C = gDiag_D2C - 1;
                if (gDiag_D2C < 0) {
                    gDiag_D2C = bank->bankCount - 1;
                }
                snd = &bank->banks[gDiag_D2C];
                gDiag_D34 = snd->numParts - 1;
                sub = &sAudioBankTable->subs[snd->slots[gDiag_D34]];
            }
        } else {
            break;
        }
        gDiag_D30 = 0;
        if (snd->loadedPart != gDiag_D34) {
            AudioClearTracks();
            gDiag_D60 = AudioBankQueueName((u8*)snd, (u8*)sub->name, 0);
        }
        break;
    case 2:
        v = pbDiagCtrlInt(1, 0, gDiag_D30, 1, 0, snd->f014);
        if (v != gDiag_D30) {
            gDiag_D30 = v;
            if (buttons[0] & 0x02000000) {
                id = gDiag_D30 | (sAudioBankTable->banks[gDiag_D28].banks[gDiag_D2C].slots[gDiag_D34] << 16);
                v = sndFxStartVoice(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
                gDiag_D60 = v;
                gDiag_D54 = (v >> 8) & 0xFF;
                dur = voice[gDiag_D30].dur;
                if (dur > 0.0) {
                    hold = 10.0;
                    hold = (hold < dur) ? hold : dur;
                    gDiag_D5C = (f32)(sMusicFadeBase + hold);
                } else {
                    gDiag_D5C = 10.0f + sMusicFadeBase;
                }
            }
        }
        break;
    }
    if ((sPadPressed[0] & 0x02000000) ||
        ((buttons[0] & 0x02000000) && sMusicFadeBase >= gDiag_D5C)) {
        id = gDiag_D30 | (sAudioBankTable->banks[gDiag_D28].banks[gDiag_D2C].slots[gDiag_D34] << 16);
        v = sndFxStartVoice(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
        gDiag_D60 = v;
        gDiag_D54 = (v >> 8) & 0xFF;
        dur = voice[gDiag_D30].dur;
        if (dur > 0.0) {
            hold = 10.0;
            hold = (hold < dur) ? hold : dur;
            gDiag_D5C = (f32)(sMusicFadeBase + hold);
        } else {
            gDiag_D5C = 10.0f + sMusicFadeBase;
        }
    }
    if (sPadPressed[0] & 0x04000000) {
        if (gDiag_D4C < 0) {
            AudioKillMask(gDiag_D54);
        } else {
            AudioKillMask(1 << gDiag_D4C);
        }
        sAudioQueBusy = 0;
        gDiag_D5C = 0.0f;
    }
    if (sPadPressed[0] & 0x01000000) {
        sndFxResetVoices();
        gDiag_D58 = 0;
    }
    switch (gDiag_D3C = pbDiagCtrlInt(0, 1, gDiag_D3C, 1, 0, 5)) {
    case 0:
        gDiag_D40 = pbDiagCtrlInt(1, 1, gDiag_D40, 1, 0, 255);
        break;
    case 1:
        gDiag_D44 = pbDiagCtrlInt(1, 1, gDiag_D44, 1, 0, 255);
        break;
    case 2:
        v = pbDiagCtrlInt(1, 1, gDiag_D48, 1, 0, 255);
        if (v != gDiag_D48 && sAudioMute == 0) {
            gDiag_D48 = v;
            AudioEmptyCb2();
            sAudioQueBusy = 0;
        }
        break;
    case 3:
        gDiag_D4C = pbDiagCtrlInt(1, 1, gDiag_D4C, 1, -1, 5);
        break;
    case 4:
        gDiag_D50 = pbDiagCtrlInt(1, 1, gDiag_D50, 1, 0, 127);
        break;
    }
    if (sPadPressed[1] & 0x04000000) {
        switch (gDiag_D3C) {
        case 0:
            gDiag_D40 = 127;
            break;
        case 1:
            gDiag_D44 = 127;
            break;
        case 2:
            if (gDiag_D48 != 127 && sAudioMute == 0) {
                gDiag_D48 = 127;
                AudioEmptyCb2();
                sAudioQueBusy = 0;
            }
            break;
        case 3:
            gDiag_D4C = -1;
            break;
        case 4:
            gDiag_D50 = 0;
            break;
        }
    }
    if ((sPadPressed[1] & 0x02000000) ||
        ((buttons[1] & 0x02000000) && sMusicFadeBase >= gDiag_D5C)) {
        id = gDiag_D30 | (sAudioBankTable->banks[gDiag_D28].banks[gDiag_D2C].slots[gDiag_D34] << 16);
        v = sndFxStartVoice(gDiag_D4C, id, gDiag_D40, 0, gDiag_D44, gDiag_D50);
        gDiag_D60 = v;
        gDiag_D54 = (v >> 8) & 0xFF;
        dur = voice[gDiag_D30].dur;
        if (dur > 0.0) {
            hold = 10.0;
            hold = (hold < dur) ? hold : dur;
            gDiag_D5C = (f32)(sMusicFadeBase + hold);
        } else {
            gDiag_D5C = 10.0f + sMusicFadeBase;
        }
    }
    if (sPadPressed[1] & 0x01000000) {
        switch (gDiag_D58) {
        case 0:
            gDiag_D58 = 1;
            break;
        case 1:
            gDiag_D58 = 2;
            break;
        case 2:
            gDiag_D58 = 3;
            break;
        case 3:
            gDiag_D58 = 4;
            break;
        case 4:
            gDiag_D58 = 16;
            break;
        case 16:
            gDiag_D58 = 64;
            break;
        case 64:
        default:
            gDiag_D58 = 0;
            break;
        }
        gDiag_D5C = 0.0f;
    }
    sprintf(buf, "ACK: 0x%04x ", gDiag_D60);
    fn_800C008C(0x00FF0000, 2, 39, buf);
    if (buttons[0] & 0x08000000) {
        sndFxResetVoices();
        return 1;
    }
    return 0;
}

/* sound-browser columns: banks / sounds+subsounds / voices */
void pbDiagDrawSoundRow(void)
{
    u32 col1;
    int i;
    SndSlots* snd;
    int k;
    int bot;
    SndSlots* snd2;
    int row;
    AudioRomMode* bank;
    u32 col2;
    int s;
    AudioSubEntry* sub2;
    VoiceRec* voice;
    u32 col3;
    int top;
    int sel;
    int flat;
    int t;
    int flag;
    AudioSubEntry* sub;
    char buf[120];

    col1 = (gDiag_D38 == 0) ? 0x00FFFF00 : 0x0000FF00;
    for (i = 0; i < sAudioBankTable->count; i++) {
        sprintf(buf, "%-19s", &sAudioBankTable->banks[i]);
        fn_800C008C((i == gDiag_D28) ? col1 : 0x00FFFFFF, 2, i + 5, buf);
    }
    bank = &sAudioBankTable->banks[gDiag_D28];
    if (gDiag_D38 == 1) {
        col2 = 0x00FFFF00;
    } else {
        col2 = 0x0000FF00;
    }
    sel = -1;
    flat = 0;
    for (s = 0; s < bank->bankCount; s++) {
        int n = bank->banks[s].numParts;
        for (k = 0; k < n; k++) {
            if (s == gDiag_D2C && k == gDiag_D34) {
                sel = flat;
            }
            flat++;
        }
        flat++;
    }
    t = (sel - 15 > 0) ? (sel - 15) : 0;
    bot = t + 29;
    top = t;
    if (bot >= flat) {
        bot = flat - 1;
        top = (flat - 30 > 0) ? (bot - 29) : 0;
    }
    row = 0;
    for (s = 0; s < bank->bankCount; s++) {
        snd = &bank->banks[s];
        if (row >= top && row <= bot) {
            sprintf(buf, "%-19s", snd);
            fn_800C008C((s == gDiag_D2C) ? col2 : 0x00FFFFFF, 10, row + 5 - top, buf);
        }
        row++;
        for (k = 0; k < snd->numParts; k++) {
            sub = &sAudioBankTable->subs[snd->slots[k]];
            if (row >= top && row <= bot) {
                sprintf(buf, "  %-17s", sub->name);
                flag = 0;
                if (s == gDiag_D2C && k == gDiag_D34) {
                    flag = 1;
                }
                fn_800C008C(flag ? col2 : 0x00FFFFFF, 10, row + 5 - top, buf);
            }
            row++;
        }
    }
    while (row < 30) {
        fn_800C008C(0x00FFFFFF, 10, row + 5, "                    ");
        row++;
    }
    snd2 = &sAudioBankTable->banks[gDiag_D28].banks[gDiag_D2C];
    sub2 = &sAudioBankTable->subs[snd2->slots[gDiag_D34]];
    voice = &sAudioBankTable->voices[sub2->firstSound];
    if (gDiag_D38 == 2) {
        col3 = 0x00FFFF00;
    } else {
        col3 = 0x0000FF00;
    }
    top = gDiag_D30 - 15;
    top = top > 0 ? top : 0;
    bot = top + 29;
    if (bot >= sub2->soundCount) {
        bot = sub2->soundCount - 1;
        top = (sub2->soundCount - 30 > 0) ? (bot - 29) : 0;
    }
    row = 0;
    for (i = 0; i < sub2->soundCount; i++) {
        if (row >= top && row <= bot) {
            sprintf(buf, "%-18s 0x%06x  %05.2Lf  ", &voice[i], voice[i].dur, ((snd2->slots[gDiag_D34] & 0x7FFF) << 16) | i);
            fn_800C008C((i == gDiag_D30) ? col3 : 0x00FFFFFF, 25, row + 5 - top, buf);
        }
        row++;
    }
    while (row < 30) {
        fn_800C008C(0x00FFFFFF, 25, row + 5, "                                     ");
        row++;
    }
}

extern f32 gDiag_D20;           /* info-screen ambient ramp */
extern f32 gDiag_D24;           /* info-screen anim clock */
extern void* gDiag_D1C;         /* last attached list */
extern s32 gDiag_F00;
extern s32 gGameBusy;
extern f32 gClockFrameStep;
extern s32 lbl_80344CF8;        /* menu count (latched from natreelists) */
extern s32 natreelists;
extern DiagMenu* whichatree[];  /* atree's per-menu pointer table, 0x8023D180 */
extern s32 atree_handles[];      /* per-menu texmod arg table */
extern u8 atree_scroll[];       /* atree's per-menu params, stride 16, 0x8023D000 */
extern void InitTexMods(DiagMenu* menu, s32 arg);
extern void DoTexMods(DiagMenu* menu);
extern void AtreeDelete(void* slot);
extern s32 AtreeInit(DiagList* list, void* slot, void* params, int a);
extern void MBNodeSetParent(u32 node, s32 parent);
extern s32 DoAnimateTreeFrame(void* slot, s32 sel, s32 frame, int mode);
extern void MBTreeSetAmbientAdd(u32 node, s32 amount, int a);
void pbDiagDrawMenuA(DiagList* list);
void pbDiagDrawMenuB(DiagMenu* menu);

/* wg->f30 object-view entry: 16-byte stride, view ptr at +4 (moved up from
 * its original position before pbDiagDrawTexture so pbDiagDrawInfo's
 * matching wg->f30 lookup can reuse the same GC-verified names/offsets). */
typedef struct ObjEnt {
    s32 a;
    struct DiagObjView* obj;
    s32 c;
    s32 d;
} ObjEnt;

typedef struct DiagObjGlobals {
    u8 _pad0[0x30];
    ObjEnt* entries;
} DiagObjGlobals;

/* MBObject.data.romobj sub-record for an OBJECT_NODE preview (t10 in
 * pbDiagDrawObject). No struct authority exists anywhere in the project for
 * this record - mb_objects.c itself (the TU that actually resolves
 * obj->data.romobj) only ever reads its own two fields via raw casts
 * (`*(f32*)((u8*)obj->data.romobj + 4)`, `*(u32*)((u8*)obj->data.romobj +
 * 8) & 1`, see mb_objects.c:186/198/240) rather than through a named type.
 * Field names below are deliberately non-semantic placeholders (matching
 * audio.c's own "_014"/"_018" convention for GC-verified-offset-but-
 * unconfirmed-meaning fields) - offsetof-purpose only, t10 itself stays a
 * raw u8* everywhere, never promoted to a typed pointer. */
typedef struct DiagObjPreview {
    u8  _pad0[4];
    f32 f004;     /* 0x004 (4): matches mb_objects.c's scale/distance field */
    u8  _pad008[24];
    s32 f020;     /* 0x020 (32) */
    s32 f024;     /* 0x024 (36) */
    s32 f028;     /* 0x028 (40) */
    u8* f02C;     /* 0x02C (44): pointer into obj->rows (selected-row cache) */
} DiagObjPreview;

/* buttons block view: color-bar HSV/RGB state at +368 (moved up from its
 * original position before pbDiagDrawColorBars so pbDiagDrawInfo's/
 * pbDiagDrawObject's matching f380/f384/f388 sites can reuse it). */
/* info/animation browser: menu columns, atree preview + anim clock */
s32 pbDiagDrawInfo(void)
{
    int x;
    DiagMenu* menu;
    DiagList* entry;
    s32 old;
    u32 w2;
    s32 v;
    int i;
    s32 stepped;
    u32 saved;
    void* tex;
    DiagObjView* obj;
    char buf[68];
    char buf16[84];

    x = 0;
    if (gDiag_FC == 0) {
        f32 z = 0.8f;
        MBSetAmbient(0, z);
        MBAddLight(0, 0, 1.0f);
        gDiag_D20 = 0.0f;
        gDiag_FC = MBOX_NewObject("AAANULLOBJ", gIdentityMatrix, 0, 0);
        gDiag_D8 = 1;
        lbl_80344CF8 = natreelists;
        gDiagMenuIdx = 1;
        gDiagListSel = 0;
        gDiag_D1C = 0;
        sDiagAtree.node = 0;
        sDiagStartPos[0] = sStartPos[0];
        sDiagStartPos[1] = sStartPos[1];
        sDiagStartPos[2] = sStartPos[2];
        sDiagPos[0] = sDiagStartPos[0];
        sDiagPos[1] = sDiagStartPos[1];
        sDiagPos[2] = sDiagStartPos[2];
        gDiag_D24 = -1.0f;
        for (i = 0; i < 256; i++) {
            sDiagClocks[i] = 0;
        }
    }
    if (gDiag_D00 == 0) {
        tex = MBOX_FindTexture_Err("AAAWHITE", 0, 1);
        gDiag_D00 = MBCreateBlit(gDiag_DEC, tex, 0, 0, 512, 384);
        mbBlitCvtCoord(gDiag_D00, -1.0f);
    }
    if (gDiag_D00 != 0) {
        MBBlitSetColor(gDiag_D00, sBlitColor[gDiag_D8]);
    }
    MBSetBGColor(sBgColor[gDiag_D8].r, sBgColor[gDiag_D8].g, sBgColor[gDiag_D8].b);
    old = gDiagMenuIdx;
    v = pbDiagCtrlInt(0, 0, old, 1, 0, lbl_80344CF8);
    gDiagMenuIdx = v;
    menu = whichatree[v];
    if (v != old && menu != 0) {
        gDiagListSel = sDiagListSels[v];
        if (atree_handles[v] >= 0 && menu->count != 0) {
            InitTexMods(menu, atree_handles[gDiagMenuIdx]);
        }
        gDiag_D24 = -1.0f;
        printf("ATREE %s\n", menu->rows[gDiagMenuList[gDiagMenuIdx]].name);
        gDiag_D0C = 0;
    }
    if (menu == 0 || menu->count == 0) {
        gDiagMenuList[gDiagMenuIdx] = 0;
        entry = 0;
    } else {
        if (menu->rows != 0) {
            s32 n = gDiagMenuList[gDiagMenuIdx];
            s32 sel = gDiagListSel;
            DiagList* list = (DiagList*)((u8*)menu + menu->rows[n].offset);
            entry = list;
            gDiagListSel = pbDiagCtrlInt(1, 0, sel, 1, 0, list->count);
        } else {
            gDiagListSel = 0;
            entry = 0;
        }
        v = gDiagListSel;
        if (v != sDiagListSels[gDiagMenuIdx]) {
            sDiagListSels[gDiagMenuIdx] = v;
            gDiag_D24 = sDiagClocks[v];
        }
    }
    if (menu != 0 && entry != 0) {
        stepped = 0;
        if (sPadRepeat[0] & 0x01000000) {
            if (++gDiagMenuList[gDiagMenuIdx] >= menu->count) {
                gDiagMenuList[gDiagMenuIdx] = 0;
            }
            stepped = 1;
        }
        if (sPadRepeat[0] & 0x04000000) {
            if (--gDiagMenuList[gDiagMenuIdx] < 0) {
                gDiagMenuList[gDiagMenuIdx] = menu->count - 1;
            }
            stepped = 1;
        }
        if (stepped != 0) {
            int n = gDiagMenuList[gDiagMenuIdx];
            DiagList* list = (DiagList*)((u8*)menu + menu->rows[n].offset);
            entry = list;
            if (gDiagListSel >= list->count) {
                gDiagListSel = 0;
                sDiagListSels[gDiagMenuIdx] = 0;
                gDiag_D24 = sDiagClocks[0];
            }
        }
    }
    if (sDiagAtree.node == 0 || (void*)entry != gDiag_D1C) {
        if (sDiagAtree.node != 0) {
            AtreeDelete(&sDiagAtree);
        }
        if (entry != 0) {
            s32 kept = gDiag_F00;
            if (gControllerButtons & 1) {
                sDiagAtree.node = (void**)AtreeInit(entry, &sDiagAtree, 0, 0);
            } else {
                sDiagAtree.node = (void**)AtreeInit(entry, &sDiagAtree, atree_scroll + gDiagMenuIdx * 16, 0);
            }
            if (gDiag_F00 != 0) {
                gDiag_F00 = kept;
            }
            MBNodeSetParent((u32)*sDiagAtree.node, gDiag_FC);
        } else {
            sDiagAtree.node = 0;
        }
        gDiag_D1C = entry;
        gDiag_D24 = -1.0f;
    }
    if (entry != 0) {
        if (gGameBusy == 0) {
            s16 spd = sDiagAtree.rows[gDiagListSel].spd;
            if (spd > 0) {
                gDiag_D24 += 30.0 / spd * (30.0 * gClockFrameStep);
            } else {
                gDiag_D24 += 30.0 * gClockFrameStep;
            }
            if (gDiag_D24 < 0.0) {
                gDiag_D24 = 0.0f;
            }
        }
        sDiagAtree.dirty = 1;
        if (gDiag_D24 >= sDiagAtree.frameCount) {
            gDiag_D24 = 0.0f;
        }
        if (gDiag_D24 >= 0.0) {
            DoAnimateTreeFrame(&sDiagAtree, gDiagListSel, (s32)gDiag_D24, 2);
        }
        MBTreeSetAmbientAdd((u32)*sDiagAtree.node, (s32)(255.0 * gDiag_D20), 1);
        if (menu != 0) {
            DoTexMods(menu);
        }
    }
    sDiagClocks[gDiagListSel] = (s32)gDiag_D24;
    pbDiagDrawColorBars();
    CreatePYRMatrix(gDiag_FC, sDiagPyr);
    ((MBObject*)gDiag_FC)->mat[3][0] = sDiagPos[0];
    ((MBObject*)gDiag_FC)->mat[3][1] = sDiagPos[1];
    ((MBObject*)gDiag_FC)->mat[3][2] = sDiagPos[2];
    w2 = sPadRepeat[0];
    if (w2 & 0x00400000) {
        gDiag_D20 += 0.05;
    }
    if (w2 & 0x00800000) {
        gDiag_D20 -= 0.05;
    }
    if (gControllerButtons & 1) {
        MBTreeSetAltTex(gDiag_FC, -2, gDiagWhiteObj, 1);
        gDiag_D4 = 1;
    } else if (gDiag_D4 != 0) {
        MBTreeSetAltTex(gDiag_FC, -1, 0, 1);
        gDiag_D4 = 0;
    }
    for (i = 0; i < lbl_80344CF8; i++) {
        sprintf(buf, "%d ", i);
        fn_800C008C((i == gDiagMenuIdx) ? 0x00FFFF00 : 0x00FFFFFF, x, 2, buf);
        x += 3;
    }
    saved = fn_800C02F4(0x00FFFFFF);
    if (entry != 0) {
        obj = ((DiagObjGlobals*)gWinGlobals)->entries[gDiag_F4].obj;
        if (*(s8*)obj->name != 0) {
            fn_800C008C(0x00FFFF00, 61 - strlen(obj->name), 3, obj->name);
        }
    }
    sprintf(buf16, "FRAME: %02.1Lf MAX: %02d RATE:%02d  ", sDiagAtree.animT, sDiagAtree.frameCount - 1,
            (entry != 0) ? entry->rows[gDiagListSel].spd : 0);
    fn_800C01C0(2, 43, buf16);
    sprintf(buf16, "POS: %.2Lf %.2Lf %.2Lf  PYR: %.2Lf %.2Lf %.2Lf   ", sDiagPos[0], sDiagPos[1], sDiagPos[2],
            sDiagPyr[0], sDiagPyr[1], sDiagPyr[2]);
    fn_800C01C0(2, 44, buf16);
    fn_800C02F4(saved);
    if (menu != 0) {
        pbDiagDrawMenuB(menu);
    }
    if (entry != 0) {
        pbDiagDrawMenuA(entry);
    }
    if (buttons[0] & 0x08000000) {
        MBTreeInit();
        gDiag_FC = 0;
        gDiag_D00 = 0;
        return 1;
    }
    return 0;
}

void pbDiagDrawMenuA(DiagList* list) {
    int off;
    int colorBase;
    int i;
    int line;
    int start;
    int end;
    int count = list->count;

    line = 3;
    if (count < 38) {
        end = count;
        start = 0;
    } else {
        end = gDiagListSel + 19;
        if (end < 38) {
            end = 38;
        }
        if (end >= count) {
            end = count;
        }
        start = end - 38;
    }
    off = (i = start) * 48;
    colorBase = 0x01000000;
    for (; i < end;) {
        if (i == gDiagListSel) {
            fn_800C008C(colorBase - 0x100, 18, line, (char*)list->rows + off);
        } else {
            fn_800C008C(colorBase - 1, 18, line, (char*)list->rows + off);
        }
        line++;
        i++;
        off += 48;
    }
}

void pbDiagDrawMenuB(DiagMenu* menu) {
    int line;
    int i;
    int end;
    u8 _spare[8];
    int count = menu->count;

    line = 3;
    {
        int start;
        if (count < 38) {
            end = count;
            start = 0;
        } else {
            end = gDiagMenuList[gDiagMenuIdx] + 19;
            if (end < 38) {
                end = 38;
            }
            if (end >= count) {
                end = count;
            }
            start = end - 38;
        }
        if (menu == 0) {
            return;
        }
        if (menu->rows == 0) {
            return;
        }
        i = start;
    }
    while (i < end) {
        if (i == gDiagMenuList[gDiagMenuIdx]) {
            fn_800C008C(0x00FFFF00, 1, line, menu->rows[i].name);
            strlen(menu->rows[i].name);
        } else {
            fn_800C008C(0x00FFFFFF, 1, line, menu->rows[i].name);
        }
        line++;
        i++;
    }
}

/* wg->f30 starts with a count word, followed by 16-byte model-info rows.
 * pbDiagDrawTexture reads the header at table + 4 + index*16 and tests
 * unready at table + 16 + index*16; pb_winglobals' fn_800C1004 independently
 * uses both accesses. These agree with Xbox PBMODELINFO.header/unready,
 * not with an entry starting at the count word. The two size fields are
 * outside this diagnostic view's accesses and remain opaque here. */
typedef struct DiagModelInfo {
    struct DiagTexBank* header; /* 0x00: MODELHEADER texture-browser view */
    u8 _pad04[8];
    s32 unready;               /* 0x0C: zero means the model is ready */
} DiagModelInfo;

/* one 16-byte texdef record (DiagTexBank.defs[]); flags@2 confirmed by two
 * consumers in pbDiagDrawTexture sharing the identical offset/size (a
 * "locked" bit cleared on the outgoing highlight and set on the incoming
 * one, both through this same field). */
typedef struct DiagTexDef {
    u8  _pad0[2];
    u16 flags;      /* 0x02 */
    u8  _pad4[12];
} DiagTexDef;         /* 0x10 (16) */

/* texture bank view: name at +0x20, slot count at +0x48, defs at +0x58 */
typedef struct DiagTexBank {
    u8   _pad00[32];
    char name[40];          /* 0x20 */
    u32  nslots;            /* 0x48 */
    u8   _pad4C[12];
    DiagTexDef* defs;              /* 0x58: 16-byte texdef records */
} DiagTexBank;

extern s32 gDiag_F4;            /* declared above */
extern void* MBOX_GetTexDef(u32 id);

extern s32 gDiag_D10;           /* texture-screen mode (0..3) */
extern DiagTexDef* gDiag_D14;           /* highlighted texdef ptr */
extern s32 gDiag_DE8;
extern void fn_800C7864(int a);
extern void mbBlitUpdateEntry(u32 blit, int idx, u32 flags);
extern void MBRemoveBlit(u32 blit);
extern void mbInitBlitEntry(u32 blit, u32 id, int a);
extern void mbBlitCalcRect(u32 blit, s32* x, s32* y, int a);
extern void mbBlitCalcWidth(u32 blit, s32 x, s32 y, f32 v);
struct MBBLIT;
extern s32 mbBlitStub343C(struct MBBLIT* blit);
void pbDiagDrawTexLabel(DiagTexBank* tb, int bank);

/* texture-browser screen: backdrop blit, 6-tile grid or single zoom blit,
 * per-bank texture cursor, tile refresh + highlight toggling */
s32 pbDiagDrawTexture(void)
{
    char buf[60];
    WinGlobals* wg;
    int x;
    DiagTexDef* texdef;
    DiagTexBank* tb;
    int i;
    u32 color;
    s16 tw;
    s16 th;
    u32 w;
    s32 model;
    s32 old;
    u32 saved;
    void* tex;
    char unused[56];        /* not used by the code that is left */
    s32 rectX;
    s32 rectY;
    u32 yellow = 0x00FFFF00;
    u32 white = 0x00FFFFFF;

    wg = gWinGlobals;
    x = 0;
    texdef = 0;
    if (gDiag_D00 == 0) {
        tex = MBOX_FindTexture_Err("AAAWHITE", 0, 1);
        gDiag_D00 = MBCreateBlit(gDiag_DEC, tex, 0, 0, 512, 384);
        mbBlitCvtCoord(gDiag_D00, -1.0f);
    }
    if (gDiag_D00 != 0) {
        color = sBlitColor[gDiag_D8];
        MBBlitSetColor(gDiag_D00, color);
    }
    if (gDiag_D14 != 0) {
        gDiag_D14->flags &= ~2;
    }
    if (gDiag_D10 >= 2) {
        if (sDiagBlits[0] == 0) {
            fn_800C7864(0);
            for (i = 0; i < 6; i++) {
                tw = sTileSize[i][0];
                th = sTileSize[i][1];
                sDiagBlits[i] = MBCreateBlit(gDiag_DE8, 0, sTilePos[i][0][0], sTilePos[i][0][1], tw, th);
                mbBlitUpdateEntry(sDiagBlits[i], -1, 0x01000200);
            }
        }
        if (gDiag_D04 != 0) {
            MBRemoveBlit(gDiag_D04);
            gDiag_D04 = 0;
        }
    } else {
        if (gDiag_D04 == 0) {
            gDiag_D04 = MBCreateBlit(gDiag_DE8, 0, 256, 64, -2, -2);
            mbBlitUpdateEntry(gDiag_D04, -1, 0x01000000);
            gDiag_D8 = 0;
        }
        if (sDiagBlits[0] != 0) {
            for (i = 0; i < 6; i++) {
                MBRemoveBlit(sDiagBlits[i]);
            }
            sDiagBlits[0] = 0;
        }
    }
    MBSetBGColor(sBgColor[gDiag_D8].r, sBgColor[gDiag_D8].g, sBgColor[gDiag_D8].b);
    old = gDiag_F0;
    model = pbDiagCtrlInt(0, 0, gDiag_F4, 1, 0, old);
    gDiag_F4 = model;
    tb = ((DiagModelInfo*)(wg->f30 + 1))[model].header;
    old = gDiagBtns_F8[model];
    if (((DiagModelInfo*)(wg->f30 + 1))[model].unready == 0) {
        gDiagBtns_F8[gDiag_F4] = pbDiagCtrlInt(1, 0, old, 1, 0, tb->nslots);
        gDiagBtns_F8[gDiag_F4] = pbDiagCtrlInt(4, 0, gDiagBtns_F8[gDiag_F4], 10, 0, tb->nslots);
        if (old != gDiagBtns_F8[gDiag_F4]) {
            printf("TEX %s\n", MBOX_GetTexDef((u16)gDiagBtns_F8[gDiag_F4] | (gDiag_F4 << 16)));
            gDiag_D0C = 0;
        }
        if (gDiag_D10 >= 2) {
            for (i = 0; i < 6; i++) {
                mbInitBlitEntry(sDiagBlits[i], (u16)gDiagBtns_F8[gDiag_F4] | (gDiag_F4 << 16), 0);
            }
        } else if (gDiag_D04 != 0) {
            mbInitBlitEntry(gDiag_D04, (u16)gDiagBtns_F8[gDiag_F4] | (gDiag_F4 << 16), 0);
        }
    }
    for (i = 0; i < gDiag_F0; i++) {
        sprintf(buf, "M%d ", i);
        fn_800C008C((i == gDiag_F4) ? yellow : white, x, 2, buf);
        x += 4;
    }
    if (*(s8*)tb->name != 0) {
        fn_800C008C(0x00FFFF00, 61 - strlen(tb->name), 3, tb->name);
    }
    if (((DiagModelInfo*)(wg->f30 + 1))[gDiag_F4].unready == 0) {
        pbDiagDrawTexLabel(tb, gDiag_F4);
        saved = fn_800C02F4(0x00FFFFFF);
        if (tb->nslots != 0) {
            texdef = &tb->defs[gDiagBtns_F8[gDiag_F4]];
        } else {
            texdef = 0;
        }
        if (texdef != 0 && gDiag_D14 != 0) {
            fn_800C02F4(0x00FF0000);
            fn_800C01C0(30, 43, "VIEWING ALHA CHANNEL");
        }
        fn_800C02F4(saved);
    }
    if (gDiag_D04 != 0) {
        mbBlitCalcRect(gDiag_D04, &rectX, &rectY, 0);
        w = buttons[1];
        if (w & 3) {
            rectX--;
        }
        if (w & 0xC) {
            rectX++;
        }
        if (w & 0x30) {
            rectY++;
        }
        if (w & 0xC0) {
            rectY--;
        }
        mbBlitCalcWidth(gDiag_D04, rectX, rectY, -1.0f);
    }
    if (buttons[0] & 0x01000000) {
        if (gDiag_D10 == 1) {
            gDiag_D10 = 2;
        } else if (gDiag_D10 == 3) {
            gDiag_D10 = 0;
        }
    } else {
        if (gDiag_D10 == 0) {
            gDiag_D10 = 1;
        } else if (gDiag_D10 == 2) {
            gDiag_D10 = 3;
        }
    }
    if (sPadPressed[1] & 0x04000000) {
        if (gDiag_D04 != 0) {
            /* This legacy integer handle represents the blit read by the
             * getter; the retail call passes it in r3 after the null test. */
            mbBlitUpdateEntry(gDiag_D04, -1,
                mbBlitStub343C((struct MBBLIT*)gDiag_D04) ^ 256);
        }
    }
    if (sPadPressed[1] & 0x02000000) {
        if (gDiag_D14 != 0) {
            gDiag_D14 = 0;
        } else {
            gDiag_D14 = texdef;
        }
    }
    if (buttons[0] & 0x08000000) {
        MBTreeInit();
        gDiag_D04 = 0;
        gDiag_D00 = 0;
        sDiagBlits[8] = 0;
        sDiagBlits[0] = 0;
        gDiag_D14 = 0;
        return 1;
    }
    if (gDiag_D14 != 0) {
        gDiag_D14 = texdef;
        texdef->flags |= 2;
    }
    return 0;
}

/* one label row per texture slot of bank `bank`, windowed like MenuA */
void pbDiagDrawTexLabel(DiagTexBank* tb, int bank)
{
    int line;
    u32 color;
    u32 hi;
    int i;
    int start;
    int end;
    register u32 count;
    u32 id;
    void* def;
    u8 _spare[8];


    line = 3;
    if ((count = tb->nslots) < 38) {
        end = count;
        start = 0;
    } else {
        end = gDiagBtns_F8[gDiag_F4] + 19;
        if (end < 38) {
            end = 38;
        }
        if ((u32)end >= count) {
            end = count;
        }
        start = end - 38;
    }
    hi = bank << 16;
    for (i = start; i < (s32)end; i++) {
        id = (u16)i | hi;
        if (i == gDiagBtns_F8[gDiag_F4]) {
            color = 0x00FFFF00;
        } else {
            color = 0x00FFFFFF;
        }
        def = MBOX_GetTexDef(id);
        fn_800C008C(color, 1, line, "%04d %s", i, def);
        line++;
    }
}



/* The texts for the texture formats stand in the original between the texts of
 * the texture screen and those of the object screen, but nothing in the game
 * refers to them: their function was thrown away by the linker. Name, order of
 * the cases and form are ours. */
char* pbDiagTexFormatName(int format)
{
    switch (format) {
    case 0:
        return "ABGR_1555";
    case 1:
        return "_BGR__555";
    case 2:
        return "ABGR_8888";
    case 3:
        return "_BGR__888";
    case 4:
        return "IDX_4_ABGR_1555";
    case 5:
        return "IDX_4__BGR__555";
    case 6:
        return "IDX_4_ABGR_8888";
    case 7:
        return "IDX_4__BGR__888";
    case 8:
        return "IDX_8_ABGR_1555";
    case 9:
        return "IDX_8__BGR__555";
    case 10:
        return "IDX_8_ABGR_8888";
    case 11:
        return "IDX_8__BGR__888";
    case 12:
        return "IDX_8_A_8";
    case 13:
        return "IDX_8_I_8";
    case 14:
        return "IDX_4_A_4";
    case 15:
        return "IDX_4_I_4";
    default:
        return "<UNKNOWN>";
    }
}

/* object-browser screen: spawn/manage the preview object, columns, HSV */
/* the lines of text on the object screen (a helper of its own: our conclusion) */
static inline void DiagDrawObjectInfo(DiagObjView* obj)
{
    u32 saved;
    s32 idx;
    DiagObjPreview* t10;

    saved = fn_800C02F4(0x00FFFFFF);
    if (*(s8*)obj->name != 0) {
        fn_800C008C(0x00FFFF00, 57 - strlen(obj->name), 3, "%s M%d", obj->name, gDiag_F4);
    }
    t10 = *(DiagObjPreview**)&((MBObject*)gDiag_FC)->data;
    if (t10->f02C != 0) {
        idx = (DiagRow*)t10->f02C - obj->rows;
    } else {
        idx = -1;
    }
    fn_800C01C0(2, 43, "RAD:%6.2f VERTS:%-3d TRIS:%-3d OBJ:%-3d DEF:%-3d IDnum:%-4d", t10->f004, t10->f020, t10->f024,
                (u16)((MBObject*)gDiag_FC)->index, idx, t10->f028);
    fn_800C01C0(2, 44, "POS:%7.2f %7.2f %7.2f  PYR:%7.2f %7.2f %7.2f", sDiagPos[0], sDiagPos[1], sDiagPos[2],
                sDiagPyr[0], sDiagPyr[1], sDiagPyr[2]);
    fn_800C02F4(saved);
    pbDiagDrawStrRow((DiagStrRows*)obj);
}

s32 pbDiagDrawObject(void)
{
    char buf[64];
    DiagObjGlobals* wg;
    int x;
    DiagObjView* obj;
    int i;
    u32 yellow = 0x00FFFF00;
    s32 count;
    s32 model;
    s32 old;
    u8* fnd;
    void* tex;

    x = 0;
    wg = (DiagObjGlobals*)gWinGlobals;
    if (gDiag_FC == 0) {
        f32 z = 0.8f;
        MBSetAmbient(0, z);
        MBAddLight(0, 0, 1.0f);
        MBWindowViewport(0.0f, 0.0f, 0.0f, 0.0f);
        gDiag_FC = MBOX_NewObject("AAANULLOBJ", gIdentityMatrix, 0, 0);
        gDiag_D8 = 1;
        gDiag_D0C = 0;
        tex = MBOX_FindTexture_Err("AAAWHITE", 0, 1);
        gDiag_D00 = MBCreateBlit(gDiag_DEC, tex, 0, 0, 512, 384);
        mbBlitCvtCoord(gDiag_D00, -1.0f);
    }
    MBSetBGColor(sBgColor[gDiag_D8].r, sBgColor[gDiag_D8].g, sBgColor[gDiag_D8].b);
    if (gDiag_D00 != 0) {
        MBBlitSetColor(gDiag_D00, sBlitColor[gDiag_D8]);
    }
    count = gDiag_F0;
    model = pbDiagCtrlInt(0, 0, gDiag_F4, 1, 0, count);
    gDiag_F4 = model;
    obj = wg->entries[model].obj;
    old = gDiagBtns_B8[model];
    gDiagBtns_B8[gDiag_F4] = pbDiagCtrlInt(1, 0, gDiagBtns_B8[gDiag_F4], 1, 0, obj->count);
    gDiagBtns_B8[gDiag_F4] = pbDiagCtrlInt(4, 0, gDiagBtns_B8[gDiag_F4], 10, 0, obj->count);
    if (old != gDiagBtns_B8[gDiag_F4]) {
        printf("OBJ %s\n", &obj->rows[gDiagBtns_B8[gDiag_F4]]);
        gDiag_D0C = 0;
    }
    fnd = MBOX_ReallyFindObject(&obj->rows[gDiagBtns_B8[gDiag_F4]], gDiag_F4, gDiag_F4, 1) + gDiag_D0C;
    if (gDiag_F4 != gDiag_E6C || gDiag_E70 != gDiagBtns_B8[gDiag_F4]) {
        gDiag_E6C = gDiag_F4;
        gDiag_E70 = gDiagBtns_B8[gDiag_F4];
    }
    MBSetObject(gDiag_FC, fnd);
    if (gControllerButtons & 1) {
        MBTreeSetAltTex(gDiag_FC, -2, gDiagWhiteObj, 1);
        gDiag_D4 = 1;
    } else if (gDiag_D4 != 0) {
        MBTreeSetAltTex(gDiag_FC, -1, 0, 1);
        gDiag_D4 = 0;
    }
    if (sPadRepeat[0] & 0x01000000) {
        if (++gDiag_D0C > obj->rows[gDiagBtns_B8[gDiag_F4]].val) {
            gDiag_D0C = 0;
        }
    }
    pbDiagDrawColorBars();
    CreatePYRMatrix(gDiag_FC, sDiagPyr);
    ((MBObject*)gDiag_FC)->mat[3][0] = sDiagPos[0];
    ((MBObject*)gDiag_FC)->mat[3][1] = sDiagPos[1];
    ((MBObject*)gDiag_FC)->mat[3][2] = sDiagPos[2];
    for (i = 0; i < gDiag_F0; i++) {
        sprintf(buf, "M%d ", i);
        fn_800C008C((i == gDiag_F4) ? yellow : 0x00FFFFFF, x, 2, buf);
        x += 4;
    }
    DiagDrawObjectInfo(obj);
    if (buttons[0] & 0x08000000) {
        MBTreeInit();
        gDiag_FC = 0;
        gDiag_D00 = 0;
        return 1;
    }
    return 0;
}


/* animate/adjust the diag color-bar HSV values from pad input */
#define WRAP(a) ((a) > 3.141592654 ? (a) - 6.283185308 : (a) <= (-3.141592654) ? 6.283185308 + (a) : (a))
void pbDiagDrawColorBars(void)
{
    f32 spd;

    if (lbl_80240FC0[1] != 0) {
        gDiag_E68 += 0.05;
    } else {
        gDiag_E68 = 1.0f;
    }
    if (sPadPressed[1] & 0x40000) {
        sDiagPyr[0] = 0.0f;
        sDiagPyr[1] = 0.0f;
        sDiagPyr[2] = 0.0f;
        sDiagPos[0] = sStartPos[0];
        sDiagPos[1] = sStartPos[1];
        sDiagPos[2] = sStartPos[2];
    } else {
        spd = 0.017453292522222223 * gDiag_E68;
        if (spd > 0.17453292522222225) {
            spd = 0.17453292f;
        }
        sDiagPyr[0] = pbDiagCtrlFloat(1, 1, sDiagPyr[0], -spd, (-6.2831855f), 6.2831855f);
        sDiagPyr[0] = WRAP(sDiagPyr[0]);
        sDiagPyr[1] = pbDiagCtrlFloat(0, 1, sDiagPyr[1], spd, (-6.2831855f), 6.2831855f);
        sDiagPyr[1] = WRAP(sDiagPyr[1]);
        sDiagPos[0] = pbDiagCtrlFloat(3, 1, sDiagPos[0], (-0.1) * gDiag_E68, (-1e+04f), 1e+04f);
        sDiagPos[1] = pbDiagCtrlFloat(4, 1, sDiagPos[1], 0.1 * gDiag_E68, (-1e+04f), 1e+04f);
        sDiagPos[2] = pbDiagCtrlFloat(2, 1, sDiagPos[2], 0.1 * gDiag_E68, (-1e+04f), 1e+04f);
    }
}



extern s32 gDiag_D0C;

/* windowed 24-byte string rows; selected row also prints its s16 value */
void pbDiagDrawStrRow(DiagStrRows* p)
{
    int i;
    int line;
    int end;
    int start;
    u32 count;
    int len;

    line = 3;
    if ((count = p->count) < 38) {
        end = count;
        start = 0;
    } else {
        end = gDiagBtns_B8[gDiag_F4] + 19;
        if (end < 38) {
            end = 38;
        }
        if ((u32)end >= count) {
            end = count;
        }
        start = end - 38;
    }
    for (i = start; i < end; i++) {
        if (i == gDiagBtns_B8[gDiag_F4]) {
            fn_800C008C(0x00FFFF00, 1, line, ((DiagRow*)p->strs)[i].name);
            len = strlen(((DiagRow*)p->strs)[i].name) + 3;
            if (((DiagRow*)p->strs)[i].val > 0) {
                fn_800C008C(0x00FFFF00, len, line, "%3d  ", gDiag_D0C);
            }
        } else {
            fn_800C008C(0x00FFFFFF, 1, line, ((DiagRow*)p->strs)[i].name);
        }
        line++;
    }
}



extern u32 lbl_80240FB0[4];
extern u32 lbl_80240FA0[4];

/* top-level diag menu: latch pads, draw/step the 5 entries, dispatch the
 * active entry's handler */
/* the five entries of the top menu (a helper of its own: our conclusion) */
static inline void DiagDrawMenuItems(void)
{
    int i;
    int x;
    u32 color;
    u32 count = sizeof(sDiagMenu) / sizeof(sDiagMenu[0]);

    x = 0;
    for (i = 0; i < count; i++) {
        if (i == gDiag_DC) {
            color = 0x00FFFF00;
        } else {
            color = 0x00FFFFFF;
        }
        fn_800C008C(color, x, 2, sDiagMenu[i].name);
        x += 8;
    }
}

s32 pbDiagDrawMenu(void)
{
    int i;
    s32 old;
    s32 ret;

    fn_800C0310();
    if (gDiagRepeatDelay > 0) {
        gDiagRepeatDelay--;
        gDiagRepeatRate = 2;
    } else {
        gDiagRepeatDelay = 0;
        gDiagRepeatRate = 8;
    }
    for (i = 0; i < 4; i++) {
        buttons[i] = lbl_80240FC0[i];
        sPadPressed[i] = lbl_80240FB0[i];
        sPadRepeat[i] = lbl_80240FA0[i];
    }
    if (gDiag_E0 < 0) {
        MBSetBGColor(0, 0, 0);
        old = gDiag_DC;
        ret = pbDiagCtrlInt(0, 0, old, 1, 0, 5);
        gDiag_DC = ret;
        if (ret != old) {
            printf("MenuSelect = %s\n", sDiagMenu[gDiag_DC].name);
        }
        DiagDrawMenuItems();
        if (gDiagRepeatDelay == 0 && (sPadPressed[0] & 0x02000000)) {
            gDiag_E0 = gDiag_DC;
            printf("MenuActive = %s\n", sDiagMenu[gDiag_E0].name);
        }
    } else {
        ret = sDiagMenu[gDiag_E0].fn();
        if (ret == 1) {
            gDiag_E0 = -1;
            printf("MenuActive = TOP\n");
        } else if (ret == 2) {
            return 2;
        }
        gDiag_E4 = gDiag_E0;
        if (sPadPressed[0] & 0x00100000) {
            if ((u32)++gDiag_D8 >= 9) {
                gDiag_D8 = 0;
            }
        }
    }
    return 0;
}

void pbInitDiag(int mode) {
    AudioStopSelect();
    AudioSelectReset();
    fn_800C0310();
    MBTreeInit();
    DebugCamInit();
    sDiagPyr[0] = 0.0f;
    sDiagPyr[1] = 0.0f;
    sDiagPyr[2] = 0.0f;
    sDiagPos[0] = sStartPos[0];
    sDiagPos[1] = sStartPos[1];
    sDiagPos[2] = sStartPos[2];
    gDiag_DC = 0;
    gDiag_E0 = mode;
    gDiag_E4 = -2;
    gDiagWhiteObj = MBOX_FindTexture("aaawhite", 0);
    gDiag_D4 = 0;
    pbResetDiag();
}

void pbResetDiag(void) {
    int i;

    gDiag_F0 = *gWinGlobals->f30;
    gDiag_F4 = 0;
    for (i = 0; i < 16; i++) {
        gDiagBtns_B8[i] = 0;
        gDiagBtns_F8[i] = 0;
        gDiagMenuList[i] = 0;
    }
    for (i = 0; i < 24; i++) {
        gDiagMenuList[i] = 0;
        sDiagListSels[i] = 0;
    }
    gDiag_FC = 0;
    gDiag_D08 = 0;
    gDiagRepeatDelay = 15;
    gDiagRepeatRate = 8;
    gDiag_D04 = 0;
    gDiag_D00 = 0;
    sDiagBlits[0] = 0;
    sDiagBlits[8] = 0;
    gDiag_D8 = 0;
}

f32 pbDiagCtrlFloat(s32 axis, s32 pad, f32 val, f32 inc, f32 min, f32 max) {
    u32 up;
    u32 down;

    if (gDiagRepeatDelay != 0) {
        return val;
    }
    if (gDiagTurbo) {
        if (buttons[pad] & 0x00100000) {
            inc *= 5.0f;
        }
    }
    switch (axis) {
    case 0:
    default:
        up = 3;
        down = 12;
        break;
    case 1:
        up = 0x30;
        down = 0xC0;
        break;
    case 2:
        up = 0x08000000;
        down = 0x02000000;
        break;
    case 3:
        up = 0x04000000;
        down = 0x01000000;
        break;
    case 4:
        up = 0x00400000;
        down = 0x00800000;
        break;
    }
    if (buttons[pad] & up) {
        val += inc;
        gDiagRepeatDelay = gDiagRepeatRate;
        if (val > max) {
            val = min;
        }
    }
    if (buttons[pad] & down) {
        val -= inc;
        gDiagRepeatDelay = gDiagRepeatRate;
        if (val < min) {
            val = max;
        }
    }
    return val;
}

s32 pbDiagCtrlInt(s32 axis, s32 pad, s32 val, s32 inc, s32 min, s32 max) {
    u32 up;
    u32 down;

    if (gDiagRepeatDelay != 0) {
        return val;
    }
    if (gDiagTurbo) {
        if (buttons[pad] & 0x00100000) {
            inc *= 5;
        }
    }
    switch (axis) {
    case 0:
    default:
        up = 3;
        down = 12;
        break;
    case 1:
        up = 0x30;
        down = 0xC0;
        break;
    case 2:
        up = 0x08000000;
        down = 0x02000000;
        break;
    case 3:
        up = 0x04000000;
        down = 0x01000000;
        break;
    case 4:
        up = 0x00400000;
        down = 0x00800000;
        break;
    }
    if (buttons[pad] & down) {
        val += inc;
        gDiagRepeatDelay = gDiagRepeatRate;
        if (val >= max) {
            val = min;
        }
    }
    if (buttons[pad] & up) {
        val -= inc;
        gDiagRepeatDelay = gDiagRepeatRate;
        if (val < min) {
            val = max - 1;
        }
    }
    return val;
}
