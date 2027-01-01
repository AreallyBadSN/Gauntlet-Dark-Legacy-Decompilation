/* Aux screens (GCN AUXSCREEN.OBJ, 0x80019090-0x8001A960): the map between the
 * levels, captions, the movies inside the game and the good wizard.
 *
 * Function names are the real ones from the Xbox build's AUXSCREEN.OBJ
 * (shell3D.pdb), also clear_map_blits, which the GameCube build only expands in
 * init_mapscreen. So are tbuf, mapblit, mapblit2, map_dash_blit, textbuf,
 * tempbuf, rune_stone_atree and the WizDelay values. They lie in memory in the
 * order of the Xbox list.
 *
 * The file is built with deferred inlining, so MWCC emits the functions in the
 * reverse of the order below.
 *
 * Made up: MapOffset and MapDash (the stack frames of init_mapscreen and
 * do_mapscreen show a helper there), good_wiz, good_wiz_atree and the locals.
 * The arrays called unused only hold places in the stack frame. What the
 * original had there is not known. */

#include "types.h"
#include "game/atree.h"
#include "game/enemy.h"
#include "game/gamemode.h"
#include "game/leveldata.h"
#include "game/mbnode.h"
#include "game/mbobject.h"
#include "game/player.h"

/* Same record as in world/gauntworld.c. */
struct map_data {
    f32 offset[2];
    f32 dash[8][2];
};

/* ---- owned by other files ---- */
extern Player gPlayers[4];
extern f32 gBossPos[3];
extern f32 gIdentityMatrix[];
extern s32 lbl_80118250[][2];
extern s32 gGameBusy;
extern s32 gFrameTicks;
extern s32 gClockStepTicks;
extern f32 sMusicFadeBase;
extern f32 gClockFrameStep;
extern s32 sMusicTrackHi;
extern void* lbl_80344BD4;
extern s32 lbl_80344BEC;
extern void* sItemFile1Buf;
extern s32 lbl_803449A4;
extern s64 gControllerButtons;
extern s32 lbl_8034481C;
extern s32 sLastWorldLevel;
extern s32 gGameMode;
extern level_data* gCurLevel;
extern s32 gLanguageId;
extern s32 gBossType;
extern s32 good_wiz_enabled;
extern s32 good_wiz_exit_timer;

