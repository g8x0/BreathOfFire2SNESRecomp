#ifndef BOF2_PICTURE_H
#define BOF2_PICTURE_H
/* Reduce flashing (bof2_flash.c) and wave effects off (bof2_wave.c): both change only how the picture is drawn. */
#include "beam_frame_driver.h"

void Bof2WaveBeforeFrame(void);                                       /* before each guest frame */
void Bof2PictureDraw(SnesBeamRasterObserver *observer, void *context); /* in place of the driver's draw */

int Bof2FlashDim(void);            /* 1-15: what the picture just shown was dimmed to */
int Bof2FlashMeasure(void);        /* 15, or the brightness the picture just drawn should have had */
void Bof2WaveDraw(int dim, SnesBeamRasterObserver *observer, void *context);

#endif
