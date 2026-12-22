#ifndef BOF2_STATS_H
#define BOF2_STATS_H
/* Members' stats worked out by the port (src/bof2_stats.c). */
#include "types.h"

typedef struct Bof2Stats { uint16 attack, defence, agility; uint8 wisdom, luck; } Bof2Stats;

void Bof2StatsOf(const uint8 *ram, const uint8 *record, Bof2Stats *stats);
void Bof2StatsBeforeFrame(void);

#endif