extern s32 GetBossBeatFlag(s32 p);
extern s32 GetBossNumRunes(s32 p);
extern void* AtreeMatch(void* header, char* name, s32 report);
extern anode* AtreeInit(void* header, atree* tree, s32 flags, s32 size);
extern mbnode* MBNewNode(void* parent, f32* matrix, s32 type);
extern void MBNodeSetParent(void* node, void* parent);
extern void CopyMat4(void* src, void* dst);
extern void add_target(void* obj);
extern void MBTreeSetAlpha(void* node, s32 alpha, s32 recurse);
extern void AnimateATree(atree* tree, s32 sequence, s32 last);
extern void AudioGoodWizard(s32 boss, s32 speech);
extern s32 fn_800629B0(void);
extern s32 sndFxUpdate(s32 frames);
extern void SetSkinFX(void* fx, s32 base, s32 frames, s32 loops, f32 rate);
extern void PlayVQMovie(char* name);
extern void AudioStopSelect(void);
extern void AudioSelectReset(void);
extern void MBOX_ResetUnlockedModels(s32 a);
extern s32 active_player_edge(u32 mask);
extern void MBRemoveBlit(void* blit);
extern void del_player_blits(s32 i);
extern f32 atan2(f32 y, f32 x);
extern void CreatePYRMatrix(void* matrix, f32* angles);
extern void UpdateObjWorldMat(OBJGRP* group);
extern char* GetScrollText(s32 list, s32 msg, s32 idx, s32* font);
extern f32 GetScrollScale(s32 list, s32 msg, s32 idx);
extern s32 ScrollTextNum(s32 list, s32 msg);
extern void AudioEnterNextStage(void);
extern s32 fn_80055F68(s32 a, s32 b);
extern s32 AudioSysUpdate(s32 a);
extern void AudioRegisterNameBanks(void* name, s32 flag);
extern s32 sprintf(char* buf, const char* fmt, ...);
extern s32 MBOX_FindTexture_Sub(char* name, s32* out, s32 lo, s32 hi, s32 flag);
extern void AudioMapDot(void);
extern MBBlit* MBCreateBlit(void* node, s32 tex, s32 x, s32 y, s32 w, s32 h);
extern void mbBlitCvtCoord(MBBlit* blit, f32 z);
extern void MBBlitSetAlpha(MBBlit* blit, s32 alpha);
extern void DrawGlowText(f32 z, s32 x, s32 y, char* s);
extern void mbBlitInit3414(MBBlit* blit, s32 enabled);
extern void AudioStopMusicB(void);
extern void AudioEmptyCb2(void);
extern void MapMusicStart(void);
extern void next_world(void);
extern void fn_80053D08(s32 wave, s32 mode, s32 load);
extern void setup_player_display(s32 i);
extern s32 init_next_level_8005638C(s32 level);
extern s32 LoadModel(char* name, void** data, s32 texmods, s32 model);
extern MBBlit* MBNewBlit(char* name, s32 x, s32 y);
extern s32 MBOX_FindTexture(char* name, void** out);
extern void strcat(char* d, char* s);
extern void fn_80053C70(void);
extern char* strcpy(char* dst, char* src);
extern char* strchr(char* str, s32 ch);
extern void FontSetShadowColor(s32 color);
extern s32 DrawNormalText(f32 scale, char* text, s32 font);
extern void DrawTextKeepScale(f32 scale, s32 x, s32 y, s32 font, u32 color, char* text);

/* ---- owned by this file. MWCC emits the uninitialised ones in reverse. ---- */
s32 map_fade_a = 60;
s32 map_fade_b = 10;
s32 map_load_len = 210;
s32 map_load_step = 180;
s32 wiz_exit_min = 35;
s32 WizDelayGoldLeft = 600;
s32 WizDelayNoGold = 120;

s32 good_wiz_state;
s32 good_wiz_plyr_attn;
f32 good_wiz_yaw;
s32 good_wiz_speech_pause;
s32 good_wiz_speech_frame;
s32 good_wiz_speech_idx;
s32 good_wiz_alpha;
f32 good_wiz_timer;
s32 all_rune_stones;
s32 kill_gamemovie;
s32 movie_state;
s32 movieactive;
s32 caption_timer;
s32 caption_page;
s32 caption_line;
s32 map_fade_alpha;
s32 map_fade_frame;
s32 map_load_state;
s32 map_load_delay;
s32 map_load_progress;
s32 map_load_timer;
s32 map_bg_blit;
MBBlit* map_route_blit;

atree good_wiz_atree;
OBJGRP good_wiz;
struct {
    atree atree;
    u8 unknown_48[128]; /* not used by any code of this file */
} rune_stone_atree;
char tempbuf[64];
char textbuf[1024];
MBBlit* map_dash_blit[8];
MBBlit* mapblit2[4];
MBBlit* mapblit[4];
char tbuf[64];

static void calc_wizard_pos(f32* out);
static void calc_good_wiz_attn(s32 reset, s32 force);
static s32 hide_rune_stones(atree* stones);
static void delete_map_blits(void);

/* The level's map data, or NULL when the level has none. */
static inline f32* MapOffset(level_data* level)
{
    struct map_data* map = level->mapdata;

    return map ? map->offset : NULL;
}

static inline f32* MapDash(level_data* level, s32 i)
{
    struct map_data* map = level->mapdata;

    return map ? map->dash[i] : NULL;
}

void clear_map_blits(void)
{
    s32 i;

    for (i = 0; i < 8; i++) {
        map_dash_blit[i] = NULL;
    }
}

