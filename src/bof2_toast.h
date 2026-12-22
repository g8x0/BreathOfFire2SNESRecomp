#ifndef BOF2_TOAST_H
#define BOF2_TOAST_H
/* Short messages at the top of the picture in windows like the game's own (Archipelago: sent, received, DeathLink).
 * Main thread only. A colour code holds for the words after it, up to the next one. */
#define TOAST_ITEM   "\x01"
#define TOAST_PLAYER "\x02"
#define TOAST_PLAIN  "\x03"
#define TOAST_ALERT  "\x04"

void Bof2ToastStart(void);              /* once, at machine ready; before it, messages only reach the log */
void Bof2Toast(const char *fmt, ...);

#endif
