#ifndef BOF2_TOUCH_H
#define BOF2_TOUCH_H
/* The game's half of the Android touch controls (src/bof2_touch.c). No-ops on every other system. */
#include <stdint.h>
#ifdef __ANDROID__
void Bof2TouchOnMachineReady(void);
void Bof2TouchAfterFrame(void);
uint32_t Bof2TouchActions(void);
#else
static inline void Bof2TouchOnMachineReady(void) {}
static inline void Bof2TouchAfterFrame(void) {}
static inline uint32_t Bof2TouchActions(void) { return 0; }
#endif
#endif