s32 init_mapscreen(s32 timer, s32 movie)
{
    s32 i;
    s32 level;
    s32 result;
    f32* offset;

    AudioEmptyCb2();
    MapMusicStart();
    next_world();
    gGameMode = MG_MAPSCREEN;
    level = sLastWorldLevel;
    fn_80053D08(-2, 1, -1);
    for (i = 0; i < 4; i++) {
        setup_player_display(i);
    }
    result = init_next_level_8005638C(level);

    if (movie == 0 && gCurLevel->mapdata != NULL) {
        sprintf(tbuf, "maps/level%s", gCurLevel->name);
        map_bg_blit = LoadModel(tbuf, 0, 0, -1);
        for (i = 0; i < 4; i++) {
            sprintf(tbuf, "map_%s_%02d", gCurLevel->name, i);
            mapblit[i] = MBNewBlit(tbuf, lbl_80118250[i][0], lbl_80118250[i][1]);
            mbBlitCvtCoord(mapblit[i], 64100.0f);
            sprintf(tbuf, "ldmap_%s_%02d", gCurLevel->name, i);
            mapblit2[i] = MBNewBlit(tbuf, lbl_80118250[i][0], lbl_80118250[i][1]);
            mbBlitCvtCoord(mapblit2[i], 63950.0f);
            MBBlitSetAlpha(mapblit2[i], 255);
        }
    } else {
        mapblit[0] = MBCreateBlit(0, MBOX_FindTexture("TRANSITION_SCREEN", 0), 0, 0, 512, 320);
        mbBlitCvtCoord(mapblit[0], 64100.0f);
        mapblit[1] = mapblit[2] = mapblit[3] = NULL;
        mapblit2[0] = mapblit2[1] = mapblit2[2] = mapblit2[3] = NULL;
    }

    map_load_timer = timer;
    map_load_progress = 0;
    map_load_delay = 2;
    map_load_state = 0;
    map_route_blit = NULL;
    map_fade_frame = 0;
    map_fade_alpha = 0;

    offset = MapOffset(gCurLevel);
    if (movie == 0 && offset != NULL && offset[0] >= 0.0f) {
        sprintf(tbuf, "map_%s", gCurLevel->name);
        strcat(tbuf, "glow");
        map_route_blit = MBNewBlit(tbuf, offset[0], offset[1]);
        if (map_route_blit != NULL) {
            mbBlitInit3414(map_route_blit, 1);
        }
        MBBlitSetAlpha(map_route_blit, 255);
        mbBlitCvtCoord(map_route_blit, 64080.0f);
    }
    clear_map_blits();
    fn_80053C70();
    return result;
}

