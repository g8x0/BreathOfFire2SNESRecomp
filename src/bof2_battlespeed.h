#ifndef BOF2_BATTLESPEED_H
#define BOF2_BATTLESPEED_H

void Bof2BattleSpeedBeforeFrame(void);
/* The option is on and a battle is running: fast-forward will come and go (src/bof2_ffaudio.c keeps one tune). */
int Bof2BattleSpeedInBattle(void);

#endif
