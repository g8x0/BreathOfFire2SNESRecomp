#ifndef BOF2_PARTY_H
#define BOF2_PARTY_H
/* Change party on the way (src/bof2_party.c). */
#include "types.h"

void Bof2PartyAfterConfig(void);          /* the button's defaults, after config.ini is read */
void Bof2PartyInputs(uint32_t human);     /* once a frame: title action 2 */
int Bof2PartyAllowed(const uint8 *ram);
void Bof2PartyTestPress(void);            /* test builds */

#endif