s32 do_mapscreen(s32 skip)
{
    s32 done = 1;
    s32 i;
    s32 tex;

    switch (map_load_state) {
    case 0:
        if (skip == 0) {
            AudioEnterNextStage();
        }
        map_load_state++;
        break;
    case 1:
        if (map_load_delay != 0) {
            map_load_delay--;
        } else if (fn_80055F68(1, 0) != 0) {
            map_load_state++;
        }
        break;
    case 2:
        if (sndFxUpdate(10) == 0) {
            map_load_state++;
        }
        break;
    case 3:
        AudioRegisterNameBanks(gCurLevel->audio, 1);
        map_load_state++;
        break;
    case 4:
        if (AudioSysUpdate(10) == 0) {
            map_load_state++;
        }
        break;
    default:
        map_load_state = 99;
        break;
    }

    map_load_progress += gFrameTicks;
    if (skip == 0 && gCurLevel->mapdata != NULL) {
        for (i = 0; i < 8; i++) {
            f32* dash = MapDash(gCurLevel, i);

            if (dash == NULL || dash[0] < 0.0f) {
                i = 8;
                break;
            }
            if (map_dash_blit[i] == NULL) {
                if (map_load_progress <= i * 30) {
                    break;
                }
                sprintf(tbuf, "dash_%s_%d", gCurLevel->name, i + 1);
                tex = MBOX_FindTexture_Sub(tbuf, 0, map_bg_blit, map_bg_blit, 1);
                map_dash_blit[i] = MBCreateBlit(0, tex, dash[0], dash[1], -1, -1);
                mbBlitCvtCoord(map_dash_blit[i], 64060.0f);
                AudioMapDot();
            }
        }
        if (map_route_blit != NULL && i == 8) {
            map_fade_frame += gFrameTicks;
            if (map_fade_frame > map_load_len) {
                s32 over = map_fade_frame - map_load_len;

                if (over < map_load_step) {
                    done = 0;
                }
                map_fade_alpha = over * 4;
                map_fade_alpha = map_fade_alpha < 0 ? 0 : map_fade_alpha > 255 ? 255 : map_fade_alpha;
                MBBlitSetAlpha(map_route_blit, map_fade_alpha);
                for (i = 0; i < 4; i++) {
                    MBBlitSetAlpha(mapblit2[i], 255 - map_fade_alpha);
                }
                if (map_fade_alpha == 255) {
                    DrawGlowText(1.0f, 340, 320, "Loading...");
                } else {
                    map_load_timer = 60;
                }
            } else {
                s32 rem = map_fade_frame % (map_fade_b + map_fade_a * 2);
                s32 alpha;

                if (rem > map_fade_a * 2) {
                    rem = 0;
                } else if (rem > map_fade_a) {
                    rem = map_fade_a * 2 - rem;
                }
                alpha = (map_fade_a + rem * 255 - 1) / map_fade_a;
                alpha = alpha < 4 ? 4 : alpha > 250 ? 250 : alpha;
                alpha = 255 - alpha;
                mbBlitInit3414(map_route_blit, 0);
                MBBlitSetAlpha(map_route_blit, alpha);
                map_load_timer = 60;
            }
        } else {
            map_load_timer = 60;
        }
    }

    map_load_timer -= gFrameTicks;
    if (gGameBusy == 0 && map_load_state == 99 && done != 0 && map_load_timer <= 0) {
        AudioStopMusicB();
        return 1;
    }
    return 0;
}

s32 CaptionTextSub(char* text, f32 scale, s32 font, s32 frame, s32 y)
{
    f32 height = 32.0f;
    f32 remaining = frame - caption_page;
    f32 delay = 1.75f;
    s32 len = 0;
    s32 done = 0;
    s8 ch;
    char* line;
    char* source;
    s32 width;
    s32 x;
    s32 n;

    if (text == NULL) {
        return -1;
    }
    if (remaining < 0.0) {
        remaining = 0.0f;
    }
    if (gLanguageId == 1) {
        delay = 5.5f;
    }
    height *= scale;
    tempbuf[0] = 0;
    strcpy(textbuf, text);
    source = textbuf;
    line = source;
    FontSetShadowColor(0);
    /* Nothing reads n. The place of the loop constants shows that the loop had a
     * step that the compiler removed. */
    for (n = 0; gGameMode != MA_MOVIE && remaining > 0.0; n++) {
        ch = *source++;
        switch (ch) {
        case '\r':
            remaining -= 30.0;
            tempbuf[len] = 0;
            if (remaining < 0.0f) {
                break;
            }
            tempbuf[0] = 0;
            len = 0;
            if (*source == '\n') {
                source++;
            }
            line = source;
            break;
        case '\0':
        case '\n':
            tempbuf[len] = 0;
            if (len > 0) {
                width = DrawNormalText(scale, tempbuf, font);
                x = 256 - (width >> 1);
                DrawTextKeepScale(scale, x, y, font | 0x100, 0xFFFFFF, tempbuf);
            }
            line = source;
            len = 0;
            tempbuf[0] = 0;
            y = y + height;
            break;
        case '\t':
            remaining -= 5.0;
            break;
        case ',':
        case '.':
            remaining -= 2.0f;
            /* fall through */
        default:
            remaining -= delay;
            tempbuf[len++] = ch;
            break;
        }
        if (ch == 0) {
            done = 1;
            break;
        }
    }
    tempbuf[len] = 0;
    if (len > 0) {
        char* end = strchr(line, '\n');

        if (end != NULL) {
            *end = 0;
        }
        width = DrawNormalText(scale, line, font);
        x = 256 - (width >> 1);
        DrawTextKeepScale(scale, x, y, font | 0x100, 0xFFFFFF, tempbuf);
    }
    return done;
}

