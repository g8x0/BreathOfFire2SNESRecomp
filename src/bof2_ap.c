/* Archipelago, the game's side. The protocol and the socket are src/bof2_ap_net.c on a thread of their own;
 * docs/ARCHIPELAGO.md is the player's page.
 *
 * archipelago.ini [Archipelago], written by the launcher: Enabled, Host, Port, Slot, PasswordProtected (DPAPI, this
 *   Windows user, base64) or Password (plain, for tests), DeathLink. Test builds: BOF2_AP="Enabled=on,Host=...,Port=...".
 *
 * PLACES. Location id = BASE + kind << 12 + number, kinds and numbers as in src/bof2_locations.inc. The room says which
 *   of them are its own; until it has answered, all are except the key items. A place of the room shows the name of what
 *   lies there and gives nothing: the server sends every item, ours too. A place that is not the room's keeps its own.
 *     chest $C3:1889, dresser $C3:197F, "will you take it?" $C3:2188 and $C0:8B16, sunken chest $C3:540F, $C3:7164
 *     (letters of the name), $C3:5415 and $C3:5433, key item $C3:B377.
 *   Found places are read from the game's own flags (chests $7E:5630, dressers $7E:5650) twice a second.
 *
 * ITEMS. Item id = BASE + the game's item byte; key items BASE + $100 + number. They go into the bag as the game puts
 *   them there, one at a time, while the player can walk. A full bag waits.
 *
 * KEY ITEMS (the room's option). The five that open the story wait until the game itself has come to the point where it
 *   hands them over; one that arrives earlier is kept aside and says so. The gate behind each only asks "do you have it",
 *   so the story stands still without it and goes on with it (docs/RANDOMIZER.md, "What was proven").
 *
 * WHAT THE SAVE KNOWS. The game copies $7E:5000-5A9F to the battery save as it is, and never uses $5700 on. BLOCK lies
 *   there, so how many items were taken, and which key items wait, is right after every kind of load: battery save,
 *   save state, rewind. Loading an older save brings back what came after it, because its bag went back too.
 *
 * GOAL. Story flag $AD: the last battle won (set only at $C7:ECAD). */
#include "bof2_ap.h"
#include "bof2_ap_net.h"
#include "bof2_ini.h"
#include "bof2_lang.h"
#include "bof2_options.h"
#include "bof2_rando_gen.h"
#include "bof2_toast.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "achievements/snes_ra.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "host_paths.h"
#include "snes/snes.h"
#include "snes_osd.h"
#include "snes_settings_menu.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#endif

static const char kFile[] = "archipelago.ini", kSection[] = "Archipelago", kGame[] = "Breath of Fire II";
enum { BASE = 0x0B2F0000, KEY_ITEM = 0x100, KEYS = 5 };

/* In the order the story uses them. `when` follows "it waits". */
static const struct { uint8 key; const char *name, *when; } kKeys[KEYS] = {
    { 0x03, "D-R-Key", "until the Coliseum's promoter lets you go below" },
    { 0x09, "Royal Ring", "until the Witch's Tower has given up its secret" },
    { 0x0C, "Whale Bell", "until you have met the whale watcher" },
    { 0x12, "Evidence", "until you have opened the box in the Thieves' Tomb" },
    { 0x0F, "Evrai Rx", "until the resistance's healer has made it" },
};

enum { BLOCK = 0x5A40, B_INDEX = 4, B_HELD = 7, B_REACHED = 8, B_GIVEN = 9, B_ROOM = 10, B_SIZE = 16 };

static struct { int on; char host[256]; int port; char slot[64], password[128]; int deathlink; } s_cfg;
static int s_read, s_active, s_n;
static Bof2Loc s_loc[kBof2MostLocs];
static uint8 s_sent[kBof2MostLocs];
static int s_quiet = 1;          /* the next look at the flags tells what was found before: no messages */
static int s_goal;
static char s_root[256];
static uint32 s_room;            /* the room the save folder is for; 0 while no server has ever answered */
static int s_wrong_room;
static int s_fish = -1, s_fishing;

/* ---- settings */

