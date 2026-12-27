#ifndef _SETTINGS_PARAMS_
#define _SETTINGS_PARAMS_
#include <kamek.hpp>
#include <PulsarSystem.hpp>
#include <Config.hpp>

namespace Pulsar {
namespace UI { class SettingsPanel; }
namespace Settings {

/*
The settings file has 5 Pulsar pages (Type) and 2 user pages (UserType), 6 radios and 6 scrollers each. The panel shows
its own pages (UIPage): each row says where its value is saved and which texts it uses, so that rows can move between
pages without touching the saves or the BMG. A file page or a BMG page is numbered 0-4 for the Pulsar ones, 5-6 for
the user ones; its texts start at (page << 12), and at BMG_USERSETTINGSOFFSET + ((page - 5) << 12) for a user page.
*/
struct RowParams {
    u8 filePage;
    u8 fileSlot; //0-5 radio, 6-11 scroller
    u8 bmgPage;
    u8 bmgRow; //the radio or scroller index its texts use
    u8 optionCount;
};

struct PageParams {
    u32 nameBmg; //page select button
    u32 titleBmg; //panel title, and the bottom text of the page select button
    u8 radioCount;
    u8 scrollerCount;
    RowParams radios[8];
    RowParams scrollers[8];
};

enum UIPage {
    UIPAGE_MENU,
    UIPAGE_RACE,
    UIPAGE_ONLINE,
    UIPAGE_MUSIC,
    UIPAGE_HOST,
    UIPAGE_OTT,
    UIPAGE_KO,
    UIPAGE_EXTENDEDTEAMS,
    UIPAGE_MISC
};

class Params {
public:
    static const int pulsarPageCount = 5; //of the settings file
    static const int userPageCount = 2; //in case you want to add user pages, change this and add the corresponding entries in the arrays below
    static const int pageCount = pulsarPageCount + userPageCount;
    static const int uiPageCount = UIPAGE_MISC + 1; //of the panel

    static const int maxRadioCount = 8; //per page, due to space
    static const int maxScrollerCount = 8; //per page, due to space
    static const int scrollerSettingOffset = 6;

    static const PageParams uiPages[uiPageCount];
};

//Contains all the settings. 
enum Type {
    SETTINGSTYPE_MENU,
    SETTINGSTYPE_RACE,
    SETTINGSTYPE_HOST,
    SETTINGSTYPE_OTT,
    SETTINGSTYPE_KO,
    
};

//If you want to add settings to your packs, they go in this enum, and GetUserSettingValue should be used to obtain the value of a given setting
enum UserType {
    SETTINGSTYPE_EXTENDEDTEAMS,
    SETTINGSTYPE_LANGUAGE
};
}//namespace Settings

//SETTINGS ENUM, for the page, DO NOT FORGET THE +6 for scrollers (see menu settings for example)
//Use these 3 for "u32 setting" in GetSettingValue, the return will be the value of the other enums
enum MenuSettings {
    SETTINGMENU_RADIO_FASTMENUS = 0,
    SETTINGMENU_RADIO_LAYOUT = 1,
    SETTINGMENU_RADIO_MUSIC = 2,
    SETTINGMENU_RADIO_INPUTVIEWER = 3,
    SETTINGMENU_RADIO_BRSAR = 4,
    SETTINGMENU_RADIO_RANDOMCOMBO = 5,
    SETTINGMENU_SCROLL_BOOT = 0 + 6,
    SETTINGMENU_SCROLL_HUDCOLOR = 1 + 6
};

enum RaceSettings {
    SETTINGRACE_RADIO_MII,
    SETTINGRACE_RADIO_SPEEDUP,
    SETTINGRACE_RADIO_BATTLE,
    SETTINGRACE_RADIO_FPS,
    SETTINGRACE_RADIO_SOM,
    SETTINGRACE_RADIO_TT,