s32 CaptionText(s32 list, s32 msg, s32 idx, s32 frame, s32 y)
{
    f32 scale = 0.667f;
    s32 font;
    s32 result;
    char* text;

    if (idx >= 0) {
        caption_line = idx;
        caption_page = 0;
    }
    text = GetScrollText(list, msg, caption_line, &font);
    scale *= GetScrollScale(list, msg, caption_line);
    result = CaptionTextSub(text, scale, font, frame, y);
    if (result != 0 && idx < 0 && caption_line + 1 < ScrollTextNum(list, msg)) {
        caption_timer -= gClockStepTicks;
        if (caption_timer <= 0) {
            caption_line++;
            caption_page = frame;
            caption_timer = 60;
        }
        result = 0;
    }
    return result;
}

void CaptionTextReset(void)
{
    caption_line = 0;
    caption_page = 0;
    caption_timer = 60;
}

static void delete_map_blits(void)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        if (mapblit[i] != NULL) {
            MBRemoveBlit(mapblit[i]);
            MBRemoveBlit(mapblit2[i]);
        }
        mapblit[i] = NULL;
        mapblit2[i] = NULL;
    }
    if (map_route_blit != NULL) {
        MBRemoveBlit(map_route_blit);
    }
    map_route_blit = NULL;
    for (i = 0; i < 8; i++) {
        if (map_dash_blit[i] != NULL) {
            MBRemoveBlit(map_dash_blit[i]);
        }
        map_dash_blit[i] = NULL;
    }
    for (i = 0; i < 4; i++) {
        del_player_blits(i);
    }
}

s32 init_gamemovie(s32 type)
{
    gGameMode = MG_GAMEMOVIE;
    movieactive = 0;
    AudioStopSelect();
    AudioSelectReset();
    MBOX_ResetUnlockedModels(2);
    delete_map_blits();
    movie_state = 1;
    if (lbl_803449A4 == 0 && (gControllerButtons & 16) == 0 && lbl_8034481C == 0) {
        if (type == 44) {
            PlayVQMovie("victory");
            movieactive = 0;
            movie_state = 2;
        } else if (type == 43) {
            PlayVQMovie("garm");
            movieactive = 0;
            movie_state = 2;
        } else if (gCurLevel->movie[0] != 0) {
            PlayVQMovie(gCurLevel->movie);
            movieactive = 0;
        }
    }
    kill_gamemovie = 0;
    return movieactive;
}

s32 do_gamemovie(void)
{
    if (movieactive == 0) {
        return movie_state;
    }
    if (active_player_edge(0x02000000) != 0 && movie_state == 1) {
        kill_gamemovie = 1;
    }
    if (kill_gamemovie != 0) {
        movieactive = 0;
    }
    if (movieactive != 0) {
        movieactive = 0;
    }
    if (movieactive == 0) {
        return movie_state;
    }
    return 0;
}

static void calc_wizard_pos(f32* out)
{
    f32 count = 1.0f;
    s32 i;

    out[0] = gBossPos[0];
    out[1] = gBossPos[1];
    out[2] = gBossPos[2];

    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == 1 || gPlayers[i].state == 8) {
            out[0] += gPlayers[i].pos[0];
            out[1] += gPlayers[i].pos[1];
            out[2] += gPlayers[i].pos[2];
            if (count == 1.0) {
                out[1] = 2.0 * gPlayers[i].pos[1];
            }
            count += 1.0;
        }
    }
    for (i = 0; i < 3; i++) {
        out[i] = out[i] / count;
    }
}

