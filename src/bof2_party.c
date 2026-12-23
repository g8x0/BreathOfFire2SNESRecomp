/* Change party on the way: the original's own party screen (the one Township and the Dragon Gods' keepers open),
 * at the press of a button on the field, almost anywhere.
 *
 * The button is the player's own (config.ini [Controller] Action2Key / Action2Pad: E and L3), never one of the
 * game's; with the third choice Start, which the original does not use while walking, opens it as well.
 *
 * $C3:24E9 is where a standing leader's buttons are read, and where X opens the menu by writing 3 to $0C86. The hook
 * there writes 5, the party screen, the same way. $1CCE is 0 when the original opens that screen; 1 here means "ours",
 * so that B with nothing left to take back leaves the party as it was. The original has no way out of the screen.
 *
 * Refused, with a message that says why, where the story needs who is there: fewer than five members joined, a party of fewer than four or with a
 * guest, before Township has its first house, and the places the Definitive Edition refuses as well. */
#include "bof2_party.h"
#include "bof2_options.h"
#include "bof2_toast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "host_paths.h"
#include "runner_input.h"

enum { OFF, BUTTON, BUTTON_AND_START };
enum { HOOK_BUTTONS = 0xC324E9, TAKEN = 0x2529 /* SEC ; RTS */, HOOK_BACK = 0xC38DAB, BACK_DONE = 0x8DB5 /* RTS */, STATE_CLOSE = 6,
       REQUEST = 0x0C86, PARTY_SCREEN = 5, OPENED_BY = 0x1CCE, OURS = 1, MAP = 0x0C99, NO_MENU = 0x12DD,
       PARTY = 0x5050, PICKED = 0x5054, PRESSED = 0x0CAE, START = 0x01,
       RECORDS = 0x51E0, RECORD = 0x40, MEMBERS = 9, TOWNSHIP = 0x55C6, ACTION2 = 0x2000, SELECT = 0x0004 };

static int s_wanted;   /* frames a press is still good for: a step takes 8 to 16 */

/* Why the party screen stays shut now; NULL when it may open. */
static const char *Refused(const uint8 *ram)
{
    static const char kStory[] = "Change party: not here, the story needs the members you have now";
    static const uint16 kNot[] = { 0x02, 0x0F, 0x17, 0x1D, 0x5D, 0x5E, 0x9E, 0x9F, 0xF5, 0x115, 0x1C1 };
    const unsigned map = ram[MAP] | ram[MAP + 1] << 8;
    int joined = 0;
    for (size_t i = 0; i < sizeof kNot / sizeof kNot[0]; i++) if (map == kNot[i]) return kStory;
    for (int m = 0; m < MEMBERS; m++) {
        const uint8 *r = ram + RECORDS + RECORD * m;
        if (!(r[4] & 0x80)) joined++;
    }
    if (joined < 5) return "Change party opens when five members have joined and you have a home in Township";
    if (!ram[TOWNSHIP]) return "Change party opens when you have a home in Township";
    for (int i = 0; i < 4; i++)     /* the first four records are the party */
        if (ram[PARTY + i] >= MEMBERS || (ram[RECORDS + RECORD * i + 4] & 0x80)) return kStory;
    return NULL;
}

int Bof2PartyAllowed(const uint8 *ram) { return !Refused(ram); }

uint32 Bof2PartyButton(CpuState *cpu, uint32 pc24)
{
    uint8 *ram = cpu->ram;
    int want = s_wanted > 0;
    if (g_bof2_opt[OPT_PARTY] == BUTTON_AND_START && (ram[PRESSED] & START)) want = 1;
    if (!want) return 0;
    s_wanted = 0;
    if (ram[NO_MENU] & 0x10) return 0;
    const char *why = Refused(ram);
    if (why) { Bof2Toast("%s", why); return 0; }
    ram[OPENED_BY] = OURS;
    ram[REQUEST] = PARTY_SCREEN;
    return (pc24 & 0xFF0000u) | TAKEN;
}

/* B when only the members who must stay are picked: the original buzzes. */
uint32 Bof2PartyBack(CpuState *cpu, uint32 pc24)
{
    uint8 *ram = cpu->ram;
    if (ram[OPENED_BY] != OURS) return 0;
    memcpy(ram + PICKED, ram + PARTY, 4);
    ram[(uint16)cpu->D] = STATE_CLOSE;     /* what the last page's End does */
    ram[(uint16)(cpu->D + 1)] = ram[(uint16)(cpu->D + 2)] = 0;
    return (pc24 & 0xFF0000u) | BACK_DONE;
}

void Bof2PartyInputs(uint32_t human)
{
    static uint16 held;
    const uint16 seat = SnesInputSeat(human, 0), now = (seat & SELECT) ? 0 : seat & ACTION2;   /* Select+L3 can be the rewind or settings gesture */
    if (s_wanted > 0) s_wanted--;
    if (now && !held && g_bof2_opt[OPT_PARTY] != OFF) s_wanted = 20;
    held = seat & ACTION2;
}

#if BOF2_TEST_TOOLS
void Bof2PartyTestPress(void) { if (g_bof2_opt[OPT_PARTY] != OFF) s_wanted = 20; }
#endif

void Bof2PartyApply(void)
{
    s_wanted = 0;
    Bof2Arm(HOOK_BUTTONS, g_bof2_opt[OPT_PARTY] != OFF);
    Bof2Arm(HOOK_BACK, g_bof2_opt[OPT_PARTY] != OFF);
}

/* A key that config.ini does not name gets its default; one the player cleared (0, or -1 for a pad) stays cleared. */
static int Named(const char *text, const char *key)
{
    const size_t n = strlen(key);
    for (const char *p = text; p && *p; p = strchr(p, '\n'), p = p ? p + 1 : NULL) {
        while (*p == ' ' || *p == '\t') p++;
        if (!_strnicmp(p, key, n) && (p[n] == ' ' || p[n] == '\t' || p[n] == '=')) return 1;
    }
    return 0;
}

void Bof2PartyAfterConfig(void)
{
    enum { KEY_E = 8 /* SDL_SCANCODE_E */, PAD_L3 = 8 /* SDL's left stick button + 1 */ };
    char path[1100], *text = NULL;
    FILE *f = snesrecomp_exe_dir_path("config.ini", path, sizeof path) ? fopen(path, "rb") : NULL;
    if (f) {
        fseek(f, 0, SEEK_END);
        const long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (size > 0 && (text = (char *)malloc((size_t)size + 1)) != NULL) text[fread(text, 1, (size_t)size, f)] = 0;
        fclose(f);
    }
    if (!Named(text, "Action2Key") && !g_config.input_action_key[1]) g_config.input_action_key[1] = KEY_E;
    if (!Named(text, "Action2Pad") && !g_config.input_action_pad[1]) g_config.input_action_pad[1] = PAD_L3;
    free(text);
}
