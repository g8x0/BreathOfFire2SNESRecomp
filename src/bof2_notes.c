/* Better descriptions: the help lines of spells and equipment say what the thing does.
 *
 * Attack spells say element, power and target instead of a poetic name ("Fire power 25, one foe"), the dragon spells
 * get the lines the game has for them but never shows in the list, and accessories and gear whose bonus the game
 * never mentions name it. Everything comes from the game's own data: the power from the spell's effect routine
 * ($C2:57C5 jumps through $C0:CC7A), element and target from the spell's record, the bonuses from the table at
 * ROM $3BAF9 that the stat code reads, and the rest from the battle code (named at each line).
 *
 * The game's own text routine writes the lines, so they are right in the menu, in shops and in battle. Text lives in
 * four banks and $E2:DDF2 says at which message number the next bank starts. The new lines need room in the bank of
 * the item texts, which is full: its last 16 messages move to the free end of the next bank. */
#include "bof2_notes.h"

#include <stdio.h>
#include <string.h>

#include "bof2_options.h"
#include "bof2_romedit.h"

enum {
    BANKS = 0x22DDF2, POINTERS = 0x22E000, TEXT = 0x2B0000, NEXT = 0x2C0000,
    FIRST = 0xD60, LAST = 0xD70, ROOM = 0xF9CA, TAIL = 0xFFD9, NEW_HOME = 0xB000,   /* what moves, and where to */
    SPELL = 0x584F0, ITEM = 0x70000, EFFECT = 0xCC7A, BONUS_ID = 0x3BAF9, BONUS = 0x3BB10, BONUSES = 22,
    SPARE = 0xA15, SPARES = 20, WIDTH = 28
};

static uint16 W(const uint8 *p) { return (uint16)(p[0] | p[1] << 8); }
static void Put(uint8 *p, unsigned v) { p[0] = (uint8)v; p[1] = (uint8)(v >> 8); }

/* Message numbers for new lines: 15 with nothing but blanks that no code asks for, and the old lines of items that all get
 * a new one: $4B, $3F, $40, then $41, $42 and $44 together, and last $50, which has a new one only with DeGear. */
static unsigned Spare(int i)
{
    static const uint16 kOld[] = { 0xA29, 0xA57, 0xAFC, 0xAFD, 0xA26 };
    return i < 15 ? SPARE + i : kOld[i - 15];
}

static unsigned s_at;   /* next free byte in TEXT */
static int s_spare;

/* Write a line and point message `id` at it. 1 ends a message, $FF is a space. The text routine never looks at the
 * width: letter 29 lands on the box's right border, and in battle the picture goes black for good. */
static void Line(uint8 *rom, unsigned id, const char *text)
{
    if (strlen(text) > WIDTH) { fprintf(stderr, "[notes] ERROR: too long: \"%s\"\n", text); return; }
    if (s_at + strlen(text) + 1 > 0x10000) { fprintf(stderr, "[notes] ERROR: no room for \"%s\"\n", text); return; }
    Put(rom + POINTERS + 2 * id, s_at);
    for (; *text; text++)
        rom[TEXT + s_at++] = (uint8)(*text == ' ' ? 0xFF : *text == '.' ? 0x2D : *text == ',' ? 0x3B : *text);
    rom[TEXT + s_at++] = 1;
}

static unsigned Message(const uint8 *record) { return W(record + 10) & 0xFFF; }
static void SetMessage(uint8 *record, unsigned id) { Put(record + 10, (W(record + 10) & 0xF000) | id); }

/* An item's line gets a number of its own: the old one may be shared. */
static void ItemLine(uint8 *rom, unsigned item, const char *text)
{
    static char s_said[SPARES][32];
    for (int i = 0; i < s_spare; i++)
        if (!strcmp(s_said[i], text)) { SetMessage(rom + ITEM + 16 * item, Spare(i)); return; }
    if (s_spare == SPARES) { fprintf(stderr, "[notes] ERROR: no number for \"%s\"\n", text); return; }
    snprintf(s_said[s_spare], sizeof s_said[0], "%s", text);
    Line(rom, Spare(s_spare), text);
    SetMessage(rom + ITEM + 16 * item, Spare(s_spare++));
}