static void calc_good_wiz_attn(s32 reset, s32 force)
{
    f32 yaw;
    f32 delta;
    f32 unused[4];
    f32 pyr[4];
    f32 dir[4];
    s32 i;
    Player* p;

    if (force != 0 || good_wiz_plyr_attn < 0 || gPlayers[good_wiz_plyr_attn].state != 1) {
        for (i = 0; i < 4; i++) {
            if (++good_wiz_plyr_attn >= 4) {
                good_wiz_plyr_attn = 0;
            }
            if (gPlayers[good_wiz_plyr_attn].state == 1) {
                break;
            }
        }
        if (i == 4) {
            return;
        }
    }
    p = gPlayers;
    p += good_wiz_plyr_attn;
    dir[0] = p->pos[0] - good_wiz.worldmat[3][0];
    dir[2] = p->pos[2] - good_wiz.worldmat[3][2];
    yaw = atan2(dir[0], dir[2]);
    delta = yaw - good_wiz_yaw;
    if (reset == 0) {
        f32 limit = 1.570796327 * gClockFrameStep;

        if (delta > limit) {
            delta = limit;
        }
        if (delta < -limit) {
            delta = -limit;
        }
    }
    good_wiz_yaw += delta;
    pyr[0] = 0.0f;
    pyr[1] = good_wiz_yaw;
    pyr[2] = 0.0f;
    CreatePYRMatrix(good_wiz.worldmat, pyr);
    UpdateObjWorldMat(&good_wiz);
}

/* Despite the name it only tells whether the players have all twelve stones. */
static s32 hide_rune_stones(atree* stones)
{
    s32 result = 1;
    s32 j;
    s32 have = 0;
    s32 i;

    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == 1) {
            have |= gPlayers[i].save.stuff[gPlayers[i].character].rune_stones2;
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 3; j++) {
            if ((have & (1 << (i * 3 + j))) == 0) {
                result = 0;
            }
        }
    }
    return result;
}

void StartGoodWizard(void)
{
    good_wiz_state = 1;
    good_wiz_enabled = 1;
}

