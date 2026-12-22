#ifndef BOF2_BALANCE_H
#define BOF2_BALANCE_H
/* The Definitive Edition's numbers as switches (src/bof2_balance.c); bof2_balance_data.c is generated. */
#include "types.h"

enum { BALANCE_ENEMIES, BALANCE_ITEMS, BALANCE_SPELLS, BALANCE_LEARN, BALANCE_START, BALANCE_LEVELS, BALANCE_DROPS,
       BALANCE_SHOPS, BALANCE_ELEMENTS, BALANCE_STATUS, BALANCE_SKILLS, BALANCE_COUNT };

typedef struct Bof2BalanceRun { uint32 at; uint8 length, kind; } Bof2BalanceRun;      /* at: offset in the image */
typedef struct Bof2BalanceOp { uint32 pc24; uint16 value; uint8 kind; } Bof2BalanceOp;

extern const Bof2BalanceRun kBof2BalanceRuns[];
extern const unsigned kBof2BalanceRunCount;
extern const uint8 kBof2BalanceWas[], kBof2BalanceNow[];
extern const Bof2BalanceOp kBof2BalanceOps[];
extern const unsigned kBof2BalanceOpCount;

typedef struct Bof2Name { uint32 at; uint8 was[8], now[8]; } Bof2Name;                /* bof2_names_data.c */
extern const Bof2Name kBof2Names[];
extern const unsigned kBof2NameCount;

int Bof2BalanceOn(int kind);            /* the numbers in the loaded image are the Definitive Edition's */
/* Experience a member needs to leave `level` (1-98), on either curve. */
uint32 Bof2BalanceExp(int definitive, int member, int level);

#endif