    SETTINGRACE_SCROLL_SOM = 0 + 6,
    SETTINGRACE_SCROLL_ITEMMODE = 1 + 6,
    SETTINGRACE_SCROLL_PLAYERS = 2 + 6
};

enum HostSettings {
    SETTINGHOST_RADIO_MOGI = 0,
    SETTINGHOST_RADIO_HOSTWINS = 1,
    SETTINGHOST_RADIO_CC = 2,
    SETTINGHOST_ALLOW_MIIHEADS = 3,
    SETTINGHOST_RADIO_THUNDERCLOUD = 4,
    //Reuses the slot of the old ranked friend room toggle, which is why a save from a build that
    //had it on comes back without the vanilla tracks.
    SETTINGHOST_RADIO_TRACKPOOL = 5,
    SETTINGHOST_SCROLL_GP_RACES = 0 + 6
};

enum OTTSettings {
    SETTINGOTT_ONLINE = 0,
    SETTINGOTT_OFFLINE = 1,
    SETTINGOTT_ALLOWCHANGECOMBO = 2,
    SETTINGOTT_ALLOWUMTS = 3,
    SETTINGOTT_MUTEPTANDPLAYERS = 4,
    RADIO_OTTMUTEPTANDPLAYERS = 4,
};

enum KOSettings {
    SETTINGKO_ENABLED = 0,
    SETTINGKO_FINAL = 1,
    SETTINGKO_KOPERRACE = 0 + 6,
    SETTINGKO_RACESPERKO = 1 + 6,

};

//MENU SETTINGS
enum MenuSettingFastMenus {
    MENUSETTING_FASTMENUS_DISABLED = 0x0,
    MENUSETTING_FASTMENUS_ENABLED = 0x1
};

enum MenuSettingLayout {
    MENUSETTING_LAYOUT_DEFAULT = 0x0,
    MENUSETTING_LAYOUT_ALPHABETICAL = 0x1,
    MENUSETTING_LAYOUT_CUSTOM = 0x2
};

enum MenuSettingMusic {
    MENUSETTING_MUSIC_DEFAULT = 0x0,
    MENUSETTING_MUSIC_DISABLE_ALL = 0x1,
    MENUSETTING_MUSIC_DISABLE_RACE = 0x2
};

enum MenuSettingInputViewer {
    MENUSETTING_INPUTVIEWER_DISABLED = 0x0,
    MENUSETTING_INPUTVIEWER_ENABLED = 0x1,
};

enum MenuSettingBrsar {
    MENUSETTING_BRSAR_ENABLED = 0x0,
    MENUSETTING_BRSAR_DISABLED = 0x1
};

//The Random button on the online members page. Shown is 0 so that saves from before the row
//existed keep the button.
enum MenuSettingRandomCombo {
    MENUSETTING_RANDOMCOMBO_SHOWN = 0x0,
    MENUSETTING_RANDOMCOMBO_HIDDEN = 0x1
};

enum MenuSettingBoot {
    MENUSETTING_BOOT_DISABLED,
    MENUSETTING_BOOT_L1,
    MENUSETTING_BOOT_L2,
    MENUSETTING_BOOT_L3,
    MENUSETTING_BOOT_L4
};

//RACE SETTINGS
enum RaceSettingMII {
    RACESETTING_MII_DISABLED = 0x0,
    RACESETTING_MII_ENABLED = 0x1
};

enum RaceSettingSPEEDUP {
    RACESETTING_SPEEDUP_DISABLED = 0x0,
    RACESETTING_SPEEDUP_ENABLED = 0x1
};

enum RaceSettingBATTLE {
    RACESETTING_BATTLE_GLITCH_DISABLED = 0x0,
    RACESETTING_BATTLE_GLITCH_ENABLED = 0x1
};

enum RaceSettingBLUES {
    RACESETTING_DRAGGABLE_BLUES_DISABLED = 0x0,
    RACESETTING_DRAGGABLE_BLUES_ENABLED = 0x1
};

enum RaceSettingSOM {
    RACESETTING_SOM_LEFT = 0x0,
    RACESETTING_SOM_RIGHT = 0x1,
    RACESETTING_SOM_DISABLED = 0x2
};

enum RaceSettingSOMDigits {
    HOSTSETTING_SOM_DIGITS_0,
    HOSTSETTING_SOM_DIGITS_1,
    HOSTSETTING_SOM_DIGITS_2,
    HOSTSETTING_SOM_DIGITS_3,
};

enum RaceSettingsTT{
    RACESETTING_ITEM_DISABLED,
    RACESETTING_ITEM_STAR,
    RACESETTING_ITEM_MEGA,
    RACESETTING_ITEM_GOLDEN
};

//Race mode for offline VS and friend rooms. Replaces the two froom mode buttons that used
//to be the only way to start an item rain room. Public WW rooms ignore it: there the mode
//comes from the region id.
enum RaceSettingItemMode {
    RACESETTING_ITEMMODE_NORMAL,
    RACESETTING_ITEMMODE_ITEMRAIN,
    RACESETTING_ITEMMODE_COUNTDOWN
};

//24 players (Race/Players24). 12 is 0 so that saves from before the row keep the stock race.
enum RaceSettingPlayers {
    RACESETTING_PLAYERS_12,
    RACESETTING_PLAYERS_24
};

//HOST SETTINGS
enum HostSettingHAW {
    HOSTSETTING_HOSTWINS_DISABLED,
    HOSTSETTING_HOSTWINS_ENABLED
};

enum HostSettingHostCC {
    HOSTSETTING_CC_NORMAL,
    HOSTSETTING_CC_150,
    HOSTSETTING_CC_100,
    HOSTSETTING_CC_MIRROR
};

enum HostSettingMiiHeads {
    HOSTSETTING_ALLOW_MIIHEADS_ENABLED,
    HOSTSETTING_ALLOW_MIIHEADS_DISABLED
};

enum ThunderCloud {
    THUNDERCLOUD_MEGA,
    THUNDERCLOUD_NORMAL
};

enum HostSettingMOGI {
    HOSTSETTING_MOGI_DISABLED,
    HOSTSETTING_MOGI_ENABLED
};

//Which tracks a friend room can play. Public rooms and mogis always use HOSTSETTING_TRACKPOOL_WW.
//One row for both because the host page has no radio slot left (6 and up are the scrollers).
enum HostSettingTrackPool {
    HOSTSETTING_TRACKPOOL_ALL,
    HOSTSETTING_TRACKPOOL_NOVANILLA,
    HOSTSETTING_TRACKPOOL_NOBANNED, //see Network::IsOnlineBannedTrack
    HOSTSETTING_TRACKPOOL_WW //neither of the two
};

enum HostSettingGPRACES {
    HOSTSETTING_GP_RACES_4,
    HOSTSETTING_GP_RACES_8,
    HOSTSETTING_GP_RACES_12,
    HOSTSETTING_GP_RACES_24,
    HOSTSETTING_GP_RACES_32,
    HOSTSETTING_GP_RACES_64,
    HOSTSETTING_GP_RACES_2,
    //space for a 7th setting is available
};

//OTTSETTINGS
enum OTTSettingOnline {
    OTTSETTING_ONLINE_DISABLED,
    OTTSETTING_ONLINE_NORMAL,
    OTTSETTING_ONLINE_FEATHER,
};

enum OTTSettingOffline {
    OTTSETTING_OFFLINE_DISABLED,
    OTTSETTING_OFFLINE_NORMAL,
    OTTSETTING_OFFLINE_FEATHER,
};

enum OTTSettingCombo {
    OTTSETTING_COMBO_DISABLED,
    OTTSETTING_COMBO_ENABLED
};

enum OTTSettingUMTs {
    OTTSETTING_UMTS_DISABLED,
    OTTSETTING_UMTS_ENABLED
};

//KOSETTINGS
enum KOSettingEnabled {
    KOSETTING_DISABLED,
    KOSETTING_ENABLED,
};
enum KOSettingFINAL {
    KOSETTING_FINAL_DISABLED,
    KOSETTING_FINAL_ALWAYS,
};
enum KOSettingKOPerRace {
    KOSETTING_KOPERRACE_1,
    KOSETTING_KOPERRACE_2,
    KOSETTING_KOPERRACE_3,
    KOSETTING_KOPERRACE_4
};

enum KOSettingRacesPerKO {
    KOSETTING_RACESPERKO_1,
    KOSETTING_RACESPERKO_2,
    KOSETTING_RACESPERKO_3,
    KOSETTING_RACESPERKO_4
};
//KOSETTINGS


enum FPSSettingFPS {
    SETTINGFPS_FPS_60 = 0x0,
    SETTINGFPS_FPS_30 = 0x1
};

enum UISettingHUDColor {
    HUDCOLOR_WHITE = 0x0,
    HUDCOLOR_BLACK = 0x1,
    HUDCOLOR_RED = 0x2,
    HUDCOLOR_ORANGE = 0x3,
    HUDCOLOR_YELLOW = 0x4,
    HUDCOLOR_GREEN = 0x5,
    HUDCOLOR_BLUE = 0x6,
    HUDCOLOR_PURPLE = 0x7,
    HUDCOLOR_PINK = 0x8,
    HUDCOLOR_MAGENTA = 0x9,
    HUDCOLOR_CYAN = 0xA,
    HUDCOLOR_TEAL = 0xB,
    HUDCOLOR_GOLD = 0xC
};

enum ExtendedTeamsSettings {
    RADIO_EXTENDEDTEAMSENABLED = 0,
    RADIO_EXTENDEDTEAMSLINE = 1,
    SCROLLER_EXTENDEDTEAMSCOUNT = 0 + 6 //offline VS: how many teams the racers are split into
};

//Two teams is 0 so that saves from before the row start with it
enum ExtendedTeamsCount {
    EXTENDEDTEAMS_COUNT_2,
    EXTENDEDTEAMS_COUNT_3,
    EXTENDEDTEAMS_COUNT_4,
    EXTENDEDTEAMS_COUNT_6
};

enum ExtendedTeams {
    EXTENDEDTEAMS_DISABLED,
    EXTENDEDTEAMS_ENABLED
};

enum ExtendedTeamsLine {
    EXTENDEDTEAMS_LINE_TEAM,
    EXTENDEDTEAMS_LINE_REGION
};

enum Language {
    LANGUAGE_ENGLISH,
    LANGUAGE_ITALIAN,
};

enum {
    RADIO_PATCHES = 0, //same user page as the language: the Misc page of the panel
    RADIO_HARDAI = 1, //same user page and panel page
    RADIO_MINIMAP = 2,
    RADIO_GHOSTTAGS = 3,
    RADIO_SAVESTATES = 4,
    SCROLLER_LANGUAGE = 0 + 6,
    SCROLLER_MYSTUFF = 1 + 6
};

//The loose files of the mod folder's "My Stuff" (IO/LooseArchiveOverrides.cpp). Enabled is 0 so that saves from
//before the row keep them.
enum MiscSettingPatches {
    PATCHES_ENABLED,
    PATCHES_DISABLED
};

//IO/MyStuff.cpp. Disabled is 0 so that saves from before the row keep it off
enum MiscSettingMyStuff {
    MYSTUFF_DISABLED,
    MYSTUFF_PACK,
    MYSTUFF_CTGP,
    MYSTUFF_CTGPMUSIC,
    MYSTUFF_COUNT
};

//Race/HardAI.cpp: "Impossible CPUs". Disabled is 0 so that saves from before the row keep it off.
enum RaceSettingHardAI {
    HARDAI_DISABLED,
    HARDAI_ENABLED
};

enum MenuSettingMinimap {
    MINIMAP_SHOWN,
    MINIMAP_HIDDEN
};

enum MiscSettingGhostTags {
    GHOSTTAGS_NAME,
    GHOSTTAGS_TIME,
    GHOSTTAGS_DATE,
    GHOSTTAGS_HIDDEN
};

enum MiscSettingSaveStates {
    SAVESTATES_DISABLED,
    SAVESTATES_ENABLED
};

}//namespace Pulsar



#endif