void DoGoodWizard(void)
{
    s32 shards;
    s32 mask;
    s32 quality;
    s32 runes;
    s32 want;
    s32 msg;
    s32 result;
    s32 i;
    f32 pos[3];
    f32 unused[3];
    s32 idx;
    s32 frame;
    s32 boss;

    shards = runes = 0;
    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == 1) {
            shards |= gPlayers[i].save.stuff[gPlayers[i].character].rune_stones2;
            runes |= gPlayers[i].save.stuff[gPlayers[i].character].rune_stones;
        }
    }
    mask = GetBossBeatFlag(sMusicTrackHi);
    want = GetBossNumRunes(sMusicTrackHi);
    if (mask == (mask & shards)) {
        if (want > 1) {
            quality = 3;
        } else {
            quality = 2;
        }
    } else if (shards & mask) {
        quality = 1;
    } else {
        quality = 0;
    }
    switch (good_wiz_state) {
    case 1:
        if (gBossType == 42 || gBossType == 44) {
            good_wiz_timer = 10.0 + sMusicFadeBase;
        } else {
            good_wiz_timer = 5.0 + sMusicFadeBase;
        }
        good_wiz_state++;
        /* fall through */
    case 2:
        if (sMusicFadeBase >= good_wiz_timer) {
            good_wiz_state++;
        }
        break;
    case 3:
        good_wiz_atree.root = AtreeInit(AtreeMatch(sItemFile1Buf, "WIZARD", 1), &good_wiz_atree, 0, 0x881880);
        good_wiz_atree.animinfo.repeat = 1;
        good_wiz.node = MBNewNode(lbl_80344BD4, gIdentityMatrix, 1);
        MBNodeSetParent(good_wiz_atree.root->obj, good_wiz.node);
        good_wiz.flags = 0;
        if (gBossType == 42 || gBossType == 43) {
            pos[0] = 0.0f;
            pos[1] = -12.0f;
            pos[2] = 6.0f;
        } else {
            calc_wizard_pos(pos);
            pos[1] += 3.0;
        }
        good_wiz.node->mat[3][0] = pos[0];
        good_wiz.node->mat[3][1] = pos[1];
        good_wiz.node->mat[3][2] = pos[2];
        CopyMat4(good_wiz.node, good_wiz.worldmat);
        good_wiz.attn_pos[0] = good_wiz.node->mat[3][0];
        good_wiz.attn_pos[1] = good_wiz.node->mat[3][1];
        good_wiz.attn_pos[2] = good_wiz.node->mat[3][2];
        good_wiz.attn_pos[1] += 10.0;
        good_wiz.coll_pos[0] = good_wiz.attn_pos[0];
        good_wiz.coll_pos[1] = good_wiz.attn_pos[1];
        good_wiz.coll_pos[2] = good_wiz.attn_pos[2];
        if (gBossType < 42) {
            add_target(&good_wiz);
        }
        good_wiz_yaw = 0.0f;
        good_wiz_plyr_attn = sMusicTrackHi % 4;
        calc_good_wiz_attn(1, 1);
        all_rune_stones = 0;
        if (gBossType == 42) {
            all_rune_stones = hide_rune_stones(&rune_stone_atree.atree);
        }
        good_wiz_alpha = 255;
        good_wiz_state++;
        /* fall through */
    case 4:
        if (good_wiz_alpha > 0) {
            good_wiz_alpha -= 4;
        }
        if (good_wiz_alpha < 0) {
            good_wiz_alpha = 0;
        }
        MBTreeSetAlpha(good_wiz_atree.root->obj, good_wiz_alpha, 1);
        AnimateATree(&good_wiz_atree, 0, 0);
        calc_good_wiz_attn(0, 0);
        if (good_wiz_alpha != 0) {
            break;
        }
        good_wiz_state++;
        good_wiz_speech_idx = 0;
        good_wiz_speech_frame = 0;
        good_wiz_speech_pause = 0;
        if (gBossType >= 42) {
            AudioGoodWizard(gBossType, all_rune_stones);
        } else {
            AudioGoodWizard(gBossType, 0);
        }
    case 5:
        idx = good_wiz_speech_idx;
        good_wiz_speech_frame += gFrameTicks;
        if (idx >= 0) {
            frame = good_wiz_speech_frame >> 1;
            switch (gBossType) {
            case 35: msg = 147; break;
            case 34: msg = 148; break;
            case 36: msg = 149; break;
            case 37: msg = 150; break;
            case 41: msg = 153; break;
            case 39: msg = 151; break;
            case 40: msg = 154; break;
            case 38: msg = 152; break;
            case 42: msg = 159; break;
            case 43: msg = 162; break;
            case 44: msg = 163; break;
            default: msg = -1; break;
            }
            if (msg >= 0) {
                result = CaptionText(-1, msg, idx, frame, 16);
                if (result > 0) {
                    if (good_wiz_speech_pause < 60) {
                        good_wiz_speech_pause += gFrameTicks;
                    } else {
                        good_wiz_speech_idx++;
                        good_wiz_speech_pause = 0;
                        good_wiz_speech_frame = 0;
                        calc_good_wiz_attn(0, 1);
                    }
                } else if (result < 0) {
                    good_wiz_speech_idx = -1;
                    good_wiz_timer = 0.5 + sMusicFadeBase;
                }
            } else {
                good_wiz_speech_idx = -1;
                good_wiz_timer = sMusicFadeBase;
            }
        } else if (sMusicFadeBase >= good_wiz_timer) {
            good_wiz_state++;
            good_wiz_speech_idx = 0;
            good_wiz_speech_frame = 0;
            good_wiz_speech_pause = 0;
            if (gBossType < 42) {
                AudioGoodWizard(gBossType, quality + 1);
            }
        }
        AnimateATree(&good_wiz_atree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    case 6:
        idx = good_wiz_speech_idx;
        good_wiz_speech_frame += gFrameTicks;
        if (idx >= 0) {
            frame = good_wiz_speech_frame >> 1;
            switch (gBossType) {
            case 34:
            case 35:
            case 36:
            case 37:
            case 38:
            case 39:
            case 40:
            case 41:
                if (quality == 0) {
                    msg = 155;
                } else if (quality == 1) {
                    msg = 156;
                } else if (quality == 2) {
                    msg = 157;
                } else {
                    msg = 158;
                }
                break;
            case 42:
                if (all_rune_stones) {
                    msg = 160;
                } else {
                    msg = 161;
                }
                break;
            default:
                msg = -1;
                break;
            }
            if (msg >= 0) {
                result = CaptionText(-1, msg, idx, frame, 16);
                if (result > 0) {
                    if (good_wiz_speech_pause < 60) {
                        good_wiz_speech_pause += gFrameTicks;
                    } else {
                        good_wiz_speech_idx++;
                        good_wiz_speech_pause = 0;
                        good_wiz_speech_frame = 0;
                        calc_good_wiz_attn(0, 1);
                    }
                } else if (result < 0) {
                    good_wiz_speech_idx = -1;
                    good_wiz_timer = 1.0 + sMusicFadeBase;
                }
            } else {
                good_wiz_speech_idx = -1;
                good_wiz_timer = sMusicFadeBase;
            }
        } else if (sMusicFadeBase >= good_wiz_timer) {
            good_wiz_state++;
            good_wiz_speech_idx = 0;
            good_wiz_speech_frame = 0;
            good_wiz_speech_pause = 0;
            boss = gBossType;
            if (boss < 42) {
                s32 speech = 5;

                if ((runes & 0x3FE) == 0x3FE && shards == 0xFFF) {
                    speech = 7;
                } else if ((runes & 0x1FE) == 0x1FE) {
                    speech = 6;
                }
                AudioGoodWizard(boss, speech);
            }
        }
        AnimateATree(&good_wiz_atree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    case 7:
        good_wiz_speech_frame += gFrameTicks;
        if (good_wiz_speech_idx >= 0) {
            good_wiz_speech_idx = -1;
            good_wiz_timer = sMusicFadeBase;
        } else if (sMusicFadeBase >= good_wiz_timer) {
            good_wiz_state++;
            good_wiz_speech_idx = 0;
            good_wiz_speech_frame = 0;
            good_wiz_speech_pause = 0;
        }
        AnimateATree(&good_wiz_atree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    case 8:
        if (fn_800629B0() != 0 || all_rune_stones != 0) {
            good_wiz_exit_timer = WizDelayGoldLeft;
        } else {
            good_wiz_exit_timer = WizDelayNoGold;
        }
        good_wiz_state++;
        /* fall through */
    case 9:
        AnimateATree(&good_wiz_atree, 0, 0);
        calc_good_wiz_attn(0, 0);
        if (sndFxUpdate(1) == 0) {
            good_wiz_state++;
        }
        break;
    case 10:
        AnimateATree(&good_wiz_atree, 0, 0);
        calc_good_wiz_attn(0, 0);
        if (good_wiz_exit_timer <= wiz_exit_min) {
            for (i = 0; i < 4; i++) {
                if (gPlayers[i].state == 1) {
                    SetSkinFX(&gPlayers[i].skinfx_timer, lbl_80344BEC, 10, 1, 0.5f);
                }
            }
            good_wiz_state++;
        }
        break;
    case 11:
        AnimateATree(&good_wiz_atree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    case 0:
    default:
        good_wiz_enabled = 0;
        break;
    }
    if (good_wiz_state >= 9 && fn_800629B0() == 0) {
        good_wiz_exit_timer = WizDelayNoGold < good_wiz_exit_timer ? WizDelayNoGold : good_wiz_exit_timer;
    }
}
