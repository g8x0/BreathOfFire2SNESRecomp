/* Township's tenants. The numbers come from the scripts of the people themselves: each of them sets one flag when you
 * say yes, and asks only while the flag of their house ($7E:55E0, 50-55) is clear. Names, places and goods are read
 * from the cartridge; what they do is told here in a few words. */
#include "bof2_fieldguide.h"

#include "common_rtl.h"

const TownPerson kTown[TOWN_PEOPLE] = {
    { 0, 0x58, 0, 0x1A, 1, 3329, 0x093, "Opens a weapon store." },
    { 0, 0x59, 0, 0, 0, 3334, 0x07E, "Gives a shot that protects from poison for a while." },
    { 0, 0x5A, 0, 0, 0, 3578, 0x10C, "Makes armor stronger for a while." },
    { 0, 0x5B, 0, 0, 0, 3339, 0x07F, "Sells one odd thing at a time for 1000 coins." },
    { 0, 0x5C, 0, 0, 0, 3432, 0x12C, "Asks riddles." },
    { 1, 0x5D, 0, 0x1B, 1, 3349, 0x0CD, "Opens a store." },
    { 1, 0x5E, 0, 0, 0, 3506, 0x065, "Knows something about stolen money." },
    { 1, 0x5F, 0, 0, 0, 3352, 0x03A, "Takes you to a secret fishing spot." },
    { 1, 0x60, 0, 0, 0, 3356, 0x020, "Opens a training dojo." },
    { 1, 0x61, 0, 0, 0, 3362, 0x027, "Changes the color of the windows." },
    { 2, 0x62, 0, 0x1C, 4, 3391, 0x0C3, "Opens a store. The goods change." },
    { 2, 0x63, 0, 0, 0, 3375, 0x08A, "Tells fortunes." },
    { 2, 0x64, 0, 0, 0, 3369, 0x024, "Takes you to a secret hunting spot." },
    { 2, 0x65, 0, 0, 0, 3385, 0x07C, "Has nothing to give." },
    { 2, 0x66, 0, 0, 0, 3907, 0x133, "Brings a houseful of cats." },
    { 3, 0x67, 0, 0x20, 1, 3443, 0x10C, "Opens a weapon store." },
    { 3, 0x68, 0, 0, 0, 3536, 0x118, "Teaches magic to those with little AP." },
    { 3, 0x69, 0, 0, 0, 3515, 0x100, "Makes weapons stronger for a while." },
    { 3, 0x6A, 0, 0, 0, 3396, 0x0CB, "Paints the town in another color." },
    { 4, 0x6B, 1, 0x2C, 1, 3447, 0x093, "Opens an item store." },
    { 4, 0x6C, 1, 0, 0, 3523, 0x103, "Has a plan, and wants a loan for it." },
    { 4, 0x6D, 0, 0, 0, 3549, 0x0B2, "Opens a dojo that raises AP." },
    { 4, 0x6E, 1, 0, 0, 3558, 0x108, "Guards the town." },
    { 5, 0x6F, 1, 0, 0, 3901, 0x131, "Keeps things safe for you." },
    { 5, 0x70, 0, 0, 0, 3532, 0x105, "Plays music." },
    { 5, 0x71, 0, 0, 0, 3402, 0x0F8, "Makes statues of you and your friends." },
    { 5, 0x72, 0, 0x2B, 1, 3574, 0x0D0, "Opens a fish store." },
};

int TownFounded(void) { return FgFlag('N', 0x0F); }

int TownTenant(int house)
{
    for (int i = 0; i < TOWN_PEOPLE; i++)
        if (kTown[i].house == house && FgFlag('N', kTown[i].flag)) return i;
    return -1;
}

int TownWaiting(int i)
{
    if (!TownFounded() || FgFlag('N', 0x50 + kTown[i].house) || TownTenant(kTown[i].house) >= 0) return 0;
    return !kTown[i].late || FgFlag('N', 0x20);
}

void TownName(int i, char out[GD_NAME])
{
    GdSpeaker(kTown[i].message, out);
    if (out[0] == ':' || !out[0]) memcpy(out, "? ? ?", 6);   /* a translation may leave the name out of the line */
}
