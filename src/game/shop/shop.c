#include "types.h"
#include "game/controls.h"
#include "game/gamemode.h"
#include "game/leveldata.h"
#include "game/player.h"

/*
 * SHOP: the shop between two levels. For each player it shows what the level
 * brought in (three growing piles), the new experience level, the list of
 * items to buy and sell, and after the last level the final statistics.
 *
 * Built with -inline auto,deferred: the compiler writes the functions in the
 * reverse of the order they have here, which is the order of the Xbox build's
 * SHOP.OBJ. The function names and most names of the tables come from the
 * Xbox symbols, assigned by order, size and use.
 *
 * Made-up names: shop_powerups, shop_misc, item_blits, misc_blits, back_blits,
 * clamp_pile, the swap helpers, the macros and the locals. The locals called
 * "unused" only fill stack places whose original variables are not known.
 */

/* ---- other files ---- */
extern Player gPlayers[4];
extern level_data* gCurLevel;
extern u32 gFrameTicks;
extern s32 gGameMode;
extern s32 gGameBusy;
extern s32 good_wiz_exit_timer;
extern s32 sWorldDataConst;
extern s32 lbl_803448A0; /* most potions a player can carry */
extern s32 lbl_803448A4; /* most keys a player can carry */
extern s32 lbl_803448C4; /* level number */
extern s32 lbl_803448C8; /* world number */
extern s32 lbl_80344808;
extern s32 lbl_8034481C;
extern s32 lbl_80344A28;
extern void* lbl_80344E48; /* picture of the button */

extern int sprintf(char* buf, const char* fmt, ...);
extern void* AllocFile(char* wad, char* name);
extern u8 MBSetupWad(s32* wad, void* file);
extern void* MBGetFromWad(s32* wad, s32 key, s32* sizeOut);
extern s32 RandInt(s32 range);

extern void* MBNewBlit(char* name, s32 x, s32 y);
extern void* mbNewBlitSized(char* name, s32 x, s32 y, s32 w, s32 h);
extern void* MBNewTempBlit(void* tex, int x, int y, int w, int h);
extern void* MBOX_FindTexture(char* name, s32 mode);
extern void MBRemoveBlit(void* blit);
extern s32 MBBlitGetTex(void* blit);
extern void MBBlitSetAlpha(void* blit, s32 alpha);
extern void MBBlitSetColor4(void* blit, u32 a, u32 b, u32 c, u32 d);
extern void mbBlitInit3414(void* blit, s32 hide);
extern void mbBlitProject(void* blit, s32 w, s32 h);
extern void mbBlitCalcY(void* blit, s32 y);
extern void mbBlitCalcRect(void* blit, s32* x, s32* y, f32* depth);
extern void mbBlitCalcWidth(void* blit, s32 x, s32 y, f32 depth);
extern void mbBlitCvtCoord(void* blit, f32 depth);
extern void mbBlitSetupVerts(void* blit, f32 u0, f32 u1, f32 v0, f32 v1);
extern void mbBlitUpdateEntry(void* blit, s32 keepMask, s32 setBits);

extern void DrawGlowText(f32 scale, s32 x, s32 y, char* text);
extern u32 DrawTextKeepScale(f32 scale, s32 x, s32 y, s32 font, s32 color, char* text);
extern s32 DrawTextMLines(f32 scale, s32 x, s32 y, s32 font, s32 color, char* text);
extern s32 DrawGlowTextMLines(f32 scale, s32 x, s32 y, char* text);
extern s32 TextHeightMLines(f32 scale, s32 font, char* text);
extern s32 MBSetFontAlpha(s32 alpha);
extern void MBFontMsgSetAlpha(s32 msg, s32 alpha);
extern char* GetStringText(s32 id, s32 sub, s32 mode);
extern char* GetStringListText(s32 id, s32 sub, s32 line, s32 mode);
extern void DrawStringText(s32 x, s32 y, s32 font, u32 color, s32 msg, ...);

extern void AudioClick(s32 player, s32 dir);
extern void AudioBuzzer(void);
extern void AudioCursorSelect(void);
extern void AudioExp(s32 player, s32 mode);
extern void AudioTowerFX(s32 mode);
extern void AudioStopMusicA(void);
extern void AudioStopSelect(void);
extern void AudioSelectReset(void);
extern void AudioReset(s32 force);
extern void AudioEmptyCb2(void);
extern void ShopMusicStart(void);
extern s32 sndFxUpdate(s32 mode);

extern s32 new_left(s32 player);
extern s32 new_right(s32 player);
extern s32 new_ctrl(u32 mask, s32 player);
extern s32 new_menu_back(s32 player);

extern f32 player_max_health(Player* pl);
extern void PlayerUpdateAtts(Player* pl, s32 character, PlayerSaveAttributes* atts);
extern void PlayerProcessPowerups(Player* pl);
extern void PlayerAddPowerup(Player* pl, s32 type, u32 mask, f32 duration, f32 strength);
extern void PlayerIncFight(Player* pl, s32 amount);
extern void PlayerIncSpeed(Player* pl, s32 amount);
extern void PlayerIncArmor(Player* pl, s32 amount);
extern void PlayerIncMagic(Player* pl, s32 amount);
extern void PlayersRestoreHealth(void);
extern void heal_player(Player* pl, f32 amount);
extern s32 ExpToLevel(s32 exp);
extern void WritePlayerInfo(s32 player);
extern void LoadPlyrData(s32 player, s32 character, s32 mode);
extern void setup_player_display(s32 player);
extern void fn_8009D038(s32 player); /* the "bought something" speech */
extern void fn_8009FCA8(s32 on);     /* the sound of a growing pile */

extern void ResolveWorldData(s32 key);
extern void LoadTowerAndSelect(void);
extern void towerUpdateCurWorldObj(void);
extern void SelectLoadStart(void);
extern s32 SelectLoadDone(void);
extern s32 ShowLoading(void);
extern void TransitionBlitShow(s32 mode);
extern void TransitionBlitHide(void);
extern void fn_800BC418(s32 startLine, s32 count);
extern void fn_80053D08(s32 a, s32 b, s32 c);
extern void fn_80053C70(void);
extern void init_panel_blits(s32 player);
extern void init_inventory_panel(s32 player);
extern s32 draw_inventory_panel(s32 player);
extern void end_inventory_panel(s32 player);

#define MAX_SHOP_ITEMS 64
#define BUTTON_BUY 0x2000000
#define BUTTON_SELL 0x1000000
#define WHITE 0xFFFFFF

typedef struct shop_item {
    /* 0x00 */ char blit[32];
    /* 0x20 */ s8 desc[32];
    /* 0x40 */ f32 scale;
    /* 0x44 */ s32 type;
    /* 0x48 */ s32 price;
    /* 0x4C */ s32 amount;
} shop_item;

/* item_availability_flags */
enum { SHOP_CAN_BUY = 2, SHOP_CAN_SELL = 4 };

typedef struct player_shop_state {
    /* 0x000 */ s32 item_availability_flags[MAX_SHOP_ITEMS];
    /* 0x100 */ s32 item_sale_value[MAX_SHOP_ITEMS];
    /* 0x200 */ s32 item_to_player_map[MAX_SHOP_ITEMS];
} player_shop_state;

typedef struct SHOP_MISC {
    /* 0x0 */ char* blit;
    /* 0x4 */ s32 xoff;
    /* 0x8 */ s32 yoff;
    /* 0xC */ s32 zoff;
} SHOP_MISC;