int Bof2ApOn(void)
{
    if (!s_read) {
        char v[1024];
        s_read = 1;
        snprintf(s_cfg.host, sizeof s_cfg.host, "archipelago.gg");
        s_cfg.port = 38281;
        s_cfg.on = Bof2IniGet(kFile, kSection, "Enabled", v, sizeof v) && Bof2IniOn(v);
        if (Bof2IniGet(kFile, kSection, "Host", v, sizeof v) && *v) snprintf(s_cfg.host, sizeof s_cfg.host, "%s", v);
        if (Bof2IniGet(kFile, kSection, "Port", v, sizeof v) && atoi(v) > 0) s_cfg.port = atoi(v);
        if (Bof2IniGet(kFile, kSection, "Slot", v, sizeof v)) snprintf(s_cfg.slot, sizeof s_cfg.slot, "%s", v);
        if (Bof2IniGet(kFile, kSection, "DeathLink", v, sizeof v)) s_cfg.deathlink = Bof2IniOn(v);
#if BOF2_TEST_TOOLS
        const char *e = getenv("BOF2_AP");
        snprintf(v, sizeof v, "%s", e ? e : "");
        for (char *p = strtok(v, ","); p; p = strtok(NULL, ",")) {
            char *eq = strchr(p, '=');
            if (!eq) continue;
            *eq++ = 0;
            if (!strcmp(p, "Enabled")) s_cfg.on = Bof2IniOn(eq);
            if (!strcmp(p, "Host")) snprintf(s_cfg.host, sizeof s_cfg.host, "%s", eq);
            if (!strcmp(p, "Port")) s_cfg.port = atoi(eq);
            if (!strcmp(p, "Slot")) snprintf(s_cfg.slot, sizeof s_cfg.slot, "%s", eq);
            if (!strcmp(p, "DeathLink")) s_cfg.deathlink = Bof2IniOn(eq);
        }
#endif
    }
    return s_cfg.on;
}

/* Read only when the connection starts, and wiped right after. */
static void ReadPassword(char *out, size_t cap)
{
    char v[1024];
    if (Bof2IniGet(kFile, kSection, "Password", out, cap) && *out) return;
    out[0] = 0;
    if (!Bof2IniGet(kFile, kSection, "PasswordProtected", v, sizeof v) || !*v) return;
#ifdef _WIN32
    BYTE raw[1024];
    DWORD n = sizeof raw;
    if (CryptStringToBinaryA(v, 0, CRYPT_STRING_BASE64, raw, &n, NULL, NULL)) {
        DATA_BLOB in = { n, raw }, plain = { 0, NULL };
        if (CryptUnprotectData(&in, NULL, NULL, NULL, NULL, 0, &plain)) {
            if (plain.cbData < cap) { memcpy(out, plain.pbData, plain.cbData); out[plain.cbData] = 0; }
            SecureZeroMemory(plain.pbData, plain.cbData);
            LocalFree(plain.pbData);
        } else fprintf(stderr, "[ap] the stored password cannot be read (saved by another Windows user?)\n");
    }
#else
    /* No DPAPI: the launcher writes base64 of the UTF-8 text (launcher/Dpapi.cs), so it is not readable at a glance;
     * what protects it is the app's private storage. */
    static const char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned acc = 0, bits = 0;
    size_t n = 0;
    for (const char *s = v, *p; *s && (p = strchr(k, *s)) != NULL; s++) {
        acc = acc << 6 | (unsigned)(p - k);
        if ((bits += 6) >= 8) { bits -= 8; if (n + 1 < cap) out[n++] = (char)(acc >> bits & 0xFF); }
    }
    out[n] = 0;
    SecureZeroMemory(v, sizeof v);
#endif
}

/* ---- what the save knows */

static int B16(int at) { return g_ram[BLOCK + at] | g_ram[BLOCK + at + 1] << 8; }
static void SetB16(int at, int v) { g_ram[BLOCK + at] = (uint8)v; g_ram[BLOCK + at + 1] = (uint8)(v >> 8); }
static uint32 SaveRoom(void) { return (uint32)B16(B_ROOM) | (uint32)B16(B_ROOM + 2) << 16; }

/* 1 when this save belongs to this room. A new game has no block yet: it starts at the first item. */
static int SaveReady(void)
{
    static const uint8 kMagic[4] = { 'B', 'A', 'P', '1' };
    static uint32 told;
    if (memcmp(g_ram + BLOCK, kMagic, 4)) {
        memset(g_ram + BLOCK, 0, B_SIZE);
        memcpy(g_ram + BLOCK, kMagic, 4);
    }
    if (!s_room) return 1;
    if (!SaveRoom()) { SetB16(B_ROOM, s_room & 0xFFFF); SetB16(B_ROOM + 2, s_room >> 16); }
    if (SaveRoom() == s_room) return 1;
    if (told != SaveRoom()) Bof2Toast(TOAST_ALERT "Archipelago:" TOAST_PLAIN " this save belongs to another room, so nothing is sent or received");
    told = SaveRoom();
    return 0;
}

/* ---- places and names */

