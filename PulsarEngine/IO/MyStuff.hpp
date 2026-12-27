#ifndef _PUL_MYSTUFF_
#define _PUL_MYSTUFF_
#include <kamek.hpp>

//From CTGP-C-Luminous-Pulsar (MIT)
/*
My Stuff as a setting (Misc page): the player's own files in place of the game's and the pack's, by name. The pack's XML always shows both
folders to the game, <pack>/My Stuff as /MyStuffPack and ctgpr/My Stuff as /MyStuffCTGP, and the setting picks one; a folder the player doesn't
have is simply not there. A change counts from the next file the game loads. What it loads only once, at its start (sound bank, fonts), changes at
the next start. Disabled leaves the My Stuff of Riivolution's or the launcher's own option as it is.
*/
namespace Pulsar {
namespace MyStuff {

u32 GetMode(); //MiscSettingMyStuff
s32 FindEntryNum(const char* path); //the entry of the player's file for this path, -1 for none

}//namespace MyStuff
}//namespace Pulsar
#endif
