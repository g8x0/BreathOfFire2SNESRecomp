/* What this game adds to a player's problem report (snesrecomp/docs/PROBLEM_REPORTS.md): where they were, in words. The
 * rest of the report, its panel, F9 and its two rows in the Esc menu are the engine's. */
#include "bof2_report.h"

#include <stdio.h>

#include "bof2_ap.h"
#include "bof2_lang.h"
#include "bof2_rando.h"
#include "common_rtl.h"
#include "problem_report.h"

static unsigned Word(const uint8 *p) { return p[0] | (unsigned)p[1] << 8; }

static void Extra(SnesReport *report)
{
    enum { MODE = 0x0C80, STORY = 0x0C8C, SUB = 0x0C90, MAP = 0x0C99, FORMATION = 0x0CA7, X = 0x0E50, Y = 0x0E51,
           PARTY = 0x5050, RECORDS = 0x51E0, RECORD = 0x40, MEMBERS = 9, BATTLE = 8 };
    char text[1024], fight[32] = "";
    if (g_ram[MODE] == BATTLE) snprintf(fight, sizeof fight, ", battle, formation %02X", g_ram[FORMATION]);
    int n = snprintf(text, sizeof text,
                     "map %03X at %02X,%02X\nmode %02X%s\nstory: chapter %X, stage %X, step %X, sub %X\n"
                     "language %s\nArchipelago %s, randomizer %s\nparty:\n",
                     Word(g_ram + MAP), g_ram[X], g_ram[Y], g_ram[MODE], fight,
                     g_ram[STORY], g_ram[STORY + 1], g_ram[STORY + 2], g_ram[SUB],
                     Bof2LangCode(), Bof2ApOn() ? "on" : "off", Bof2RandoOn() ? "on" : "off");
    for (int i = 0; i < 4; i++) {
        const unsigned who = g_ram[PARTY + i];
        if (who >= MEMBERS) continue;
        const uint8 *r = g_ram + RECORDS + RECORD * who;
        n += snprintf(text + n, sizeof text - (size_t)n, "  member %u: level %u, HP %u/%u, AP %u/%u\n",
                      who, r[7], Word(r + 8), Word(r + 10), Word(r + 12), Word(r + 14));
    }
    snes_report_add_text(report, "where.txt", text);
}

const SnesProblemReportTitle kBof2Report = {
    .send_to = "the Issues page of this game on GitHub",
    .note = "Attach it to a new issue there and say what happened. Anyone can download a file attached to an issue.",
    .extra = Extra,
};
