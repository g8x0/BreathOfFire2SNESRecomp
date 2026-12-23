#ifndef BOF2_FIELDGUIDE_H
#define BOF2_FIELDGUIDE_H
/* The Field Guide (docs/FIELD_GUIDE.md): bof2_fieldguide.c records what the player has seen and keeps it with each
 * save; bof2_fieldguide_ui.c is the panel and the map window; bof2_gamedata.c reads the game's own data. */
#include "mod_hook.h"
#include "bof2_gamedata.h"

union SDL_Event;
struct SaveLoadInfo;
struct SnesSecondaryView;

/* ---- host wiring (main.c, game_rtl.c) */
void Bof2GuideAfterConfig(void);                          /* the pad button's default */
void Bof2GuideOnMachineReady(void);
void Bof2GuideApply(void);                                /* the options changed */
void Bof2GuideAfterFrame(void);
void Bof2GuideOnStateLoaded(void);
int Bof2GuideHandleEvent(const union SDL_Event *event);
uint32_t Bof2GuideTitleInputs(uint32_t human);
void Bof2GuideFrameWidth(int width);                      /* the game picture's width: the panel grows with it */
int Bof2GuideSecondaryView(const uint8_t *field, int width, int height, unsigned index, int dw, int dh,
                           struct SnesSecondaryView *out);
void Bof2GuideStateSave(struct SaveLoadInfo *sli);
void Bof2GuideStateLoad(struct SaveLoadInfo *sli, uint32_t version);
bool Bof2GuideStatePreflight(const void *data, size_t size);
void Bof2GuideOpenAction(void *ud);                       /* the Esc row */
extern const char *const kBof2GuideKeys[6];
uint32 Bof2GuideSlotLoaded(CpuState *cpu, uint32 pc24);   /* mod_hook callbacks, recomp/bankc0.cfg */
uint32 Bof2GuideSlotSaved(CpuState *cpu, uint32 pc24);
uint32 Bof2GuideNewGame(CpuState *cpu, uint32 pc24);
#if BOF2_TEST_TOOLS
void Bof2GuideTest(const char *args, char *out, size_t cap);
#endif

/* ---- the record */
enum { FG_NOTES = 64, FG_NOTE_KINDS = 8 };
typedef struct FgNote { uint16 map; uint8 x, y, kind; } FgNote;
extern const char *const kFgNoteKinds[FG_NOTE_KINDS];

int FgSeen(int map, int x, int y);
int FgEntered(int map);
const uint8 *FgLook(int map);              /* the screen registers there, for GdMapLoad */
int FgBounds(int map, int box[4]);        /* left, top, right, bottom of what was seen; 0 when nothing was */
int FgMet(int enemy), FgBeaten(int enemy), FgKills(int enemy);
int FgNoteCount(void);
FgNote *FgNoteAt(int i);
int FgNoteAdd(int map, int x, int y, int kind);   /* 0: the list is full */
void FgNoteRemove(int i);
int FgLastArea(void);                     /* the last map that was not the world */
int FgHere(int *map, int *x, int *y);     /* where the party stands; 0 while that is not known */
int FgFree(void);                         /* the player can walk */
int FgFlag(char set, int n);              /* the game's flags: 'S' story, 'N' town, 'C' chests, 'D' searched */

/* ---- Township (bof2_guide_town.c) */
enum { TOWN_HOUSES = 6, TOWN_PEOPLE = 27 };
typedef struct TownPerson {
    uint8 house;              /* 0-5 */
    uint8 flag, late, shop, shops;   /* lives there; comes only in the last phase; first shop and how many */
    uint16 message, map;      /* who (the script's speaker); where the person waits */
    const char *gives;
} TownPerson;
extern const TownPerson kTown[TOWN_PEOPLE];
int TownFounded(void);
int TownTenant(int house);                /* index into kTown, or -1 */
int TownWaiting(int person);              /* could be asked to move in now */
void TownName(int person, char out[GD_NAME]);

/* ---- the panel */
void FgUiRegister(void);
void FgUiOpen(void);
int FgUiIsOpen(void);
void FgUiTest(const char *args);          /* test builds */
void FgUiShaman(int member, char *out, size_t cap);

#endif
