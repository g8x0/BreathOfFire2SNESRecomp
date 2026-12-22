#ifndef BOF2_MOUSE_H
#define BOF2_MOUSE_H
/* Mouse in the game's own menus (bof2_mouse.c, docs/MOUSE.md). */
#include <stddef.h>
#include <stdint.h>
union SDL_Event;
void Bof2MouseApply(void);                                /* the option changed */
int Bof2MouseEvent(const union SDL_Event *event);         /* SnesDesktopHostGame.handle_event */
uint32_t Bof2MouseInputs(uint32_t human);                 /* SnesDesktopHostGame.title_inputs */
int Bof2MouseTest(const char *args, char *out, size_t cap);   /* test builds: "move x y", "click", "back", "wheel n" */
#endif