static int64_t LocId(int i) { return BASE + ((int64_t)s_loc[i].kind << 12) + s_loc[i].number; }

static int InRoom(int i)
{
    const int r = Bof2ApNetLocationInRoom(LocId(i));
    return r < 0 ? s_loc[i].kind != kBof2Key : r;
}

static int Find(int chest, int number)
{
    for (int i = 0; i < s_n; i++) {
        const int k = s_loc[i].kind;
        if (s_loc[i].number == number && (chest ? k == kBof2Chest || k == kBof2Sunken : k == kBof2Hidden)) return InRoom(i) ? i : -1;
    }
    return -1;   /* a story item: the game's own */
}

static int FindKey(int key)
{
    for (int i = 0; i < s_n; i++) if (s_loc[i].kind == kBof2Key && s_loc[i].number == key) return i;
    return -1;
}

static int IsOurs(const Bof2ApNetItem *it) { return it->player == Bof2ApNetSlot() && it->item > BASE && it->item < BASE + KEY_ITEM; }

/* The whole name: the room's, else the game's own, else the number. */
static void ItemName(int64_t item, int player, char *out, size_t cap)
{
    if (Bof2ApNetItemName(item, player, out, cap)) return;
    if (Bof2ApNetPlayerGameIs(player, kGame) && item > BASE && item < BASE + KEY_ITEM)
        Bof2RandoItemName(g_snes->cart->rom, g_snes->cart->romImageSize, (uint8)(item - BASE), out, cap);
    else snprintf(out, cap, "item %lld", (long long)item);
}

static const char *PlayerName(int player, char *out, size_t cap)
{
    if (!Bof2ApNetPlayerName(player, out, cap)) snprintf(out, cap, "player %d", player);
    return out;
}

/* Eight letters in the game's own way of shortening: words squeezed together, the later ones without vowels, the first
 * cut to fit ("Vitality Potion" > "VitalPtn"). */
static void ShortName(const char *full, char out[9])
{
    char word[6][24];
    int n = 0;
    size_t rest = 0, k = 0;
    for (const char *p = full; *p && n < 6;) {
        while (*p && !isalnum((unsigned char)*p)) p++;
        size_t len = 0;
        for (; isalnum((unsigned char)*p); p++) if (len + 1 < sizeof word[0]) word[n][len++] = *p;
        if (!len) break;
        word[n][len] = 0;
        word[n][0] = (char)toupper((unsigned char)word[n][0]);
        n++;
    }
    for (int i = 0; i < n; i++) rest += strlen(word[i]);
    if (rest > 8)
        for (int i = 1; i < n; i++) {
            size_t len = 1;
            for (size_t j = 1; word[i][j]; j++) if (!strchr("aeiouAEIOU", word[i][j])) word[i][len++] = word[i][j];
            word[i][len] = 0;
        }
    rest = 0;
    for (int i = 1; i < n; i++) rest += strlen(word[i]);
    if (n && strlen(word[0]) + rest > 8) word[0][rest < 5 ? 8 - rest : 3] = 0;
    for (int i = 0; i < n; i++) for (const char *q = word[i]; *q && k < 8; q++) out[k++] = *q;
    out[k] = 0;
    if (!k) strcpy(out, "Item");
}

/* What the place shows. Our own items by the game's own name. */
static void ShownName(int i, char out[9])
{
    Bof2ApNetItem it;
    char full[96];
    if (!Bof2ApNetScout(LocId(i), &it)) { strcpy(out, "AP Item"); return; }
    if (IsOurs(&it) && !Bof2RandoIsMoney((uint8)(it.item - BASE))) {
        Bof2RandoItemName(g_snes->cart->rom, g_snes->cart->romImageSize, (uint8)(it.item - BASE), full, sizeof full);
        snprintf(out, 9, "%s", full);
        return;
    }
    ItemName(it.item, it.player, full, sizeof full);
    ShortName(full, out);
}

/* Into the text engine's name buffer, as $C3:F8B1 does it. */
static void ShowName(int i)
{
    char name[9];
    ShownName(i, name);
    g_ram[0x6540] = (uint8)strlen(name);
    memcpy(g_ram + 0x6541, name, strlen(name));
}

static uint32 To(uint32 pc24, uint32 target) { return (pc24 & 0xFF0000u) | target; }
static int Dp16(const CpuState *cpu, int at) { const uint32 a = (cpu->D + at) & 0x1FFF; return g_ram[a] | g_ram[a + 1] << 8; }

uint32 Bof2ApChest(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    const int i = Find(1, g_ram[0x0CB5]);
    if (i < 0) return 0;
    ShowName(i);
    return To(pc24, 0x18A3);
}

