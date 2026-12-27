#include <core/rvl/dvd/dvd.hpp>
#include <Settings/Settings.hpp>
#include <IO/MyStuff.hpp>

//From CTGP-C-Luminous-Pulsar (MIT)
namespace Pulsar {
namespace MyStuff {

//The pack's XML puts them there: a change of these names needs one there
static const char packFolder[] = "/MyStuffPack/";
static const char ctgpFolder[] = "/MyStuffCTGP/"; //as long as packFolder

u32 GetMode() {
    if(!Settings::Mgr::IsCreated()) return MYSTUFF_DISABLED; //shortcut: the boot screen, read before the settings, stays the pack's
    const u8 mode = Settings::Mgr::Get().GetUserSettingValue(Settings::SETTINGSTYPE_LANGUAGE, SCROLLER_MYSTUFF);
    return mode < MYSTUFF_COUNT ? mode : MYSTUFF_DISABLED;
}

static char ToLower(char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; }

static bool StartsWith(const char* path, const char* start) { //as the disc's names: whatever the letters' case
    while(*start != '\0') if(ToLower(*path++) != *start++) return false;
    return true;
}

//Any thread: the game reads music, sounds and archives on several
s32 FindEntryNum(const char* path) {
    const u32 mode = GetMode();
    if(mode == MYSTUFF_DISABLED) return -1;
    while(*path == '/') ++path;
    if(StartsWith(path, "binaries/") || StartsWith(path, "rel/")) return -1; //the pack's code and settings; the game's code
    if(mode == MYSTUFF_CTGPMUSIC && !StartsWith(path, "sound/strm/") && !StartsWith(path, "sound/revo_kart.brsar")) return -1;
    const char* name = path;
    for(const char* c = path; *c != '\0'; ++c) if(*c == '/') name = c + 1;
    if(*name == '\0') return -1; //a folder
    char own[0x80];
    const u32 folderLength = sizeof(packFolder) - 1;
    const u32 length = strlen(name);
    if(length >= sizeof(own) - folderLength) return -1;
    memcpy(own, mode == MYSTUFF_PACK ? packFolder : ctgpFolder, folderLength);
    memcpy(own + folderLength, name, length + 1);
    return DVD::ConvertPathToEntryNum(own);
}

}//namespace MyStuff
}//namespace Pulsar
