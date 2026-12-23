/* Keep the bag in order: does what the item menu's "Clean" does, whenever the menu, a shop or a battle opens.
 *
 * Same order and same stacks as the game's routine ($C3:7EBD): by item number, empty places last, items that stack
 * (record +$0C bit 0 clear, and no mark in the count's upper half) put together nine to a place. It runs at the frame
 * the screen changes, before any list of the bag has been made. */
#include "bof2_lang.h"
#include "bof2_options.h"

#include <string.h>

#include "common_rtl.h"
#include "snes/snes.h"

extern Snes *g_snes;

enum { MODE = 0x0C80, FIELD = 2, MENU = 6, BATTLE = 8, SCREEN = 0x0D96, SHOP = 0x263, BAG = 0x5060, SLOTS = 48 };

static void Sort(void)
{
    uint8 in[SLOTS][2], out[SLOTS][2];
    int n = 0;
    memcpy(in, g_ram + BAG, sizeof in);
    memset(out, 0, sizeof out);
    for (int id = 1; id < 256; id++) {
        const int stacks = !(g_snes->cart->rom[0x70000 + 16 * id + 12] & 1);
        int many = 0;
        for (int i = 0; i < SLOTS; i++) {
            if (in[i][0] != id || !in[i][1]) continue;
            if (stacks && !(in[i][1] & 0xF0)) many += in[i][1];
            else { out[n][0] = (uint8)id; out[n++][1] = in[i][1]; }
        }
        for (; many > 0; many -= 9) { out[n][0] = (uint8)id; out[n++][1] = (uint8)(many > 9 ? 9 : many); }
    }
    memcpy(g_ram + BAG, out, sizeof out);
}

static int s_was = -1;

/* A save state can put us into the middle of a menu whose lists are made: look on for a frame first. */
void Bof2BagOnStateLoaded(void) { s_was = -1; }

void Bof2BagAfterFrame(void)
{
    const int mode = g_ram[MODE], shop = (g_ram[SCREEN] | g_ram[SCREEN + 1] << 8) == SHOP;
    const int now = mode == BATTLE ? 3 : shop ? 2 : mode == MENU ? 1 : 0;
    if (now && s_was == 0 && g_bof2_opt[OPT_BAG]) Sort();   /* the bag and the items' table are the same in every translation */
    s_was = now;
}