uint32 Bof2ApDresser(CpuState *cpu, uint32 pc24)
{
    const int i = Find(0, g_snes->cart->rom[0x5B503 + Dp16(cpu, 0x14)]);
    if (i < 0) return 0;
    ShowName(i);
    return To(pc24, 0x1999);
}

static int AskedChest(int object) { return Find(1, g_ram[(object + 0x2F) & 0x1FFF]); }

uint32 Bof2ApAsk(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const int i = AskedChest(Dp16(cpu, 0x14));
    if (i >= 0) ShowName(i);
    return 0;
}

uint32 Bof2ApTake(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    const int i = AskedChest(g_ram[0x12D4] | g_ram[0x12D5] << 8);
    if (i < 0) return 0;
    ShowName(i);
    return To(pc24, 0x8B29);
}

static int SunkenChest(const CpuState *cpu) { return Find(1, g_ram[(Dp16(cpu, 0x17) + 0x0D) & 0x1FFF]); }

uint32 Bof2ApFishName(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    s_fish = SunkenChest(cpu);
    return 0;
}

/* $0000 counts the seven letters down, $0001 is the next one. */
uint32 Bof2ApFishLetter(CpuState *cpu, uint32 pc24)
{
    (void)cpu; (void)pc24;
    if (s_fish < 0) return 0;
    char name[9];
    const int at = 7 - g_ram[0];
    ShownName(s_fish, name);
    if (at >= 0 && at < 7) g_ram[1] = at < (int)strlen(name) ? (uint8)name[at] : 0xFF;
    if (at >= 6) s_fish = -1;
    return 0;
}

/* No look for room in the bag, which waits for ever when there is none. */
uint32 Bof2ApFishRoom(CpuState *cpu, uint32 pc24)
{
    s_fishing = SunkenChest(cpu) >= 0;
    return s_fishing ? To(pc24, 0x541B) : 0;
}

uint32 Bof2ApFishTake(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    return s_fishing ? To(pc24, 0x543F) : 0;
}

/* The game hands over a key item. In a room that shuffles them the place is found and the item comes from the server.
 * Before any server has answered nobody knows: nothing is given now, and KeysFrame makes it good. */
uint32 Bof2ApKeyGive(CpuState *cpu, uint32 pc24)
{
    const uint8 key = (uint8)cpu->A;
    for (int k = 0; k < KEYS; k++) {
        if (kKeys[k].key != key) continue;
        const int i = FindKey(key);
        if (i < 0 || Bof2ApNetLocationInRoom(LocId(i)) == 0 || !SaveReady()) return 0;
        g_ram[BLOCK + B_REACHED] |= (uint8)(1 << k);
        fprintf(stderr, "[ap] story point of %s reached\n", kKeys[k].name);
        return To(pc24, 0xB385);
    }
    return 0;
}

static const uint32 kHooks[] = { 0xC31889, 0xC3197F, 0xC32188, 0xC08B16, 0xC3540F, 0xC37164, 0xC35415, 0xC35433, 0xC3B377 };

/* ---- found places */

static int Found(int i)
{
    const int n = s_loc[i].number;
    if (s_loc[i].kind == kBof2Key) {
        for (int k = 0; k < KEYS; k++) if (kKeys[k].key == n) return g_ram[BLOCK + B_REACHED] >> k & 1;
        return 0;
    }
    return g_ram[(s_loc[i].kind == kBof2Hidden ? 0x5650 : 0x5630) + (n >> 3)] >> (n & 7) & 1;
}

static void ScanPlaces(void)
{
    int64_t ids[kBof2MostLocs];
    int n = 0;
    if (Bof2ApNetLocationInRoom(BASE) < 0) return;   /* the room's list is not there yet */
    for (int i = 0; i < s_n; i++) {
        Bof2ApNetItem it;
        if (s_sent[i] || !Found(i)) continue;
        s_sent[i] = 1;
        if (!InRoom(i)) continue;
        ids[n++] = LocId(i);
        if (!s_quiet && Bof2ApNetScout(LocId(i), &it) && it.player != Bof2ApNetSlot()) {
            char item[96], who[64];
            ItemName(it.item, it.player, item, sizeof item);
            Bof2Toast("Sent " TOAST_ITEM "%s" TOAST_PLAIN " to " TOAST_PLAYER "%s", item, PlayerName(it.player, who, sizeof who));
        }
    }
    s_quiet = 0;
    if (n) { Bof2ApNetCheckLocations(ids, n); fprintf(stderr, "[ap] %d place(s) found\n", n); }
}

/* ---- items coming in */

