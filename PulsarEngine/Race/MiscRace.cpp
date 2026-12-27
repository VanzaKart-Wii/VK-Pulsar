#include <kamek.hpp>
#include <MarioKartWii/RKNet/RKNetController.hpp>
#include <MarioKartWii/UI/Ctrl/CtrlRace/CtrlRaceBalloon.hpp>
#include <MarioKartWii/UI/Ctrl/CtrlRace/CtrlRaceResult.hpp>
#include <MarioKartWii/GlobalFunctions.hpp>
#include <MarioKartWii/Driver/DriverManager.hpp>
#include <Settings/Settings.hpp>
#include <Race/Players24/Players24.hpp>
#include <Race/Players24/Online24.hpp>
#include <Race/Players24/Patches.hpp>
#include <UI/GhostTags.hpp>

namespace Pulsar {
namespace Race {

static void NonGhostPlayerCount(RacedataScenario& scenario, u8* playerCount, u8* screenCount, u8* localPlayerCount) {
    scenario.ComputePlayerCounts(playerCount, screenCount, localPlayerCount);
    System* system = System::sInstance;
    if (system == nullptr)
        return;
    u8 realPlayers = *playerCount;
    if (scenario.settings.gamemode != MODE_TIME_TRIAL) for (int i = 0; i < 12; ++i) if (scenario.players[i].playerType == PLAYER_GHOST) --realPlayers;
    system->nonTTGhostPlayersCount = realPlayers;
}
kmCall(0x8052fc78, NonGhostPlayerCount);

kmWrite32(0x807997e0, 0x60000000);
//Starting item for OTT and TT, id is TRIPLE_MUSHROOM by default
static void SetStartingItem(Item::PlayerInventory& inventory, ItemId id, bool isItemForcedDueToCapacity) {
    register u32 playerId;
    asm(mr playerId, r29;);
    if (Players24::GetPlayer(Racedata::sInstance->racesScenario, playerId).playerType == PLAYER_CPU) return;
    const System* system = System::sInstance;
    const bool isTT = DriverMgr::isTT;
    if (isTT || system->IsContext(PULSAR_MODE_OTT)) {
        bool isFeather;
        if (isTT) {
            const TTMode mode = system->ttMode;
            isFeather = (mode == TTMODE_150_FEATHER || mode == TTMODE_200_FEATHER);
        }
        else isFeather = system->IsContext(PULSAR_FEATHER);
        if (isFeather) id = BLOOPER;
        inventory.SetItem(id, isItemForcedDueToCapacity);
        if (isFeather) inventory.currentItemCount = 3;
    }
}
kmCall(0x80799808, SetStartingItem);

//From JoshuaMK, ported to C++ by Brawlbox and adapted as a setting
static int MiiHeads(Racedata* racedata, u32 unused, u32 unused2, u8 id) {
    const RacedataPlayer& player = Players24::GetPlayer(racedata->racesScenario, id);
    CharacterId charId = player.characterId;
    PlayerType type = player.playerType;
    if (Pulsar::System::sInstance->IsContext(Pulsar::PULSAR_MIIHEADS)) {
        // Online 24: the CPUs of the other consoles are REAL_ONLINE but have no Mii, and a racer with id 12+ keeps its
        // character until its Mii is loaded with the minimap's texture (SetMiiPane reads it from the group of ids 12-23)
        if ((type == PLAYER_REAL_LOCAL || type == PLAYER_REAL_ONLINE || type == PLAYER_GHOST) && !Players24::KeepsCharacterHead(id)) {
            if (charId < MII_M) {
                charId = MII_M;
            }
        }
    }
    return charId;
}
kmCall(0x807eb154, MiiHeads);
kmWrite32(0x807eb15c, 0x60000000);
kmWrite32(0x807eb160, 0x88de01b4);

extern "C" void OSReport(const char* format, ...);

//The minimap's Mii texture (5) is framed as a bust: the zoom on the head follows the texture's width, so it takes the
//width of the menus' faces (2) and keeps its own camera, in front. MiiGroup::Init reads the widths, before any group
//is made, from a table of 7 entries of 0x10 it addresses at 805fa168 (lis r4 / addi r4)
static void MinimapMiiFaces() {
    const u32 address = Players24::Port(0x805fa168);
    if (address == 0) return;
    const u32 high = Players24::Read32(address);
    const u32 low = Players24::Read32(address + 8);
    if ((high & 0xFFFF0000) != 0x3c800000 || (low & 0xFFFF0000) != 0x38840000) return;
    u8* table = reinterpret_cast<u8*>((high << 16) + static_cast<s16>(low & 0xFFFF));
    for (u32 i = 0; i < 7; ++i) {
        const u8* entry = table + i * 0x10;
        OSReport("[VK MII] texture %d: width %d, %08x %08x %02x\n", i, *reinterpret_cast<const u16*>(entry),
            *reinterpret_cast<const u32*>(entry + 4), *reinterpret_cast<const u32*>(entry + 8), entry[0xc]);
    }
    u16& mapWidth = *reinterpret_cast<u16*>(table + 5 * 0x10);
    const u16 faceWidth = *reinterpret_cast<const u16*>(table + 2 * 0x10);
    if (faceWidth != 0 && faceWidth <= 0x80) mapWidth = faceWidth;
}
static BootHook MinimapMiiFacesHook(MinimapMiiFaces, 1);

//credit to XeR for finding the float address
static void BattleGlitchEnable() {
    const u8 val = Settings::Mgr::Get().GetSettingValue(Settings::SETTINGSTYPE_RACE, SETTINGRACE_RADIO_BATTLE);
    float maxDistance = 7500.0f;
    if (val == RACESETTING_BATTLE_GLITCH_ENABLED) maxDistance = 75000.0f;
    System* system = System::sInstance;
    if (system->IsContext(PULSAR_MODE_OTT)) {
        const Input::RealControllerHolder* controllerHolder = SectionMgr::sInstance->pad.padInfos[0].controllerHolder;
        const ControllerType controllerType = controllerHolder->curController->GetType();
        const u16 inputs = controllerHolder->inputStates[0].buttonRaw;
        const u16 newInputs = (inputs & ~controllerHolder->inputStates[1].buttonRaw);
        u32 toggleInput = PAD::PAD_BUTTON_Y;
        switch (controllerType) {
        case NUNCHUCK:
            toggleInput = WPAD::WPAD_BUTTON_DOWN;
            break;
        case WHEEL:
            toggleInput = WPAD::WPAD_BUTTON_MINUS;
            break;
        case CLASSIC:
            toggleInput = WPAD::WPAD_CL_TRIGGER_ZL;
            break;
        }
        if ((newInputs & toggleInput) == toggleInput) system->ottMgr.hideNames = !system->ottMgr.hideNames;
        if (system->ottMgr.hideNames) maxDistance -= maxDistance;
    }
    if (Pulsar::UI::AreGhostTagsHidden()) maxDistance = 0.0f;
    RaceBalloons::maxDistanceNames = maxDistance;
}
RaceFrameHook BattleGlitch(BattleGlitchEnable);

kmWrite32(0x8085C914, 0x38000000); //times at the end of races in VS
static void DisplayTimesInsteadOfNames(CtrlRaceResult& result, u8 id) {
    result.FillFinishTime(id);
}
kmCall(0x8085d460, DisplayTimesInsteadOfNames); //for WWs

//don't hide position tracker (MrBean35000vr)
kmWrite32(0x807F4DB8, 0x38000001);

static bool IsWorldwideRoom() {
    const RKNet::Controller* controller = RKNet::Controller::sInstance;
    if(controller == nullptr) return false;
    const RKNet::RoomType roomType = controller->roomType;
    return roomType == RKNet::ROOMTYPE_VS_WW ||
           roomType == RKNet::ROOMTYPE_BT_WW ||
           roomType == RKNet::ROOMTYPE_JOINING_WW;
}

static void DraggableBlueShells(Item::PlayerObj& sub) {
    sub.isNotDragged = IsWorldwideRoom();
}
kmBranch(0x807ae8ac, DraggableBlueShells);

//Coloured Minimap
kmWrite32(0x807DFC24, 0x60000000);

//No Team Invincibility
kmWrite32(0x8056fd24, 0x38000000); //KartCollision::CheckKartCollision()
kmWrite32(0x80572618, 0x38000000); //KartCollision::CheckItemCollision()
kmWrite32(0x80573290, 0x38000000); //KartCollision::HandleFIBCollision()
kmWrite32(0x8068e2d0, 0x38000000); //PlayerEffects ctor
kmWrite32(0x8068e314, 0x38000000); //PlayerEffects ctor
kmWrite32(0x807a7f6c, 0x38c00000); //FIB are always red
kmWrite32(0x807b0bd4, 0x38000000); //pass TC to teammate
kmWrite32(0x807bd2bc, 0x38000000); //RaceGlobals
kmWrite32(0x807f18c8, 0x38000000); //TC alert

//Accurate Explosion Damage (MrBean, CLF)
kmWrite16(0x80572690, 0x4800);
kmWrite16(0x80569F68, 0x4800);


//CtrlItemWindow
kmWrite24(0x808A9C16, 'PUL'); //item_window_new -> item_window_PUL

const char* ChangeItemWindowPane(ItemId id, u32 itemCount) {
    const bool feather = System::sInstance->IsContext(PULSAR_FEATHER);
    const RKNet::Controller* controller = RKNet::Controller::sInstance;
    const RKNet::RoomType roomType = controller->roomType;
    const bool isFroom = roomType == RKNet::ROOMTYPE_FROOM_HOST || roomType == RKNet::ROOMTYPE_FROOM_NONHOST;
    const bool isPublicOnlineRoom = controller->connectionState != RKNet::CONNECTIONSTATE_SHUTDOWN && !isFroom && roomType != RKNet::ROOMTYPE_NONE;
    bool MegaTC = System::sInstance->IsContext(PULSAR_MEGATC) && !isPublicOnlineRoom;
    if (System::sInstance->IsContext(PULSAR_THUNDERCLOUD)) MegaTC = false;
    const char* paneName;
    if (id == BLOOPER && feather) {
        if (itemCount == 2)
            paneName = "feather_2";
        else if (itemCount == 3)
            paneName = "feather_3";
        else
            paneName = "feather";
    } else if (id == THUNDER_CLOUD && MegaTC)
        paneName = "megaTC";
    else
        paneName = GetItemIconPaneName(id, itemCount);
    return paneName;
}
kmCall(0x807f3648, ChangeItemWindowPane);
kmCall(0x807ef168, ChangeItemWindowPane);
kmCall(0x807ef3e0, ChangeItemWindowPane);
kmCall(0x807ef444, ChangeItemWindowPane);

kmWrite24(0x808A9FF3, 'PUL');
//CPUDrivingRaceSub8c::Update: every CPU walked all the checkpoints on every frame to get the track's length, which
//CKPTSection::Init has already stored. With 23 CPUs it was the function a console spent the most time in (9% of its work)
kmWrite32(0x8073f490, 0xc0230010); //lfs f1, 0x10(r3): CKPTSection::totalDistance

}//namespace Race
}//namespace Pulsar