static void Spells(uint8 *rom)
{
    static const struct { uint8 bit; const char *name; } kElement[] = {
        { 0x02, "Fire" }, { 0x04, "Thunder" }, { 0x08, "Ice" }, { 0x10, "Wind" }, { 0x40, "Earth" } };
    for (unsigned id = 1; id < 0x30; id++) {
        uint8 *s = rom + SPELL + 16 * id;
        const uint8 *code = rom + 0x20000 + (uint16)(W(rom + EFFECT + 2 * id) + 1);
        if (code[0] != 0xA9 || code[3] != 0x4C || W(code + 4) != 0x4C0B) continue;   /* LDA #power : JMP damage */
        const char *element = NULL;
        for (int i = 0; i < 5; i++) if (s[12] & kElement[i].bit) element = kElement[i].name;
        if (!element) continue;
        char text[40];
        snprintf(text, sizeof text, "%s power %d, %s", element, W(code + 1), s[13] & 0x20 ? "all foes" : "one foe");
        Line(rom, Message(s), text);
    }
    /* Ryu's dragons: "Use this during the fight." for each. The game has a line for every breath under these numbers
     * but never shows it in the list, and in battle its last words run together ("electricityAll"). */
    static const char *const kBreath[7] = { "Breath of fire, one foe", "Breath of ice, one foe", "Breath of thunder, one foe",
        "Breath of fire, all foes", "Breath of ice, all foes", "Breath of thunder, all foes", "Supreme breath, all foes" };
    for (unsigned id = 0x30; id <= 0x36; id++) {
        uint8 *s = rom + SPELL + 16 * id;
        if (Message(s) != 0xA02) continue;
        SetMessage(s, 0xA80 + id - 0x30);
        Line(rom, 0xA80 + id - 0x30, kBreath[id - 0x30]);
    }
}

static void Items(uint8 *rom)
{
    static const char *const kStat[5] = { "Off.", "Def.", "Vigor", "Wisdom", "Luck" };
    for (int i = 0; i < BONUSES; i++) {
        const uint8 *b = rom + BONUS + 5 * i;
        char text[32] = "";
        int stats = 0, at = 0;
        for (int k = 0; k < 5; k++) if (b[k]) { stats++; at = k; }
        if (stats == 1) snprintf(text, sizeof text, "%s up %d", kStat[at], b[at]);
        else if (stats == 4 && !b[0] && b[1] == b[2] && b[2] == b[3] && b[3] == b[4])
            snprintf(text, sizeof text, "All but Off. up %d", b[1]);
        if (*text) ItemLine(rom, rom[BONUS_ID + i], text);
    }
    /* Sudden death: the chance in $C2:46DB is halved for $41 and half as much again for $42. $C2:58B1 never lets it
     * hit the wearer of $4B, and $C2:5C91 never turns that one into a zombie. */
    const int de = g_bof2_opt[OPT_DE_GEAR];    /* these three do something else then (bof2_definitive.c) */
    ItemLine(rom, 0x41, de ? "No sudden death" : "Halves sudden death");
    ItemLine(rom, 0x44, "You meet more enemies");      /* $C3:2794; the original only asks "something strange?" */
    ItemLine(rom, 0x42, "Sudden death more likely");
    ItemLine(rom, 0x4B, de ? "Halves spells of an element" : "No sudden death, no zombie");
    if (de) ItemLine(rom, 0x50, "Halves AP costs");
}

static void Fill(uint8 *rom, uint32 size)
{
    if (!g_bof2_opt[OPT_NOTES] || size < 0x2D0000) return;
    /* Only on the text the addresses were read from; a translation keeps its own. */
    unsigned free_room = 0;
    for (unsigned i = NEW_HOME; i < NEW_HOME + TAIL - ROOM; i++) free_room |= rom[NEXT + i];
    if (W(rom + BANKS + 4) != LAST || W(rom + POINTERS + 2 * FIRST) != ROOM || free_room || rom[TEXT + TAIL - 1] != 1
        || W(rom + POINTERS + 2 * 0xA43) != 0x4352 || W(rom + POINTERS + 2 * SPARE) != 0x40FA) {
        fprintf(stderr, "[notes] this ROM has other texts; descriptions left alone\n");
        return;
    }
    memcpy(rom + NEXT + NEW_HOME, rom + TEXT + ROOM, TAIL - ROOM);
    for (unsigned id = FIRST; id < LAST; id++) Put(rom + POINTERS + 2 * id, W(rom + POINTERS + 2 * id) - ROOM + NEW_HOME);
    Put(rom + BANKS + 4, FIRST);
    s_at = ROOM;
    s_spare = 0;
    Spells(rom);
    Items(rom);
}

void Bof2NotesStart(void) { Bof2RomEditAdd(Fill); }