static int PlayerWalks(void)
{
    static int map = -1, still;
    const int here = g_ram[0x0C99] | g_ram[0x0C9A] << 8;
    if (g_ram[0x0C80] != 2 || g_ram[0x0C81] || g_ram[0x0C86] || g_ram[0x46] != 10 || (g_ram[0x12DE] & 0x80) || here != map) {
        map = here;
        still = 0;
        return 0;
    }
    return ++still >= 30;
}

/* As $C3:B34A and $C3:6D58 do it. 0: the bag is full. */
static int Give(uint8 item)
{
    if (Bof2RandoIsMoney(item)) {
        const uint8 *worth = g_snes->cart->rom + 0x1A0E0 + 2 * (item - 0x53);
        uint32 z = (g_ram[0x504A] | g_ram[0x504B] << 8 | (uint32)g_ram[0x504C] << 16) + (worth[0] | worth[1] << 8);
        if (z > 9999999) z = 9999999;
        g_ram[0x504A] = (uint8)z; g_ram[0x504B] = (uint8)(z >> 8); g_ram[0x504C] = (uint8)(z >> 16);
        return 1;
    }
    for (int a = 0x5060; a < 0x50C0; a += 2)
        if (!g_ram[a]) {
            g_ram[a] = item;
            g_ram[a + 1] = item < 0x5C ? 0x01 : item < 0xB3 ? 0x11 : 0x21;
            return 1;
        }
    return 0;
}

static void GiveKey(int k)
{
    for (int a = 0x50C0; a < 0x50D0; a++) if (g_ram[a] == kKeys[k].key) return;
    for (int a = 0x50C0; a < 0x50D0; a++) if (!g_ram[a]) { g_ram[a] = kKeys[k].key; return; }
}

static int ReleaseKey(void)
{
    uint8 *b = g_ram + BLOCK;
    for (int k = 0; k < KEYS; k++) {
        const int bit = 1 << k, i = FindKey(kKeys[k].key);
        if (!(b[B_REACHED] & bit)) continue;
        /* reached before any server answered, in a room that leaves the key items alone: the game's own item */
        if (!(b[B_GIVEN] & bit) && i >= 0 && Bof2ApNetLocationInRoom(LocId(i)) == 0) {
            b[B_GIVEN] |= (uint8)bit;
            GiveKey(k);
            return 1;
        }
        if (!(b[B_HELD] & bit)) continue;
        b[B_HELD] &= (uint8)~bit;
        b[B_GIVEN] |= (uint8)bit;
        GiveKey(k);
        Bof2Toast(TOAST_ITEM "%s" TOAST_PLAIN " is in your bag now", kKeys[k].name);
        return 1;
    }
    return 0;
}

static void Deliver(void)
{
    static int next, full_told = -1;
    Bof2ApNetItem it;
    if (snes_frame_counter < next && next - snes_frame_counter < 600) return;
    if (ReleaseKey()) { next = snes_frame_counter + 20; return; }
    const int index = B16(B_INDEX);
    if (index >= Bof2ApNetReceivedCount() || !Bof2ApNetReceived(index, &it)) return;
    next = snes_frame_counter + 20;

    char name[96], who[64], from[90] = "";
    const int id = (int)(it.item - BASE);
    ItemName(it.item, Bof2ApNetSlot(), name, sizeof name);
    if (it.player != Bof2ApNetSlot()) snprintf(from, sizeof from, " from " TOAST_PLAYER "%s", PlayerName(it.player, who, sizeof who));
    if (it.item > BASE && id < KEY_ITEM) {
        if (!Give((uint8)id)) {
            if (full_told != index) Bof2Toast("Your bag is full. Make room for " TOAST_ITEM "%s", name);
            full_told = index;
            next = snes_frame_counter + 120;
            return;
        }
        Bof2Toast("Got " TOAST_ITEM "%s" TOAST_PLAIN "%s", name, from);
    } else {
        int k = 0;
        while (k < KEYS && id != KEY_ITEM + kKeys[k].key) k++;
        if (k == KEYS) fprintf(stderr, "[ap] item %lld is not one of this game's; skipped\n", (long long)it.item);
        else if (g_ram[BLOCK + B_REACHED] >> k & 1) {
            g_ram[BLOCK + B_GIVEN] |= (uint8)(1 << k);
            GiveKey(k);
            Bof2Toast("Got " TOAST_ITEM "%s" TOAST_PLAIN "%s", name, from);
        } else {
            g_ram[BLOCK + B_HELD] |= (uint8)(1 << k);
            Bof2Toast("Got " TOAST_ITEM "%s" TOAST_PLAIN "%s" TOAST_PLAIN ". It waits %s", name, from, kKeys[k].when);
        }
    }
    fprintf(stderr, "[ap] item %d of %d: %s\n", index + 1, Bof2ApNetReceivedCount(), name);
    SetB16(B_INDEX, index + 1);
}