/* the powerup a shop item gives, 0 if it gives something else */
typedef struct SHOP_POWERUP {
    s32 type;
    s32 mask;
} SHOP_POWERUP;

static SHOP_MISC shop_misc[6] = {
    { "SHP_GOLD", 0, 320, -10 },
    { "SHP_BONES", 0, 320, -10 },
    { "SHP_EXP", 0, 320, -10 },
    { "SHOP_SCROLL_1", 0, 0, -20 },
    { "SHOP_SCROLL_2", 0, 256, -20 },
    { "S2_BORDER", 0, 256, -40 },
};
static s32 shop_lx[4] = { 0, 128, 256, 384 };
static s32 shop_cx[4] = { 64, 192, 320, 448 };
static s32 shop_rx[4] = { 122, 250, 378, 506 };
static char* pcol[4] = { "YEL", "BLU", "RED", "GRE" };
static char* pile_descs[3] = { "Gold", "Kills", "Exp." };
static s32 pile_ypos[4] = { 32, 52, 72, 92 };
static SHOP_POWERUP shop_powerups[MAX_SHOP_ITEMS] = {
    { 0, 0 },
    { 0, 0 },
    { 5, 0x200000 },
    { 0, 0 },
    { 0, 0 },
    { 0, 0 },
    { 0, 0 },
    { 0, 0 },
    { 0, 0 },
    { 6, 0x20000 },
    { 9, 0x80 },
    { 5, 0x20000000 },
    { 5, 0x80000 },
    { 5, 0x10000000 },
    { 6, 0x400000 },
    { 6, 0x200000 },
    { 0, 0 },
    { 0, 0 },
    { 9, 1 },
    { 0, 0 },
    { 5, 1 },
    { 5, 2 },
    { 5, 3 },
    { 5, 4 },
    { 5, 0x100000 },
    { 9, 0x10 },
    { 9, 0x40 },
    { 9, 0x20 },
    { 9, 0x10000 },
    { 0, 0 },
    { 9, 4 },
    { 6, 0x10000 },
    { 9, 2 },
    { 6, 0x2008 },
    { 5, 0x400000 },
    { 6, 0x80000 },
    { 9, 0x200000 },
    { 9, 0x400000 },
    { 9, 0x100000 },
    { 9, 8 },
};

static s32 shop_dim_dy = 64;
static s32 shop_topy = 72;
static s32 shop_boty = 224;
static s32 PILE_TOPY = 112;
static s32 PILE_BOTY = 320;
static s32 PILE_MINY = 20;

static s32 cursor_y[4];
static s32 top_y[4];
static s32 curfreeze[4];
static s32 scroll_flag[4];
static s32 last_available[4];
static s32 pile_maxy[4][3];
static s32 pile_cury[4][3];
static s32 pile_val[4][3];
static s32 pile_type[4][3];
static s32 shop_unused[4][4];
static player_shop_state shop_states[4];
static s32 item_ypos[4][MAX_SHOP_ITEMS];
static s32 skiplist[4][MAX_SHOP_ITEMS];
static s32 item_flash[4][MAX_SHOP_ITEMS];
static void* item_blits[4][MAX_SHOP_ITEMS];
static void* misc_blits[4][6];
static void* back_blits[4][5];

static s32 shop_timer;
static s32 shop_minprice;
static s32 shop_did_setup;
static s32 shop_from_menu;
static s32 num_shop_items;
static shop_item* shop_items;
s32 lbl_80344C18; /* no shop this time */

/* The place of a powerup in the player's list, -1 if the player has none.
 * After an empty place the original does not move on to the next one. */
s32 player_has_powerup(s32 player, s32 type, s32 mask) {
    PlayerPowerup* slot = gPlayers[player].powerup;
    s32 i;

    for (i = 0; i < 11; i++) {
        if (slot->timeleft <= 0.0f) {
            continue;
        }
        if ((s32)slot->specialflags == mask && slot->type == type) {
            return i;
        }
        slot++;
    }
    return -1;
}

/* Does the player own this item? Returns the item type or -1. */
s32 player_owns_item(s32 player, shop_item* item) {
    Player* pl = &gPlayers[player];

    switch (item->type) {
    case 1:
        if (pl->item_body_lo) {
            return item->type;
        }
        break;
    case 3:
        if (pl->item_body_hi) {
            return item->type;
        }
        break;
    }
    return -1;
}

s32 item_is_powerup(shop_item* item) {
    if (shop_powerups[item->type].type != 0 && shop_powerups[item->type].mask != 0) {
        return 1;
    }
    return 0;
}

static s32 player_owns_powerup(s32 player, shop_item* item) {
    Player* pl = &gPlayers[player];

    if (item_is_powerup(item)) {
        return player_has_powerup(player, shop_powerups[item->type].type, shop_powerups[item->type].mask);
    }
    return -1;
}

static s32 player_can_sell_item(s32 player, shop_item* item) {
    Player* pl = &gPlayers[player];

    if (player_owns_powerup(player, item) >= 0) {
        return 1;
    }
    if (player_owns_item(player, item) >= 0) {
        return 1;
    }
    return 0;
}

static s32 player_can_buy_item(s32 player, shop_item* item) {
    Player* pl = &gPlayers[player];

    if (pl->gold < item->price) {
        return 0;
    }
    switch (item->type) {
    case 1:
        if (pl->item_body_lo >= lbl_803448A4) {
            return 0;
        }
        break;
    case 3:
        if (pl->item_body_hi >= lbl_803448A0) {
            return 0;
        }
        break;
    case 5:
        if (pl->att_fight >= 999.0) {
            return 0;
        }
        break;
    case 6:
        if (pl->att_speed >= 999.0) {
            return 0;
        }
        break;
    case 7:
        if (pl->att_armor >= 999.0) {
            return 0;
        }
        break;
    case 8:
        if (pl->att_magic >= 999.0) {
            return 0;
        }
        break;
    case 17:
        if (pl->health >= player_max_health(pl)) {
            return 0;
        }
        break;
    case 38:
        break;
    }
    return 1;
}

