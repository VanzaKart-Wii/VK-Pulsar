#include <kamek.hpp>
#include <Settings/Settings.hpp>
#include <MarioKartWii/Race/RaceData.hpp>
#include <Race/Players24/Players24.hpp>

namespace Pulsar {
namespace Race {

//The race scene picks its frame rate here (80554208), with the racers already known. The game's own rule is replaced
static bool Is30FPS() {
    const GameMode mode = Racedata::sInstance->racesScenario.settings.gamemode;
    if(mode == MODE_TIME_TRIAL || mode == MODE_GHOST_RACE) return false; //always 60 fps in time trial
    if(Players24::HasExtraRacers()) return true; //from 13 players on a console can't keep 60
    return Settings::Mgr::Get().GetSettingValue(Settings::SETTINGSTYPE_RACE, SETTINGRACE_RADIO_FPS) == SETTINGFPS_FPS_30;
}
kmCall(0x80554224, Is30FPS);
kmWrite32(0x80554228, 0x7c641b78); //mr r4, r3
kmWrite32(0x8055422C, 0x48000040); //b 0x8055426c

} //namespace Race
} //namespace Pulsar