/* ---- DeathLink. In battle a member with no HP and the fallen bit ends the battle as any defeat; outside battle nobody
 * can fall, so it waits for the next one. */

static void DeathFrame(void)
{
    static int pending, struck, frames, was;
    static char from[64];
    char source[64], cause[160];
    const int battle = g_ram[0x0C80] == 8, result = battle ? g_ram[0x0FF1] : 0;
    if (Bof2ApNetTakeDeath(source, sizeof source, cause, sizeof cause) && !pending) {
        pending = 1;
        snprintf(from, sizeof from, "%s", source);
        Bof2Toast(TOAST_ALERT "DeathLink" TOAST_PLAIN " from " TOAST_PLAYER "%s" TOAST_PLAIN "%s", from, battle ? "" : ": your party falls in the next battle");
        fprintf(stderr, "[ap] DeathLink from %s (%s)\n", source, cause);
    }
    if (!Bof2ApNetDeathLink()) pending = 0;
    frames = battle ? frames + 1 : 0;
    if (!battle) struck = 0;
    if (pending && frames >= 60 && !result) { pending = 0; struck = 1; }
    if (struck && !result)               /* until the game has seen it: a healing spell may be on its way */
        for (int a = 0x1000; a < 0x1280; a += 0xA0)
            if (g_ram[a]) { g_ram[a + 0x48] = g_ram[a + 0x49] = 0; g_ram[a + 0x44] |= 0x80; }
    /* The two battles of the prologue are lost by the story. */
    if ((result & 0x40) && !(was & 0x40) && !struck && g_ram[0x0CA7] != 1 && g_ram[0x0CA7] != 2 && Bof2ApNetDeathLink()) {
        snprintf(cause, sizeof cause, "%s's party fell in battle", s_cfg.slot);
        Bof2ApNetSendDeath(cause);
        Bof2Toast(TOAST_ALERT "DeathLink" TOAST_PLAIN " sent: your party fell");
    }
    was = result;
}

/* ---- the frame */

static void Hints(void)
{
    Bof2ApNetHint h;
    char item[96], place[128], who[64];
    if (!Bof2ApNetTakeHint(&h)) return;
    ItemName(h.item.item, h.receiver, item, sizeof item);
    if (!Bof2ApNetLocationName(h.item.location, h.item.player, place, sizeof place)) snprintf(place, sizeof place, "place %lld", (long long)h.item.location);
    if (h.receiver == Bof2ApNetSlot() && h.item.player == Bof2ApNetSlot()) Bof2Toast("Hint: your " TOAST_ITEM "%s" TOAST_PLAIN " is at %s", item, place);
    else if (h.receiver == Bof2ApNetSlot()) Bof2Toast("Hint: your " TOAST_ITEM "%s" TOAST_PLAIN " is with " TOAST_PLAYER "%s" TOAST_PLAIN " at %s", item, PlayerName(h.item.player, who, sizeof who), place);
    else Bof2Toast("Hint: " TOAST_PLAYER "%s's " TOAST_ITEM "%s" TOAST_PLAIN " is at %s", PlayerName(h.receiver, who, sizeof who), item, place);
}

static uint32 RoomSum(const char *seed)
{
    uint32 h = 2166136261u;
    for (; *seed; seed++) h = (h ^ (uint8)*seed) * 16777619u;
    return h ? h : 1;
}

static void Connection(void)
{
    static int last = -1;
    char text[160], seed[96];
    const int state = Bof2ApNetStatus(text, sizeof text);
    if (state == last) return;
    if (state == kBof2ApNet_Connected) {
        const int room_dl = Bof2ApNetSlotDeathLink();
        if (Bof2ApNetWaitRoom(0, seed, sizeof seed) && seed[0]) {
            const uint32 room = RoomSum(seed);
            if (!s_room) s_room = room;     /* started without a server: the game played so far goes to this room */
            s_wrong_room = room != s_room;
        }
        if (room_dl >= 0) Bof2ApNetSetDeathLink(room_dl);
        Bof2Toast("Archipelago: connected as " TOAST_PLAYER "%s%s", s_cfg.slot, Bof2ApNetDeathLink() ? TOAST_PLAIN ". " TOAST_ALERT "DeathLink" TOAST_PLAIN " is on" : "");
        if (s_wrong_room) Bof2Toast(TOAST_ALERT "Archipelago:" TOAST_PLAIN " the server has a new room. Restart the game to play in it");
        s_quiet = 1;
        memset(s_sent, 0, sizeof s_sent);
    } else if (state == kBof2ApNet_Refused) Bof2Toast(TOAST_ALERT "Archipelago:" TOAST_PLAIN " %s", text);
    else if (last == kBof2ApNet_Connected) Bof2Toast("Archipelago: connection lost, trying again");
    last = state;
}