static void calculate_player_shopping_parameters(s32 player) {
    Player* pl = &gPlayers[player];
    player_shop_state* st = &shop_states[player];
    shop_item* item;
    s32 i;
    s32 unused = 0;

    item = &shop_items[1];
    for (i = 1; i < num_shop_items; item++, i++) {
        st->item_availability_flags[i] = 0;
        if (player_can_sell_item(player, item)) {
            st->item_availability_flags[i] |= SHOP_CAN_SELL;
        }
        if (player_can_buy_item(player, item)) {
            st->item_availability_flags[i] |= SHOP_CAN_BUY;
        }
    }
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

#define SWAP32(x) ((x) = Swap32(x))
#define SWAPF32(x) ((x) = SwapF32(x))
#define WAD_TAG(s) ((s[0] << 24) | (s[1] << 16) | (s[2] << 8) | s[3])

/* Loads the list of items, shpdata/shop.wad. */
void ShopLoadData(void) {
    s32 wad[4];
    u8 swap;
    s32 i;

    swap = MBSetupWad(wad, AllocFile("shpdata", "shop.wad"));
    shop_items = MBGetFromWad(wad, WAD_TAG("ITEM"), &num_shop_items);
    if (swap) {
        for (i = 0; i < num_shop_items; i++) {
            shop_item* item = &shop_items[i];

            SWAPF32(item->scale);
            SWAP32(item->type);
            SWAP32(item->price);
            SWAP32(item->amount);
        }
    }
    shop_minprice = shop_items[1].price;
}

/* Where each item of the list stands, counted from the chosen one. */
static void calc_shop_ypos(s32 player) {
    Player* pl = &gPlayers[player];
    shop_item* item;
    s32 i;
    s32 y = 0;
    void* blit;

    for (i = 0; i < num_shop_items; i++) {
        item_ypos[player][i] = y;
        item = &shop_items[i];
        blit = item_blits[player][i];
        if (MBBlitGetTex(blit) > 0) {
            y += 24;
        }
        if (item->desc[0]) {
            y += TextHeightMLines(0.5 * item->scale, 6, (char*)item->desc);
            y += 16;
        }
    }
    y = item_ypos[player][pl->field_A68];
    for (i = 0; i < num_shop_items; i++) {
        item_ypos[player][i] -= y;
        if (item_ypos[player][i] > 1024) {
            item_ypos[player][i] = 1024;
        }
        if (item_ypos[player][i] < -1024) {
            item_ypos[player][i] = -1024;
        }
    }
}

/* Draws the list. Returns the speed while it is still moving. */
static s32 write_shop_menu(s32 player, s32 speed) {
    Player* pl = &gPlayers[player];
    s32 moving = 0;
    s32 more_up = 0;
    s32 more_down = 0;
    s32 midy;
    s32 i;
    char buf[32];
    s32 y;
    s32 unused1 = 0;
    s32 unused2 = 0;

    if (speed > 0 && speed < 2) {
        speed = 2;
    }
    if (item_ypos[player][0] == -1) {
        speed = -1;
    }
    calc_shop_ypos(player);
    scroll_flag[player] = 0;
    midy = shop_topy + (shop_boty - shop_topy) / 2;
    if (midy + item_ypos[player][0] > shop_topy) {
        midy = shop_topy - item_ypos[player][0];
    }
    if (midy + item_ypos[player][num_shop_items - 1] < shop_boty) {
        midy = shop_boty - item_ypos[player][num_shop_items - 1];
    }
    for (i = 0; i < num_shop_items; i++) {
        shop_item* item = &shop_items[i];
        s32 newy = midy + item_ypos[player][i];
        void* blit = item_blits[player][i];
        s32 color;
        int alpha;
        s32 selected;
        s32 tex;
        int price;

        if (item_flash[player][i] > 0) {
            if ((item_flash[player][i] -= gFrameTicks) < 0) {
                item_flash[player][i] = 0;
            }
            color = 0xFF0000;
        } else {
            color = 0;
        }
        if (i == pl->field_A68) {
            selected = 1;
        } else {
            selected = 0;
        }
        mbBlitCalcRect(blit, 0, &y, 0);
        if (y - newy < -1 || y - newy > 1) {
            if (speed < 0) {
                y = newy;
            } else {
                scroll_flag[player] = 1;
                if (y > newy) {
                    y -= gFrameTicks * speed;
                    if (y < newy) {
                        y = newy;
                    }
                    moving = 1;
                } else if (y < newy) {
                    y += gFrameTicks * speed;
                    if (y > newy) {
                        y = newy;
                    }
                    moving = 1;
                }
            }
            mbBlitCalcY(blit, y);
        }
        if (y < shop_topy - shop_dim_dy) {
            alpha = 256;
            if (skiplist[player][i] == 0) {
                more_up = 1;
            }
        } else if (y < shop_topy) {
            alpha = (shop_topy - y) * 510 / shop_dim_dy;
            if (alpha > 255) {
                alpha = 255;
            }
            if (skiplist[player][i] == 0) {
                more_up = 1;
            }
        } else if (y > shop_boty + shop_dim_dy) {
            alpha = 256;
            if (skiplist[player][i] == 0) {
                more_down = 1;
            }
        } else if (y > shop_boty) {
            alpha = (y - shop_boty) * 510 / shop_dim_dy;
            if (alpha > 255) {
                alpha = 255;
            }
            if (skiplist[player][i] == 0) {
                more_down = 1;
            }
        } else {
            alpha = 0;
        }
        if (alpha >= 256) {
            mbBlitInit3414(blit, 1);
            continue;
        }
        if (alpha == 0 && skiplist[player][i] != 0) {
            alpha = 160;
        }
        tex = MBBlitGetTex(blit);
        if (tex == 0) {
            mbBlitInit3414(blit, 1);
        } else {
            mbBlitInit3414(blit, 0);
            MBBlitSetAlpha(blit, alpha);
        }
        price = item->price;
        if (price > 0) {
            s32 x = shop_rx[player] - 64;
            s32 texty;
            u32 msg;

            if (shop_states[player].item_availability_flags[i] & SHOP_CAN_SELL) {
                texty = y - 6;
            } else {
                texty = y + 12;
            }
            sprintf(buf, "B:%d", price);
            if (selected) {
                DrawGlowText(0.5f, x, texty, buf);
            } else {
                msg = DrawTextKeepScale(0.5f, x, texty, 6, color, buf);
                if (msg) {
                    MBFontMsgSetAlpha(msg, alpha);
                }
            }
            if (shop_states[player].item_availability_flags[i] & SHOP_CAN_SELL) {
                texty = y + 12;
                sprintf(buf, "S:%d", price * 3 / 4);
                if (selected) {
                    DrawGlowText(0.5f, x, texty, buf);
                } else {
                    msg = DrawTextKeepScale(0.5f, x, texty, 6, color, buf);
                    if (msg) {
                        MBFontMsgSetAlpha(msg, alpha);
                    }
                }
            }
        }
        if (tex > 0) {
            y += 32;
        } else {
            y += 12;
        }
        if (item->desc[0]) {
            s32 x = -shop_cx[player];
            s32 texty = y;
            s32 height;

            if (selected) {
                height = DrawGlowTextMLines(0.5 * item->scale, x, texty, (char*)item->desc);
            } else {
                s32 old = MBSetFontAlpha(alpha);

                height = DrawTextMLines(0.5 * item->scale, x, texty, 6, color, (char*)item->desc);
                MBSetFontAlpha(old);
            }
            y += height;
        }
    }
    if (more_up) {
        MBNewTempBlit(MBOX_FindTexture("MORE_UP", 0), shop_cx[player] - 32, shop_topy - 40, -1, -1);
    }
    if (more_down) {
        MBNewTempBlit(MBOX_FindTexture("MORE_DOWN", 0), shop_cx[player] - 32, shop_boty + 56, -1, -1);
    }
    if (speed > 0 && moving) {
        return speed;
    }
    return 0;
}

/* Items that can be neither bought nor sold are dark, the cursor skips them. */
static void make_skiplist(s32 player) {
    Player* pl = &gPlayers[player];
    s32 i;

    for (i = 1; i < num_shop_items; i++) {
        if (player_can_buy_item(player, &shop_items[i]) || player_can_sell_item(player, &shop_items[i])) {
            skiplist[player][i] = 0;
        } else {
            skiplist[player][i] = 1;
        }
    }
}

static void recalc_last_available_idx(s32 player) {
    Player* pl = &gPlayers[player];
    shop_item* item;
    s32 i;

    last_available[player] = 0;
    item = shop_items;
    for (i = 0; i < num_shop_items; i++, item++) {
        if (pl->gold >= item->price || player_can_sell_item(player, item)) {
            last_available[player] = i;
        }
    }
    last_available[player]++;
}

/* The buying and selling of one player. Returns 1 when the player leaves. */
static s32 do_shopping(s32 player) {
    s32 bought = 0;
    s32 jump = 0;
    s32 click = 0;
    s32 sell;
    s32 leave = 0;
    s32 price;
    s32 i;
    Player* pl = &gPlayers[player];
    s32 sold = 0;
    s32 buy;
    s32 speed = 1;
    u8 unused[24];

    if (curfreeze[player]) {
        speed = curfreeze[player];
    }
    cursor_y[player] = pl->field_A68 - top_y[player];
    do {
        if (new_left(player)) {
            if (!click) {
                AudioClick(player, 0);
                click = 1;
            }
            if (curfreeze[player]) {
                speed = curfreeze[player] + 1;
            }
            if (++pl->field_A68 >= last_available[player]) {
                pl->field_A68 = 0;
                jump = 1;
                cursor_y[player] = 0;
                top_y[player] = 0;
            }
        }
        if (new_right(player)) {
            if (!click) {
                AudioClick(player, 1);
                click = 1;
            }
            if (curfreeze[player]) {
                speed = curfreeze[player] + 1;
            }
            if (--pl->field_A68 < 0) {
                recalc_last_available_idx(player);
                pl->field_A68 = last_available[player] - 1;
                cursor_y[player] = pl->field_A68;
                top_y[player] = cursor_y[player] - 6;
                if (top_y[player] < 0) {
                    cursor_y[player] -= top_y[player];
                    top_y[player] = 0;
                }
                jump = 1;
            }
        }
        price = shop_items[pl->field_A68].price;
    } while (skiplist[player][pl->field_A68]);

    if (curfreeze[player] == 0) {
        buy = new_ctrl(BUTTON_BUY, player);
        sell = new_ctrl(BUTTON_SELL, player);
    } else {
        buy = 0;
        sell = 0;
    }
    if (sell && (shop_states[player].item_availability_flags[pl->field_A68] & SHOP_CAN_SELL)) {
        switch (shop_items[pl->field_A68].type) {
        case 1:
            if (pl->item_body_lo > 0) {
                pl->item_body_lo--;
                sold = 1;
            }
            break;
        case 3:
            if (pl->item_body_hi > 0) {
                pl->item_body_hi--;
                sold = 1;
            }
            break;
        default:
            if (item_is_powerup(&shop_items[pl->field_A68])) {
                i = player_owns_powerup(player, &shop_items[pl->field_A68]);
                pl->powerup[i].timeleft = 0.0f;
                pl->powerup[i].attributeadd = (s32)(pl->powerup[i].specialflags = pl->powerup[i].type = 0);
                sold = 1;
            }
            break;
        }
        if (sold) {
            pl->gold += shop_items[pl->field_A68].price * 3 / 4;
            fn_8009D038(player);
            PlayerProcessPowerups(pl);
        } else {
            AudioBuzzer();
        }
    }
    if (buy) {
        if (pl->gold >= shop_items[pl->field_A68].price) {
            bought = 1;
            switch (shop_items[pl->field_A68].type) {
            default:
                leave = 1;
                break;
            case 1:
                if (pl->item_body_lo < lbl_803448A4) {
                    pl->item_body_lo++;
                } else {
                    bought = 0;
                }
                break;
            case 2:
                PlayerAddPowerup(pl, 5, 0x200000, 0.0f, 90.0f);
                break;
            case 3:
                if (pl->item_body_hi < lbl_803448A0) {
                    pl->potion_type[pl->item_body_hi++] = RandInt(4) + 1;
                } else {
                    bought = 0;
                }
                break;
            case 4:
                PlayerAddPowerup(pl, 9, 0x100, 0.0f, 30.0f);
                break;
            case 5:
                PlayerIncFight(pl, 10);
                pl->field_A70 += 10.0;
                break;
            case 6:
                PlayerIncSpeed(pl, 10);
                pl->field_A7C += 10.0;
                break;
            case 7:
                PlayerIncArmor(pl, 10);
                pl->field_A74 += 10.0;
                break;
            case 8:
                PlayerIncMagic(pl, 10);
                pl->field_A78 += 10.0;
                break;
            case 9:
                PlayerAddPowerup(pl, 6, 0x20000, 0.0f, 30.0f);
                break;
            case 10:
                PlayerAddPowerup(pl, 9, 0x80, 0.0f, 45.0f);
                break;
            case 11:
                PlayerAddPowerup(pl, 5, 0x20000000, 0.0f, 30.0f);
                break;
            case 12:
                PlayerAddPowerup(pl, 5, 0x80000, 0.0f, 45.0f);
                break;
            case 13:
                PlayerAddPowerup(pl, 5, 0x10000000, 3.0f, -1.0f);
                break;
            case 14:
                PlayerAddPowerup(pl, 6, 0x400000, 0.0f, 15.0f);
                break;
            case 15:
                PlayerAddPowerup(pl, 6, 0x200000, 0.0f, 15.0f);
                break;
            case 16:
                PlayerAddPowerup(pl, 6, 0x110000, 0.0f, 20.0f);
                break;
            case 17:
                heal_player(pl, shop_items[pl->field_A68].amount);
                break;
            case 18:
                PlayerAddPowerup(pl, 9, 1, 0.0f, 60.0f);
                break;
            case 19:
                PlayerAddPowerup(pl, 9, 0x100, 0.0f, 30.0f);
                break;
            case 20:
                PlayerAddPowerup(pl, 5, 1, 0.0f, 90.0f);
                break;
            case 21:
                PlayerAddPowerup(pl, 5, 2, 0.0f, 90.0f);
                break;
            case 22:
                PlayerAddPowerup(pl, 5, 3, 0.0f, 90.0f);
                break;
            case 23:
                PlayerAddPowerup(pl, 5, 4, 0.0f, 90.0f);
                break;
            case 24:
                PlayerAddPowerup(pl, 5, 0x100000, 5.0f, -1.0f);
                break;
            case 25:
                PlayerAddPowerup(pl, 9, 0x10, 5.0f, -1.0f);
                break;
            case 26:
                PlayerAddPowerup(pl, 9, 0x40, 5.0f, -1.0f);
                break;
            case 27:
                PlayerAddPowerup(pl, 9, 0x20, 5.0f, -1.0f);
                break;
            case 28:
                PlayerAddPowerup(pl, 9, 0x10000, 4.0f, 40.0f);
                break;
            case 29:
                PlayerAddPowerup(pl, 9, 0x200, 0.0f, 15.0f);
                break;
            case 30:
                PlayerAddPowerup(pl, 9, 4, 0.0f, 15.0f);
                break;
            case 31:
                PlayerAddPowerup(pl, 6, 0x10000, 0.0f, 30.0f);
                break;
            case 32:
                PlayerAddPowerup(pl, 9, 2, 0.0f, 120.0f);
                break;
            case 33:
                PlayerAddPowerup(pl, 6, 0x2008, 0.0f, 15.0f);
                break;
            case 34:
                PlayerAddPowerup(pl, 5, 0x400000, 0.0f, 45.0f);
                break;
            case 35:
                PlayerAddPowerup(pl, 6, 0x80000, 0.0f, 120.0f);
                break;
            case 36:
                PlayerAddPowerup(pl, 9, 0x200000, 0.0f, 120.0f);
                break;
            case 37:
                PlayerAddPowerup(pl, 9, 0x400000, 0.0f, 120.0f);
                break;
            case 38:
                PlayerAddPowerup(pl, 9, 0x100000, 0.0f, 120.0f);
                break;
            case 39:
                PlayerAddPowerup(pl, 9, 8, 0.0f, 25.0f);
                break;
            }
            if (bought) {
                pl->gold -= price;
                if (pl->field_A68 != 0) {
                    fn_8009D038(player);
                    PlayerProcessPowerups(pl);
                }
            } else {
                AudioBuzzer();
            }
        } else {
            AudioBuzzer();
        }
    } else if (new_menu_back(player)) {
        if (pl->field_A68 != 0) {
            pl->field_A68 = 0;
            jump = 1;
        }
    }
    if (bought || sold) {
        calculate_player_shopping_parameters(player);
        make_skiplist(player);
        item_flash[player][pl->field_A68] = 30;
        while (pl->gold < shop_items[pl->field_A68].price || skiplist[player][pl->field_A68]) {
            pl->field_A68--;
        }
        if (pl->field_A68 < top_y[player]) {
            top_y[player] = pl->field_A68;
            recalc_last_available_idx(player);
            jump = 1;
        }
        for (i = pl->field_A68 + 1; i < num_shop_items; i++) {
            if (item_blits[player][i] == 0) {
                break;
            }
        }
    }
    if (!jump) {
        s32 dy = pl->field_A68 - top_y[player];

        if (dy > 6) {
            top_y[player] += dy - 6;
        } else if (dy < 0) {
            top_y[player] += dy;
        } else if (cursor_y[player] < dy) {
            if (cursor_y[player] >= 3 && last_available[player] - 1 - (top_y[player] + 6) > 0) {
                top_y[player]++;
            }
        } else if (cursor_y[player] > dy && cursor_y[player] <= 3 && top_y[player] > 0) {
            top_y[player]--;
        }
    }
    if (jump) {
        speed = -1;
    }
    curfreeze[player] = write_shop_menu(player, speed);
    DrawTextKeepScale(0.45f, -shop_cx[player], 8, 6, 0, "Shop");
    return leave;
}

static void remove_shop_player_blits(s32 player) {
    s32 i;

    for (i = 0; i < sizeof(misc_blits[0]) / sizeof(misc_blits[0][0]); i++) {
        if (misc_blits[player][i]) {
            MBRemoveBlit(misc_blits[player][i]);
            misc_blits[player][i] = 0;
        }
    }
    for (i = 0; i < num_shop_items; i++) {
        if (item_blits[player][i]) {
            MBRemoveBlit(item_blits[player][i]);
            item_blits[player][i] = 0;
        }
    }
}

/* Starts the shop. It is skipped if nobody is there to use it. */
void init_shop(s32 from_menu) {
    Player* pl;
    s32 i;

    shop_from_menu = from_menu;
    gGameMode = MG_SHOP;
    gGameBusy = 0;
    good_wiz_exit_timer = 0;
    lbl_80344808 = 0;
    lbl_80344C18 = 0;
    shop_did_setup = 0;
    if (from_menu) {
        towerUpdateCurWorldObj();
        PlayersRestoreHealth();
    }
    if (lbl_8034481C >= 2 && lbl_8034481C != 12) {
        lbl_80344C18 = 1;
        return;
    }
    pl = gPlayers;
    for (i = 0; i < 4; i++, pl++) {
        if (pl->state == 5 || pl->state == 1) {
            break;
        }
    }
    if (i == 4) {
        lbl_80344C18 = 1;
    }
    lbl_8034481C = 0;
    AudioStopSelect();
    AudioSelectReset();
    AudioReset(0);
    AudioEmptyCb2();
    if (lbl_80344C18 == 0) {
        ShopMusicStart();
    }
    fn_800BC418(2, -1);
    fn_80053D08(-1, 0, -1);
    TransitionBlitShow(0);
    for (i = 0; i < 4; i++) {
        setup_player_display(i);
    }
    SelectLoadStart();
    if (lbl_80344C18 != 0) {
        TransitionBlitShow(0);
    }
    fn_80053C70();
}

/* Makes all pictures of the shop. */
static void shop_setup(void) {
    char buf[20];
    s32 i;
    s32 j;
    Player* pl;

    LoadTowerAndSelect();
    if (lbl_80344C18 != 0) {
        TransitionBlitShow(0);
    }
    if (lbl_80344C18 == 0) {
        for (i = 0; i < 4; i++) {
            s32 color = gPlayers[i].class_id;

            sprintf(buf, "S1_PLYR%d", i + 1);
            back_blits[i][0] = mbNewBlitSized(buf, shop_lx[i], 0, 128, -1);
            sprintf(buf, "S2_PLYR%d", i + 1);
            back_blits[i][1] = mbNewBlitSized(buf, shop_lx[i], 256, 128, -1);
            sprintf(buf, "S1_BORDER");
            back_blits[i][2] = mbNewBlitSized(buf, shop_lx[i], 0, 128, -1);
            sprintf(buf, "S2_BORDER");
            back_blits[i][3] = mbNewBlitSized(buf, shop_lx[i], 256, 128, -1);
            sprintf(buf, "SHOP_TOP_%s", pcol[color]);
            back_blits[i][4] = MBNewBlit(buf, shop_lx[i] + 32, 0);
            if (gPlayers[i].state == 0) {
                mbBlitInit3414(back_blits[i][4], 1);
            }
            mbBlitCvtCoord(back_blits[i][0], 64000.0f);
            mbBlitCvtCoord(back_blits[i][1], 64000.0f);
            mbBlitCvtCoord(back_blits[i][2], 63900.0f);
            mbBlitCvtCoord(back_blits[i][3], 63900.0f);
            mbBlitCvtCoord(back_blits[i][4], 63800.0f);
            mbBlitUpdateEntry(back_blits[i][2], -1, 0x4000);
            MBBlitSetColor4(back_blits[i][2], 0x80808080, 0x80808080, 0x80808080, 0x80808080);
            mbBlitUpdateEntry(back_blits[i][3], -1, 0x4000);
            MBBlitSetColor4(back_blits[i][3], 0x80808080, 0x80808080, 0x80808080, 0x80808080);
        }
    }
    pl = gPlayers;
    for (i = 0; i < 4; i++, pl++) {
        pl->field_A68 = 0;
        pl->field_A64 = 0;
        pl->field_A6C = 0;
        setup_player_display(i);
        if (lbl_80344C18 != 0) {
            continue;
        }
        for (j = 0; j < sizeof(misc_blits[0]) / sizeof(misc_blits[0][0]); j++) {
            misc_blits[i][j] = 0;
        }
        for (j = 0; j < num_shop_items; j++) {
            item_blits[i][j] = 0;
            skiplist[i][j] = 0;
            item_flash[i][j] = 0;
        }
        if (pl->state == 1 || pl->state == 5) {
            shop_item* item;
            SHOP_MISC* misc = shop_misc;
            s32 x = shop_lx[i] + 20;

            for (j = 0; j < sizeof(shop_misc) / sizeof(shop_misc[0]); j++, misc++) {
                misc_blits[i][j] = mbNewBlitSized(misc->blit, shop_lx[i], misc->yoff, -1, -1);
                mbBlitCalcWidth(misc_blits[i][j], misc->xoff + shop_lx[i], misc->yoff,
                                misc->zoff + 64000);
                mbBlitInit3414(misc_blits[i][j], 1);
            }
            last_available[i] = 0;
            item = shop_items;
            for (j = 0; j < num_shop_items; j++, item++) {
                if (pl->gold >= item->price) {
                    last_available[i]++;
                }
                item_blits[i][j] = MBNewBlit(item->blit, x, 0);
                mbBlitInit3414(item_blits[i][j], 1);
            }
            item_ypos[i][0] = -1;
            calculate_player_shopping_parameters(i);
            make_skiplist(i);
        }
    }
    WritePlayerInfo(-1);
    shop_timer = 0;
    shop_did_setup = 1;
}

/* Shows the scroll behind the list. */
static void draw_shop_screen(Player* pl) {
    s32 i;
    s32 player = pl->index;

    if (pl->state == 1 || pl->state == 5) {
        mbBlitInit3414(misc_blits[pl->index][3], 0);
        mbBlitInit3414(misc_blits[pl->index][4], 0);
        for (i = 0; i < num_shop_items; i++) {
            if (item_blits[pl->index][i]) {
                mbBlitInit3414(item_blits[pl->index][i], 1);
            }
        }
    }
}

static inline s32 clamp_pile(s32 y, s32 range) {
    if (y < 64) {
        return 64;
    }
    if (y > range) {
        return range;
    }
    return y;
}

/* How high the three piles grow, the highest one first. */
static void init_piles(s32 player) {
    s32 exp;
    s32 i;
    Player* pl = &gPlayers[player];
    s32 goldi;
    s32 expy;
    s32 gold;
    s32 kills;
    s32 goldy;
    s32 expi;
    s32 range = PILE_BOTY - PILE_TOPY;
    s32 killsy;
    s32 killsi;

    ResolveWorldData((lbl_803448C8 << 8) | (u8)lbl_803448C4);
    gold = pl->gold - pl->save_backup.stuff[pl->character].gold;
    kills = (pl->save.stats[pl->character].enemies_killed + pl->save.stats[pl->character].generators_destroyed) -
            (pl->save_backup.stats[pl->character].enemies_killed +
             pl->save_backup.stats[pl->character].generators_destroyed);
    exp = pl->exp - pl->save_backup.atts[pl->character].exp;
    goldy = gold * range / (gCurLevel->shop_maxgold + 1);
    goldy = clamp_pile(goldy, range);
    killsy = kills * range / (gCurLevel->shop_maxkills + 1);
    killsy = clamp_pile(killsy, range);
    expy = exp * range / (gCurLevel->shop_maxexp + 1);
    expy = clamp_pile(expy, range);
    if (goldy >= expy && goldy >= killsy) {
        if (expy >= killsy) {
            goldi = 0;
            expi = 1;
            killsi = 2;
        } else {
            goldi = 0;
            killsi = 1;
            expi = 2;
        }
    } else if (expy >= goldy && expy >= killsy) {
        if (goldy >= killsy) {
            expi = 0;
            goldi = 1;
            killsi = 2;
        } else {
            expi = 0;
            killsi = 1;
            goldi = 2;
        }
    } else if (goldy >= expy) {
        killsi = 0;
        goldi = 1;
        expi = 2;
    } else {
        killsi = 0;
        expi = 1;
        goldi = 2;
    }
    pile_type[player][goldi] = 0;
    pile_type[player][expi] = 2;
    pile_type[player][killsi] = 1;
    for (i = 0; i < 3; i++) {
        pile_cury[player][i] = PILE_MINY;
    }
    pile_maxy[player][goldi] = goldy;
    pile_maxy[player][expi] = expy;
    pile_maxy[player][killsi] = killsy;
    pile_val[player][goldi] = gold;
    pile_val[player][expi] = exp;
    pile_val[player][killsi] = kills;
    ResolveWorldData(sWorldDataConst);
}

/* Lets the three piles grow, one after the other. Returns 0 at the end. */
static s32 show_piles(s32 player) {
    s32 maxy;
    f32 v;
    void* blit;
    s32 cx = shop_cx[player];
    s32 glow;
    s32 lx = shop_lx[player];
    s32 i;
    s32 y;
    s32 dy = gFrameTicks + (gFrameTicks >> 1);
    s32 growing = 0;
    s32 cury;
    char buf[32];

    for (i = 0; i < 3; i++) {
        blit = misc_blits[player][pile_type[player][i]];
        cury = pile_cury[player][i];
        maxy = pile_maxy[player][i];
        glow = 0;
        if (growing) {
            mbBlitInit3414(blit, 1);
        } else {
            mbBlitInit3414(blit, 0);
            if (cury < maxy) {
                cury += dy;
                if (cury > maxy) {
                    cury = maxy;
                }
                growing = i + 1;
                glow = 1;
            } else {
                cury = maxy;
            }
            v = (f32)cury / 256.0;
            mbBlitCalcY(blit, PILE_BOTY - cury);
            mbBlitProject(blit, 0, cury);
            mbBlitSetupVerts(blit, 0.0f, 1.0f, 0.0f, v);
            pile_cury[player][i] = cury;
        }
        y = pile_ypos[pile_type[player][i]];
        sprintf(buf, "%s: %d", pile_descs[pile_type[player][i]], pile_val[player][i]);
        if (glow) {
            DrawGlowText(0.5f, lx + 16, y, buf);
        } else {
            DrawTextKeepScale(0.5f, lx + 16, y, 6, WHITE, buf);
        }
    }
    y = pile_ypos[3];
    if (!growing) {
        DrawGlowText(0.5f, lx + 32, y, " Continue");
        MBNewTempBlit(lbl_80344E48, lx + 16, y - 3, 20, 20);
    }
    DrawTextKeepScale(0.45f, -cx, 8, 6, 0, "Stats");
    return growing;
}

static void init_show_gold(s32 player) {
    Player* pl = &gPlayers[player];
    s32 i;

    for (i = 0; i < 3; i++) {
        if (pile_type[player][i] == 0) {
            break;
        }
    }
    pile_cury[player][i] = pile_maxy[player][i];
    pile_maxy[player][i] = pl->gold;
}

/* The gold pile next to the list; init_show_gold sets its height. It sinks when the player buys. */
static s32 show_gold(s32 player) {
    Player* pl = &gPlayers[player];
    s32 gold;
    void* blit;
    s32 dy = gFrameTicks + (gFrameTicks >> 1);
    s32 y;
    s32 i;
    f32 v;
    s32 range = PILE_BOTY - PILE_TOPY - PILE_MINY;
    s32 maxy;
    s32 done = 1;

    for (i = 0; i < 3; i++) {
        if (pile_type[player][i] == 0) {
            break;
        }
    }
    blit = misc_blits[player][0];
    if (blit == 0) {
        return 1;
    }
    gold = pl->gold;
    maxy = gold * range / (pile_maxy[player][i] + 1) + PILE_MINY;
    y = pile_cury[player][i];
    if (gold == 0) {
        mbBlitInit3414(blit, 1);
    } else {
        mbBlitInit3414(blit, 0);
        if (maxy < y) {
            y -= dy;
            done = 0;
            if (y < maxy) {
                y = maxy;
            }
        } else {
            y = maxy;
        }
        v = (f32)y / 256.0;
        mbBlitCalcY(blit, PILE_BOTY - y);
        mbBlitProject(blit, 0, y);
        mbBlitSetupVerts(blit, 0.0f, 1.0f, 0.0f, v);
        pile_cury[player][i] = y;
    }
    return done;
}

static void hide_piles(s32 player) {
    if (misc_blits[player][0]) {
        mbBlitInit3414(misc_blits[player][0], 1);
    }
    if (misc_blits[player][1]) {
        mbBlitInit3414(misc_blits[player][1], 1);
    }
    if (misc_blits[player][2]) {
        mbBlitInit3414(misc_blits[player][2], 1);
    }
}

/* The new experience level and attributes. Returns 1 when the player goes on. */
static s32 shop_show_lv(Player* pl, s32 final) {
    s32 lx;
    u8 unused[24];
    f32 fight;
    s32 rx;
    s32 changed;
    s32 cx;
    s32 tens;
    s32 start;
    PlayerSaveAttributes* atts;
    s32 health;
    s32 done;
    f32 armor;
    s32 glow;
    char buf[20];
    f32 scale;
    f32 magic;
    s32 level;
    s32 timer;
    f32 speed;
    char* name;
    s32 old;

    scale = 0.48f;
    atts = &pl->save_backup.atts[pl->character];
    lx = shop_lx[pl->index] + 8;
    rx = shop_lx[pl->index] + 88;
    cx = shop_cx[pl->index];
    timer = pl->field_A6C & 0xFFFF;
    done = 0;
    level = ExpToLevel(atts->exp);
    if (final == 0) {
        if (level == pl->level) {
            return 1;
        }
        glow = 1;
        start = 90;
    } else {
        level = pl->level;
        glow = 0;
        start = 30;
    }
    if (pl->field_A6C == 0) {
        if (final == 0) {
            AudioExp(pl->index, 1);
        }
        pl->field_A6C++;
    }
    if (timer < 0xF000) {
        pl->field_A6C += gFrameTicks;
    }
    sprintf(buf, "Level %d", pl->level);
    if (glow) {
        DrawGlowText(0.75f, -cx, 32, buf);
    } else {
        DrawTextKeepScale(0.75f, -cx, 32, 6, WHITE, buf);
    }
    tens = pl->level / 10;
    if (pl->level == 99) {
        name = GetStringText(21, 0, 0);
    } else if (pl->level < 10) {
        name = GetStringText(23, pl->character, 0);
    } else {
        name = GetStringListText(0, pl->character, tens >> 1, 0);
    }
    DrawTextKeepScale(0.6f, -cx, 64, 6, WHITE, name);

    old = pl->level;
    pl->level = level;
    PlayerUpdateAtts(pl, pl->character, atts);
    fight = pl->att_fight - pl->field_A70;
    armor = pl->att_armor - pl->field_A74;
    magic = pl->att_magic - pl->field_A78;
    speed = pl->att_speed - pl->field_A7C;
    pl->level = old;
    PlayerUpdateAtts(pl, pl->character, 0);

    changed = fight != pl->att_fight;
    if (changed && timer > start && timer < start + 60) {
        DrawGlowText(scale, lx, 96, "Strength");
    } else {
        DrawTextKeepScale(scale, lx, 96, 6, WHITE, "Strength");
    }
    if (changed && timer > start) {
        sprintf(buf, "%d", (s32)pl->att_fight);
        DrawGlowText(scale, rx, 96, buf);
    } else {
        sprintf(buf, "%d", (s32)fight);
        DrawTextKeepScale(scale, rx, 96, 6, WHITE, buf);
    }
    if (changed) {
        start += 60;
    }
    changed = armor != pl->att_armor;
    if (changed && timer > start && timer < start + 60) {
        DrawGlowText(scale, lx, 116, "Armor");
    } else {
        DrawTextKeepScale(scale, lx, 116, 6, WHITE, "Armor");
    }
    if (changed && timer > start) {
        sprintf(buf, "%d", (s32)pl->att_armor);
        DrawGlowText(scale, rx, 116, buf);
    } else {
        sprintf(buf, "%d", (s32)armor);
        DrawTextKeepScale(scale, rx, 116, 6, WHITE, buf);
    }
    if (changed) {
        start += 60;
    }
    changed = magic != pl->att_magic;
    if (changed && timer > start && timer < start + 60) {
        DrawGlowText(scale, lx, 136, "Magic");
    } else {
        DrawTextKeepScale(scale, lx, 136, 6, WHITE, "Magic");
    }
    if (changed && timer > start) {
        sprintf(buf, "%d", (s32)pl->att_magic);
        DrawGlowText(scale, rx, 136, buf);
    } else {
        sprintf(buf, "%d", (s32)magic);
        DrawTextKeepScale(scale, rx, 136, 6, WHITE, buf);
    }
    if (changed) {
        start += 60;
    }
    changed = speed != pl->att_speed;
    if (changed && timer > start && timer < start + 60) {
        DrawGlowText(scale, lx, 156, "Speed");
    } else {
        DrawTextKeepScale(scale, lx, 156, 6, WHITE, "Speed");
    }
    if (changed && timer > start) {
        sprintf(buf, "%d", (s32)pl->att_speed);
        DrawGlowText(scale, rx, 156, buf);
    } else {
        sprintf(buf, "%d", (s32)speed);
        DrawTextKeepScale(scale, rx, 156, 6, WHITE, buf);
    }
    if (changed) {
        start += 60;
    }
    changed = final ? 0 : 1;
    if (changed && timer > start && timer < start + 60) {
        DrawGlowText(scale, lx, 188, "Max");
        DrawGlowText(scale, lx, 204, "Health");
    } else {
        DrawTextKeepScale(scale, lx, 188, 6, WHITE, "Max");
        DrawTextKeepScale(scale, lx, 204, 6, WHITE, "Health");
    }
    if (changed && timer > start) {
        sprintf(buf, "%d", (s32)player_max_health(pl));
        DrawGlowText(scale, rx, 196, buf);
        pl->field_A6C |= 0x10000;
    } else {
        health = player_max_health(pl);
        if (final == 0) {
            health = health - 100.0 * (pl->level - level);
        }
        sprintf(buf, "%d", health);
        DrawTextKeepScale(scale, rx, 196, 6, WHITE, buf);
    }
    if (changed) {
        start += 60;
    }
    if (final == 0) {
        if (pl->level == 25) {
            DrawStringText(-cx, 224, 6, 0xFF80C0, 184, pl->char_type);
        }
        if (pl->level == 50) {
            DrawStringText(-cx, 224, 6, 0xFF80C0, 185, pl->char_type);
        }
    }
    if (timer >= start) {
        done = 1;
    }
    if (done) {
        if (PlayerControl[pl->index].edges & BUTTON_BUY) {
            AudioCursorSelect();
            pl->field_A6C = 0;
            return 1;
        }
        MBNewTempBlit(lbl_80344E48, lx + 8, 280, 16, 16);
        DrawGlowText(0.5f, lx + 32, 280, "Continue");
    }
    DrawTextKeepScale(0.45f, -cx, 8, 6, 0, "Stats");
    return 0;
}

/* The statistics after the last level. Returns 1 when the player goes on. */
static s32 shop_show_final_stats(Player* pl) {
    u8 unused[12];
    s32 timer;
    s32 x;
    s32 lx;
    char buf[36];
    s32 cx;
    s32 y;
    s32 hours;
    s32 done;
    PlayerCharStats* stats;
    f32 scale;
    s32 minutes;
    s32 days;
    f32 playtime;

    scale = 0.48f;
    lx = shop_lx[pl->index] + 8;
    done = 0;
    cx = shop_cx[pl->index];
    timer = pl->field_A6C & 0xFFFF;
    stats = &pl->save.stats[pl->character];
    if (timer < 0xF000) {
        pl->field_A6C += gFrameTicks;
    }
    x = -cx;
    DrawGlowText(0.56f, x, 32, "Final Stats");
    y = 60;
    if (timer > 90 && timer < 150) {
        DrawGlowText(scale, x, y, "Enemies Killed");
    } else {
        DrawTextKeepScale(scale, x, y, 6, WHITE, "Enemies Killed");
    }
    y += 18;
    if (timer > 90) {
        sprintf(buf, "%d", stats->enemies_killed);
        DrawGlowText(scale, x, y, buf);
    }
    y += 20;
    if (timer > 150 && timer < 210) {
        DrawGlowText(scale, x, y, "Generators");
        y += 18;
        DrawGlowText(scale, x, y, "Destroyed");
    } else {
        DrawTextKeepScale(scale, x, y, 6, WHITE, "Generators");
        y += 18;
        DrawTextKeepScale(scale, x, y, 6, WHITE, "Destroyed");
    }
    y += 18;
    if (timer > 150) {
        sprintf(buf, "%d", stats->generators_destroyed);
        DrawGlowText(scale, x, y, buf);
    }
    y += 20;
    if (timer > 210 && timer < 270) {
        DrawGlowText(scale, x, y, "Gold Found");
    } else {
        DrawTextKeepScale(scale, x, y, 6, WHITE, "Gold Found");
    }
    y += 18;
    if (timer > 210) {
        sprintf(buf, "%d", stats->gold_found);
        DrawGlowText(scale, x, y, buf);
    }
    y += 20;
    if (timer > 270 && timer < 330) {
        DrawGlowText(scale, x, y, "Total Playtime");
    } else {
        DrawTextKeepScale(scale, x, y, 6, WHITE, "Total Playtime");
    }
    y += 18;
    playtime = stats->total_playtime;
    days = playtime / 5184000.0;
    playtime -= 5184000.0 * (f32)(s32)(playtime / 5184000.0);
    hours = playtime / 216000.0;
    playtime -= 216000.0 * (f32)(s32)(playtime / 216000.0);
    minutes = playtime / 3600.0;
    if (timer > 270) {
        sprintf(buf, "%d Days", days);
        DrawGlowText(scale, x, y, buf);
        y += 18;
        sprintf(buf, "%d Hours", hours);
        DrawGlowText(scale, x, y, buf);
        y += 18;
        sprintf(buf, "%d Minutes", minutes);
        DrawGlowText(scale, x, y, buf);
    }
    if (timer >= 330) {
        done = 1;
    }
    if (done) {
        if (PlayerControl[pl->index].edges & BUTTON_BUY) {
            AudioCursorSelect();
            pl->field_A6C = 0;
            return 1;
        }
        MBNewTempBlit(lbl_80344E48, lx + 8, 280, 16, 16);
        DrawGlowText(0.5f, lx + 32, 280, "Continue");
    }
    DrawTextKeepScale(0.45f, x, 8, 6, 0, "Stats");
    return 0;
}

/* Runs the shop. Returns 1 or 2 when all players are done. */
s32 do_shop(void) {
    s32 done = 1;
    s32 i;
    s32 loaded;
    s32 leave;
    Player* pl;
    s32 growing = 0;

    loaded = SelectLoadDone();
    if (loaded && shop_did_setup == 0) {
        shop_setup();
    }
    WritePlayerInfo(-1);
    if (!loaded) {
        TransitionBlitShow(0);
        DrawGlowText(1.0f, 340, 260, "Loading...");
        return 0;
    }
    if (lbl_80344C18 == 0) {
        TransitionBlitHide();
        if (gGameBusy != 0 || lbl_80344A28 != 0) {
            done = 0;
        } else {
            pl = gPlayers;
            for (i = 0; i < 4; i++, pl++) {
                if (pl->state != 1 && pl->state != 5) {
                    continue;
                }
                leave = 0;
                LoadPlyrData(i, pl->character, 0);
                switch (pl->field_A64) {
                case 0:
                    top_y[i] = 0;
                    cursor_y[i] = 0;
                    curfreeze[i] = 0;
                    init_piles(i);
                    pl->field_A6C = 0;
                    pl->field_A70 = 0.0f;
                    pl->field_A74 = 0.0f;
                    pl->field_A78 = 0.0f;
                    pl->field_A7C = 0.0f;
                    if (shop_from_menu) {
                        hide_piles(i);
                        init_show_gold(i);
                        pl->field_A64 = 6;
                    } else {
                        pl->field_A64++;
                    }
                    break;
                case 1:
                case 2:
                case 3:
                    if (show_piles(i) == 0) {
                        if (PlayerControl[pl->index].edges & BUTTON_BUY) {
                            AudioCursorSelect();
                            hide_piles(i);
                            pl->field_A64 = 4;
                            pl->field_A6C = 0;
                        }
                    } else {
                        growing = 1;
                    }
                    break;
                case 4:
                    if (shop_show_lv(pl, 0)) {
                        if (lbl_803448C8 == 8 && lbl_803448C4 == 3) {
                            pl->field_A64 = 20;
                        } else {
                            pl->field_A64++;
                        }
                    }
                    break;
                case 5:
                    init_show_gold(i);
                    pl->field_A64++;
                    break;
                case 6:
                    if (shop_from_menu == 2) {
                        remove_shop_player_blits(i);
                        pl->field_A64 = 9;
                        break;
                    }
                    draw_shop_screen(pl);
                    pl->field_A64++;
                    /* fall through */
                case 7:
                    show_gold(i);
                    if (do_shopping(i)) {
                        remove_shop_player_blits(i);
                        pl->field_A64++;
                    }
                    break;
                case 8:
                    if (shop_show_lv(pl, 1)) {
                        pl->field_A64++;
                    }
                    break;
                case 9:
                    if (shop_from_menu == 1) {
                        pl->field_A64 = 100;
                    } else {
                        init_panel_blits(i);
                        AudioTowerFX(2);
                        pl->field_A64++;
                    }
                    break;
                case 10:
                    draw_inventory_panel(i);
                    if (PlayerControl[i].edges & BUTTON_BUY) {
                        AudioCursorSelect();
                        init_inventory_panel(i);
                        pl->field_A64++;
                    }
                    break;
                case 11:
                    if (draw_inventory_panel(i)) {
                        end_inventory_panel(i);
                        pl->field_A64++;
                    }
                    break;
                case 12:
                    pl->field_A64 = 100;
                    break;
                case 20:
                    if (shop_show_final_stats(pl)) {
                        pl->field_A64++;
                    }
                    break;
                default:
                    pl->field_A64 = 100;
                    /* fall through */
                case 100:
                    leave = 1;
                    break;
                }
                if (leave) {
                    pl->state = 5;
                } else {
                    done = 0;
                }
            }
            fn_8009FCA8(growing);
        }
    }
    if (ShowLoading() == 0) {
        if (done) {
            DrawGlowText(1.0f, 340, 260, "Loading...");
        }
        done = 0;
    }
    if (sndFxUpdate(1)) {
        done = 0;
    }
    if (done) {
        AudioStopMusicA();
        if (shop_from_menu == 0) {
            done = 2;
        }
    }
    return done;
}
