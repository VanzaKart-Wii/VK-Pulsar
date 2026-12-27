#include <AutoTrackSelect/ExpFroomMessages.hpp>
#include <Settings/Settings.hpp>
#include <SlotExpansion/CupsConfig.hpp>
#include <SlotExpansion/UI/ExpansionUIMisc.hpp>
#include <Gamemodes/OnlineTT/OTTRegional.hpp>
#include <Race/Players24/Online24.hpp>

namespace Pulsar {
namespace UI {
bool ExpFroomMessages::isOnModeSelection = false;
s32 ExpFroomMessages::clickedButtonIdx = 0;

//In the lobby the room hasn't started yet, so there is no context to read: a mogi turns host
//wins off (PULSAR_HAW), and without this the host still got the track list for the first race.
//A 24 players room with KO has no host always wins mode either (PulROOM.cpp): its tracks are voted.
static bool IsHostWinsLobby() {
    const Settings::Mgr& settings = Settings::Mgr::Get();
    if (Players24::IsHostingRoom24() && settings.GetSettingValue(Settings::SETTINGSTYPE_KO, SETTINGKO_ENABLED)) return false;
    return settings.GetSettingValue(Settings::SETTINGSTYPE_HOST, SETTINGHOST_RADIO_HOSTWINS)
        && settings.GetSettingValue(Settings::SETTINGSTYPE_HOST, SETTINGHOST_RADIO_MOGI) == HOSTSETTING_MOGI_DISABLED;
}

void ExpFroomMessages::OnModeButtonClick(PushButton& button, u32 hudSlotId) {
    this->clickedButtonIdx = button.buttonId;
    // WW modes (4 = VK WW, 5 = OTT WW, 6 = Item Rain WW) bypass track selection entirely
    if (button.buttonId == 4 || button.buttonId == 5 || button.buttonId == 6) {
        Pages::FriendRoomMessages::OnModeButtonClick(button, hudSlotId);
        return;
    }
    this->OnActivate();
}

void ExpFroomMessages::OnCourseButtonClick(PushButton& button, u32 hudSlotId) {
    CupsConfig* cupsConfig = CupsConfig::sInstance;
    u32 clickedIdx = clickedButtonIdx;
    s32 id = button.buttonId;
    PulsarId pulsarId = static_cast<PulsarId>(id);
    if (clickedIdx == 0 || clickedIdx == 1) {
        if (id == this->msgCount - 1) {
            pulsarId = cupsConfig->RandomizeTrack();
        }
        else {
            PulsarCupId cupId = static_cast<PulsarCupId>(cupsConfig->ConvertTrack_IdxToPulsarId(id) / 4);
            pulsarId = cupsConfig->ConvertTrack_PulsarCupToTrack(cupId, id % 4);
            if (CupsConfig::IsOutOfPool(pulsarId)) pulsarId = cupsConfig->RandomizeTrack();
        }
    }
    else pulsarId = static_cast<PulsarId>(pulsarId + 0x20U); //Battle
    cupsConfig->SetWinning(pulsarId);
    PushButton& clickedButton = this->messages[0].buttons[0]; // Avoid out of bounds with clickedIdx >= 4
    clickedButton.buttonId = clickedIdx;
    Pages::FriendRoomMessages::OnModeButtonClick(clickedButton, 0);
}

//A room opened with 24 places only starts VS and red/blue team VS (Race/Players24/Online24.hpp): the first two buttons
static u32 ModeButtonCount() {
    return Players24::IsHostingRoom24() ? 2 : 7; // 4 standard + VK WW (4) + OTT WW (5) + Item Rain WW (6)
}

static void OnStartButtonFroomMsgActivate() {
    register ExpFroomMessages* msg;
    asm(mr msg, r31;);

    if (!IsHostWinsLobby()) {
        msg->onModeButtonClickHandler.ptmf = &Pages::FriendRoomMessages::OnModeButtonClick;
        msg->msgCount = ModeButtonCount();
    }
    else {
        for (int i = 0; i < 4; ++i) msg->messages[0].buttons[i].HandleDeselect(0, -1);
        if (msg->isOnModeSelection) {
            msg->isOnModeSelection = false;
            if (msg->clickedButtonIdx == 4 || msg->clickedButtonIdx == 5 || msg->clickedButtonIdx == 6) return; // WW VKions already handled
            if (msg->clickedButtonIdx == 0 || msg->clickedButtonIdx == 1) {
                msg->msgCount = CupsConfig::sInstance->GetEffectiveTrackCount() + 1;
            }
            else msg->msgCount = 10;
            msg->onModeButtonClickHandler.ptmf = &ExpFroomMessages::OnCourseButtonClick;
        }
        else {
            msg->isOnModeSelection = true;
            msg->msgCount = ModeButtonCount();
            msg->onModeButtonClickHandler.ptmf = &ExpFroomMessages::OnModeButtonClick;
        }
    }
}
kmCall(0x805dc480, OnStartButtonFroomMsgActivate);

static void OnBackPress(ExpFroomMessages& msg) {
    if (IsHostWinsLobby() && msg.location == 1) {
        if (!msg.isOnModeSelection) {
            msg.isEnding = false;
            msg.OnActivate();
        }
        else msg.isOnModeSelection = false;
    }
}
kmBranch(0x805dd32c, OnBackPress);

static void OnBackButtonClick() {
    OnBackPress(*SectionMgr::sInstance->curSection->Get<ExpFroomMessages>());
}
kmBranch(0x805dd314, OnBackButtonClick);

u32 CorrectModeButtonsBMG(const RKNet::ROOMPacket& packet) {
    register u32 absRowIdx;   // r24: absolute index (0-5), used to detect WW rows
    asm(mr absRowIdx, r24;);
    register u32 pageRowIdx;  // r22: within-page index (0-3), used for track selection
    asm(mr pageRowIdx, r22;);
    register const ExpFroomMessages* messages;
    asm(mr messages, r19;);

    // WW VKions always checked first using absolute index
    if (absRowIdx == 4) return BMG_VKWW_START_MESSAGE;
    if (absRowIdx == 5) return BMG_OTTWW_START_MESSAGE;
    if (absRowIdx == 6) return BMG_ITEMRAIN_WW_START_MESSAGE;

    // Hostwins track/battle selection phase
    const bool hostwins = IsHostWinsLobby();
    if (hostwins && !messages->isOnModeSelection) {
        if (messages->clickedButtonIdx >= 2 && messages->clickedButtonIdx < 4) {
            return BMG_BATTLE + messages->curPageIdx * 4 + pageRowIdx + DELFINO_PIER;
        }
        else {
            if (pageRowIdx + messages->curPageIdx * 4 == messages->msgCount - 1) {
                return BMG_RANDOM_TRACK;
            }
            else {
                CupsConfig* cupsConfig = CupsConfig::sInstance;
                bool hasRegs = cupsConfig->HasRegs();
                u32 idx = messages->curPageIdx;
                if (!hasRegs) idx += 8;
                return GetTrackBMGId(cupsConfig->ConvertTrack_PulsarCupToTrack(CupsConfig::ConvertCup_IdxToPulsarId(idx), pageRowIdx), true);
            }
        }
    }

    if (absRowIdx == 0) {
        const bool isExtendedTeam = Settings::Mgr::Get().GetUserSettingValue(Settings::SETTINGSTYPE_EXTENDEDTEAMS, RADIO_EXTENDEDTEAMSENABLED) == EXTENDEDTEAMS_ENABLED;
        if (isExtendedTeam) {
            return BMG_EXTENDEDTEAMS_PLAY;
        }
    }

    return Pages::FriendRoomManager::GetMessageBmg(packet, 0);
}
kmCall(0x805dcb74, CorrectModeButtonsBMG);

void CorrectRoomStartButton(Pages::Globe::MessageWindow& control, u32 bmgId, Text::Info* info) {
    Network::SetGlobeMsgColor(control, -1);
    if (bmgId == BMG_PLAY_GP || bmgId == BMG_PLAY_TEAM_GP) {
        const u32 hostContext   = System::sInstance->netMgr.hostContext;
        const bool isStartVKWW = hostContext & (1 << PULSAR_STARTVKWW);
        const bool isStartOTTWW = hostContext & (1 << PULSAR_STARTOTTWW);
        const bool isStartItemRain = hostContext & (1 << PULSAR_STARTITEMRAIN);
        const bool isOTT        = hostContext & (1 << PULSAR_MODE_OTT);
        const bool isKO         = hostContext & (1 << PULSAR_MODE_KO);
        const bool isExtendedTeam = hostContext & (1 << PULSAR_EXTENDEDTEAMS);

        if (isStartVKWW) {
            bmgId = BMG_VKWW_START_MESSAGE;
        }
        else if (isStartOTTWW) {
            bmgId = BMG_OTTWW_START_MESSAGE;
        }
        else if (isStartItemRain) {
            bmgId = BMG_ITEMRAIN_WW_START_MESSAGE;
        }
        else if (isExtendedTeam) {
            bmgId = BMG_EXTENDEDTEAMS_PLAY;
        }
        else if (isOTT || isKO) {
            const bool isTeam = bmgId == BMG_PLAY_TEAM_GP;
            bmgId = (BMG_PLAY_OTT - 1) + isOTT + isKO * 2 + isTeam * 3;
        }
    }
    control.SetMessage(bmgId, info);
}
kmCall(0x805e4df4, CorrectRoomStartButton);

// Remap WW message IDs (4/5) to 0 when stored locally
static void RemapAndStoreSentMessage() {
    register u32 packet;
    register u32 manager;
    asm(mr packet, r30;);
    asm(mr manager, r28;);
    u32 message = (packet >> 8) & 0xFFFF;
    //The host starts what its clients get: VS or team VS in a 24 players room (PulROOM.cpp)
    if ((message >= 4 && message <= 9) || (Players24::IsHostingRoom24() && message != 1)) {
        packet = packet & 0xFF0000FF;
    }
    *(volatile u32*)((u8*)manager + 0x2c60) = packet;
}
kmCall(0x805dce38, RemapAndStoreSentMessage);

}//namespace UI
}//namespace Pulsar