void Bof2ApBeforeFrame(void)
{
    if (!s_active) return;
    Connection();
    Hints();
    if ((g_ram[0x0C99] | g_ram[0x0C9A] << 8) == 0x26C) {   /* the title: the next game may be another save */
        s_quiet = 1;
        memset(s_sent, 0, sizeof s_sent);
        return;
    }
    if (s_wrong_room) return;
    DeathFrame();
    if (!s_goal && (g_ram[0x55C0 + (0xAD >> 3)] >> (0xAD & 7) & 1)) {
        s_goal = 1;
        Bof2ApNetGoal();
        Bof2Toast("Your goal is complete");
    }
    if (!PlayerWalks() || !SaveReady()) return;
    if (snes_frame_counter % 30 == 0) ScanPlaces();
    Deliver();
}

void Bof2ApOnStateLoaded(void)
{
    s_quiet = 1;
    memset(s_sent, 0, sizeof s_sent);
}

void Bof2ApOnShutdown(void) { if (s_active) Bof2ApNetStop(); }

/* ---- the Esc menu */

static int s_wanted;
static int Zero(void *ud) { (void)ud; return 0; }
static int OnGet(void *ud) { (void)ud; return s_wanted; }
static int OnRunning(void *ud) { (void)ud; return s_cfg.on; }
static int Off(void *ud) { (void)ud; return !s_active; }
static int Resting(void *ud) { (void)ud; return !Bof2StockCode(); }   /* launcher/Conflicts.cs says the same */
static void NotSaved(void) { snes_osd_push("Setting could not be saved", 4000); }

static void OnSet(void *ud, int v)
{
    if (Resting(ud)) return;
    s_wanted = v;
    if (!Bof2IniSet(kFile, kSection, "Enabled", v ? "on" : "off")) NotSaved();
}

static int DeathGet(void *ud) { (void)ud; return s_active ? Bof2ApNetDeathLink() : s_cfg.deathlink; }

static void DeathSet(void *ud, int v)
{
    (void)ud;
    s_cfg.deathlink = v;
    if (s_active) Bof2ApNetSetDeathLink(v);
    if (!Bof2IniSet(kFile, kSection, "DeathLink", v ? "on" : "off")) NotSaved();
}

static void StatusText(void *ud, int v, char *out, size_t cap)
{
    char s[160] = "Off";
    (void)ud; (void)v;
    if (s_active) Bof2ApNetStatus(s, sizeof s);
    else if (s_cfg.on) snprintf(s, sizeof s, "Off: see the log");
    for (char *p = s; *p; p++) *p = (char)toupper((unsigned char)*p);
    snprintf(out, cap, "%.36s", s);
}

static void ItemsText(void *ud, int v, char *out, size_t cap)
{
    (void)ud; (void)v;
    if (s_active) snprintf(out, cap, "%d OF %d", B16(B_INDEX) < Bof2ApNetReceivedCount() ? B16(B_INDEX) : Bof2ApNetReceivedCount(), Bof2ApNetReceivedCount());
    else snprintf(out, cap, "-");
}

static void MenuRows(void)
{
    enum { WANTED = 5 };
    const int before = snes_settings_menu_count(), page = snes_settings_menu_new_page();
    s_wanted = s_cfg.on;
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Page, .label = "ARCHIPELAGO", .target = page,
        .help = "Play a multiworld with others. Server, slot and password are set in the launcher." });
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Info, .label = "STATUS", .get = Zero, .value_text = StatusText, .page = page });
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Info, .label = "ITEMS TAKEN", .get = Zero, .value_text = ItemsText, .page = page });
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Toggle, .label = "ARCHIPELAGO", .get = OnGet, .set = OnSet,
        .running = OnRunning, .restart = 1, .dimmed = Resting, .page = page, .help = Resting(NULL) ? "Off in this language. Archipelago works in the original English and Spanish." : "On: the room places the items and has its own saves. The randomizer is then off." });
    snes_settings_menu_add(&(SnesSettingItem){ .kind = kSnesSetting_Toggle, .label = "DEATHLINK", .get = DeathGet, .set = DeathSet, .dimmed = Off, .page = page,
        .help = "When your party falls, everyone with DeathLink falls, and the other way round. Outside battle it waits for your next one. The room's own option decides when you connect." });
    const int added = snes_settings_menu_count() - before;
    fprintf(stderr, "[ap] menu rows %d of %d\n", added, (int)WANTED);
}

