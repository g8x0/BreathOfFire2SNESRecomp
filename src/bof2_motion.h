#ifndef BOF2_MOTION_H
#define BOF2_MOTION_H
/* Smooth motion (bof2_motion.c, docs/SMOOTH_MOTION.md): the host's presentation hooks. */
#include <stddef.h>
#include <stdint.h>
#include "mod_hook.h"
struct SnesMotionRecord;

enum { BOF2_MOTION_GAME_BYTES = 800 };
void Bof2MotionApply(void);                              /* the option changed */
int Bof2MotionRecord(void);
void Bof2MotionCapture(struct SnesMotionRecord *record);
double Bof2MotionPresentationHz(double refresh);
int Bof2MotionPresentationVsync(void);
void Bof2MotionBeforePanels(void);                       /* round what is painted on the finished picture */
void Bof2MotionAfterPanels(void);
int Bof2MotionPresentScale(int w, int h);
int Bof2MotionDrawFrameScaled(uint8_t *dst, size_t pitch, const uint8_t *field, int w, int h, int k, double alpha);

uint32 Bof2MotionObject(CpuState *cpu, uint32 pc24);     /* mod_hook, recomp/bankc0.cfg */
uint32 Bof2MotionBuilt(CpuState *cpu, uint32 pc24);
#endif