/* ---- start */

static void Clean(const char *in, char *out, size_t cap)
{
    size_t n = 0;
    for (; *in && n + 1 < cap; in++) out[n++] = isalnum((unsigned char)*in) || *in == '-' || *in == '_' ? *in : '_';
    out[n] = 0;
}

static int TextFile(const char *leaf, char *text, size_t cap, int write)
{
    char path[1024];
    FILE *f = snesrecomp_exe_dir_path(leaf, path, sizeof path) ? fopen(path, write ? "wb" : "rb") : NULL;
    if (!f) return 0;
    if (write) fprintf(f, "%s\n", text);
    else { if (!fgets(text, (int)cap, f)) text[0] = 0; text[strcspn(text, "\r\n")] = 0; }
    fclose(f);
    return text[0] != 0;
}

static void Fail(const char *why)
{
    fprintf(stderr, "[ap] off: %s\n", why);
    snes_osd_push(why, 8000);
}

void Bof2ApOnMachineReady(void)
{
    Bof2ApOn();
    MenuRows();
    if (!s_cfg.on) return;
    if (!s_cfg.slot[0]) { Fail("Archipelago is off: no slot name is set in the launcher"); return; }
    if (!Bof2StockCode()) { Fail("Archipelago is off: this translation changes the game's program. Play in English to use it"); return; }
    s_n = Bof2RandoLocate(g_snes->cart->rom, g_snes->cart->romImageSize, s_loc, kBof2MostLocs);
    if (s_n < 0) { s_n = 0; Fail("Archipelago is off: it needs the original English game or a translation of it"); return; }
    int n = 0;
    int64_t ids[kBof2MostLocs];
    for (int i = 0; i < s_n; i++) if (!s_loc[i].fixed) { s_loc[n] = s_loc[i]; ids[n] = LocId(n); n++; }
    s_n = n;

    char slot[64], seed[96] = "", clean[96], last[128];
    const char *base = RtlSaveBaseRoot();
    Bof2ApNetConfig nc = { .port = s_cfg.port, .version = { 0, 6, 8 }, .deathlink = s_cfg.deathlink };
    snprintf(nc.host, sizeof nc.host, "%s", s_cfg.host);
    snprintf(nc.slot, sizeof nc.slot, "%s", s_cfg.slot);
    snprintf(nc.game, sizeof nc.game, "%s", kGame);
    snprintf(last, sizeof last, "%s/ap", base);
    Bof2MakeFolders(last);
    snprintf(last, sizeof last, "%s/ap/uuid.txt", base);
    if (!TextFile(last, nc.uuid, sizeof nc.uuid, 0)) { Bof2RandomLetters(nc.uuid, 32); TextFile(last, nc.uuid, sizeof nc.uuid, 1); }
    ReadPassword(nc.password, sizeof nc.password);
    Bof2ApNetSetScoutList(ids, s_n);
    Bof2ApNetStart(&nc);
    SecureZeroMemory(nc.password, sizeof nc.password);

    /* The save folder belongs to the room. Without an answer the last room of this slot goes on. */
    Clean(s_cfg.slot, slot, sizeof slot);
    snprintf(last, sizeof last, "%s/ap/last-%s.txt", base, slot);
    if (Bof2ApNetWaitRoom(5000, seed, sizeof seed) && seed[0]) TextFile(last, seed, sizeof seed, 1);
    else {
        TextFile(last, seed, sizeof seed, 0);
        fprintf(stderr, "[ap] no answer from the server yet: %s\n", seed[0] ? "going on with the last room" : "a room without a name");
    }
    if (seed[0]) s_room = RoomSum(seed);
    Clean(seed[0] ? seed : "offline", clean, sizeof clean);
    snprintf(s_root, sizeof s_root, "%s/ap/%s-%s", base, clean, slot);
    Bof2MakeFolders(s_root);
    if (!RtlSetSaveBaseRoot(s_root)) { Fail("Archipelago is off: its save folder cannot be used"); Bof2ApNetStop(); return; }
    SnesRa_SetBlocked("Achievements are off in an Archipelago game");
    for (size_t i = 0; i < sizeof kHooks / sizeof kHooks[0]; i++) Bof2Arm(kHooks[i], 1);
    Bof2ToastStart();
    s_active = 1;
    fprintf(stderr, "[ap] %d places, saves in %s\n", s_n, s_root);
}
