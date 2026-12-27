#include <UI/ExtendedTeamSelect/ExtendedTeamSelect.hpp>
#include <MarioKartWii/UI/Page/Other/FriendRoom.hpp>
#include <Settings/Settings.hpp>
#include <core/nw4r/lyt/ArcResourceAccessor.hpp>
#include <MarioKartWii/RKNet/RKNetController.hpp>
#include <MarioKartWii/RKNet/ROOM.hpp>
#include <MarioKartWii/UI/Page/Leaderboard/GPVSLeaderboardUpdate.hpp>
#include <MarioKartWii/UI/Page/Other/SELECTStageMgr.hpp>
#include <MarioKartWii/UI/Page/Other/VR.hpp>
#include <MarioKartWii/UI/Page/Other/Votes.hpp>
#include <MarioKartWii/UI/Page/Other/WifiVSResults.hpp>
#include <MarioKartWii/UI/Ctrl/CtrlRace/CtrlRace2DMap.hpp>
#include <MarioKartWii/UI/Ctrl/CtrlRace/CtrlRaceBalloon.hpp>
#include <MarioKartWii/UI/Ctrl/CtrlRace/CtrlRaceRankNum.hpp>
#include <MarioKartWii/Race/RaceInfo/RaceInfo.hpp>
#include <Network/Rating/StaffBadge.hpp>
#include <Race/Players24/Online24.hpp>
#include <Race/Players24/Players24.hpp>
#include <UI/Minimap.hpp>
#include <UI/GhostTags.hpp>
#include <runtimeWrite.hpp>

extern "C" void OSReport(const char* format, ...);


namespace Pulsar {
namespace UI {

static const u32 ALL_CUSTOM_ITEMS = 0x7FFFF;

using Players24::GetPlayer;

/*
Offline extended teams, from Retro Rewind (rr-pulsar ExtendedTeamSelectMisc.cpp). An offline VS with "Teams" in the
rules and the "Ext. Team" setting on is played as extended teams: every Racedata::InitRace splits the racers into
teams (ConfigureOfflineTeams) and takes the red/blue flag out of the race scenario, so the race is a normal VS; the
menu scenario keeps it, which is what IsActivated reads. The red/blue team page is skipped, and the set ends on the
main menu instead of the award ceremony (ExtendedTeamManager::SkipTeamAward).
*/
void Racedata_InitRace(Racedata* racedata) {
    racedata->InitRace();
    if (ExtendedTeamManager::IsOfflineActivated()) {
        ExtendedTeamManager::sInstance->ConfigureOfflineTeams();
        racedata->racesScenario.settings.modeFlags &= ~ExtendedTeamManager::TEAM_MODE_FLAG;
    }
}
kmCall(0x80530878, Racedata_InitRace); //Racedata::InitAwards
kmCall(0x80530ef4, Racedata_InitRace);

//The race scene's two: the end of the set will skip the ceremony or not (ExtendedTeamManager::SkipTeamAward)
void Racedata_InitRaceScene(Racedata* racedata) {
    Racedata_InitRace(racedata);
    ExtendedTeamManager::DecideAwardSkip();
}
kmCall(0x80553c90, Racedata_InitRaceScene);
kmCall(0x80554ab0, Racedata_InitRaceScene);

kmRuntimeUse(0x8084ffc8); //VSTeamsView::AssignTeams
void VSTeamsView_AssignTeams(Pages::Menu* _this) {
    if (!ExtendedTeamManager::IsOfflineActivated()) {
        reinterpret_cast<void (*)(Pages::Menu*)>(kmRuntimeAddr(0x8084ffc8))(_this);
    }
}
kmCall(0x8083e528, VSTeamsView_AssignTeams);

void CharacterSelect_LoadNextPage(Pages::Menu* _this, PageId pageId, float delay) {
    if (pageId == PAGE_VS_TEAMS_VIEW && ExtendedTeamManager::IsOfflineActivated()) pageId = PAGE_KART_SELECT;
    _this->LoadNextPageWithDelayById(pageId, delay);
}
kmCall(0x8083e54c, CharacterSelect_LoadNextPage);

void PrepareOnlinePages(Pages::FriendRoomWaiting* _this) {
    _this->StartRoom();

    Pages::FriendRoomManager* friendRoomManager = SectionMgr::sInstance->curSection->Get<Pages::FriendRoomManager>();

    if (friendRoomManager) {
        RKNet::Controller* controller = RKNet::Controller::sInstance;
        if (controller) {
            RKNet::StatusData& status = controller->localStatusData;
            const bool isHost = controller->roomType == RKNet::ROOMTYPE_FROOM_HOST;
            const u32 mode = friendRoomManager->startedGameMode;
            const bool isBattle = mode >= 2;

            if (isHost) {
                status.status = isBattle ? RKNet::FRIEND_STATUS_FROOM_BATTLE_HOST : RKNet::FRIEND_STATUS_FROOM_VS_HOST;
            } else {
                status.status = isBattle ? RKNet::FRIEND_STATUS_FROOM_BATTLE_NON_HOST : RKNet::FRIEND_STATUS_FROOM_VS_NON_HOST;
            }
            controller->UpdateStatusDatas();
        }
    }
    PageId nextPageId = PAGE_CHARACTER_SELECT;
    if (System::sInstance->IsContext(PULSAR_EXTENDEDTEAMS) && (friendRoomManager->startedGameMode == 0 || friendRoomManager->startedGameMode == 2 || friendRoomManager->startedGameMode == 3)) {
        _this->countdown.SetInitial(86400.0f);
        nextPageId = static_cast<PageId>(PULPAGE_EXTENDEDTEAMSELECT);
    }

    _this->AddPageLayer(nextPageId, 0);
}
kmWriteNop(0x805de76c);  // Remove the call that opens the character selection screen
kmCall(0x805dddb0, PrepareOnlinePages);

// This function is called when the host presses one of the start button in the Friend Room
// If Extended Teams is enabled, it will send a "Regular VS" message instead of a "Team VS" message
// Because I only patched the regular VS UIs for this mode
//
// Keep pkt as a raw word here; this hook works on the packed ROOM message value.
void SetBroadcastROOMPacket(RKNet::ROOMHandler* _this, u32 pkt) {
    u8 messageType = (pkt >> 24) & 0xFF;
    u16 message = (pkt >> 8) & 0xFFFF;
    u8 messageSequence = pkt & 0xFF;

    RKNet::Controller* controller = RKNet::Controller::sInstance;
    RKNet::ControllerSub* sub = &controller->subs[controller->currentSub];

    UI::ExtendedTeamSelect* extendedTeamSelect = SectionMgr::sInstance->curSection->Get<UI::ExtendedTeamSelect>();
    Pages::FriendRoomManager* friendRoomBackPage = SectionMgr::sInstance->curSection->Get<Pages::FriendRoomManager>();
    if (System::sInstance->IsContext(PULSAR_EXTENDEDTEAMS) && messageType == 1 && message == 1) {
        message = 0;
    }

    pkt = (messageType << 24) | (message << 8) | messageSequence;
    for (int i = 0; i < 24; ++i) {
        if (i != sub->localAid) {
            _this->toSendPackets[i] = *(RKNet::ROOMPacket*)&pkt;
        }
    }

    friendRoomBackPage->lastSentPacket = *(RKNet::ROOMPacket*)&pkt;
}

kmCall(0x805dce34, SetBroadcastROOMPacket);

void RecvRoomPacket(UnkFriendRoomManager* _this, u8 playerId, u8 myAid, RKNet::ROOMPacket& packet) {
    if (packet.messageType == ExtendedTeamManager::MSG_TYPE_START_RACE) {
        UI::ExtendedTeamManager::sInstance->SetStatusExternal(ExtendedTeamManager::STATUS_DONE);
    }

    _this->HandleROOMPacket(playerId, myAid, packet);
}
kmCall(0x805db1dc, RecvRoomPacket);

/*
The team loop of the VR page ("Check Teams", 8064a96c) puts the k-th red player in row 2k and the k-th blue one in row
2k + 1: the two columns of the 12 players layout, red on the left and blue on the right. The 24 players one
(WifiMemberConfirm_24, Race/Players24) has three columns of 8, row r * 3 + column, where that scattered both teams
over all three with gaps between them.

There the page is the 12 players one doubled: red in the two left columns, blue in the two right ones, 6 rows each
from the top, the rows touching (scale 0.75, a row every 28 from y 150, columns 148 apart: the screen is 608 wide
whatever the TV). A team of more than 12 goes on in the other team's outer column and then its inner one, from the
bottom: 24 players always fit and never meet. The side comes from the row the loop gave (even red, odd blue), as the
loop decides it. Each of the 24 places has its control (column * 6 + row), moved there from the transforms of the
layout's first row; the other fill of the page (no teams) puts its rows back where they were loaded.
*/
static const Pages::VR* vrLoadedPage = nullptr;
static PositionAndScale vrLoaded[24][4]; //the page's rows as loaded

static void PlaceVRRow(Pages::VR& page, u32 idx, bool isTeamColumn, u32 column, u32 row) {
    if (vrLoadedPage != &page) {
        for (u32 i = 0; i < 24; i++) memcpy(vrLoaded[i], page.vrControls[i].positionAndscale, sizeof(vrLoaded[i]));
        vrLoadedPage = &page;
    }
    static const float columnX[4] = {-222.0f, -74.0f, 74.0f, 222.0f};
    const float factor = 0.75f / 0.8f; //the layout's rows are at 0.8
    const PositionAndScale* first = vrLoaded[0];
    PositionAndScale* transforms = page.vrControls[idx].positionAndscale;
    for (int i = 0; i < 4; i++) {
        if (i == 2) continue;
        if (!isTeamColumn) {
            transforms[i].position.x = vrLoaded[idx][i].position.x;
            transforms[i].position.y = vrLoaded[idx][i].position.y;
            transforms[i].scale.x = vrLoaded[idx][i].scale.x;
            transforms[i].scale.z = vrLoaded[idx][i].scale.z;
            continue;
        }
        transforms[i].position.x = columnX[column] + (first[i].position.x - first[0].position.x) * factor;
        transforms[i].position.y = 150.0f - 28.0f * row + (first[i].position.y - first[0].position.y) * factor;
        transforms[i].scale.x = first[i].scale.x * factor;
        transforms[i].scale.z = first[i].scale.z * factor; //Vec2 is x, z
    }
}

static void FillVRRow(Pages::VR* _this, u32 idx, u32 playerId, Team team, u32 type, bool isLocalPlayer) {
    _this->FillVRControl(idx, playerId, team, type, isLocalPlayer);
    if (ExtendedTeamManager::IsActivated()) {
        Pages::SELECTStageMgr* selectStageMgr = SectionMgr::sInstance->curSection->Get<Pages::SELECTStageMgr>();
        u8 aid = selectStageMgr->infos[playerId].aid;
        u8 playerIdOnConsole = selectStageMgr->infos[playerId].hudSlotid;

        ExtendedTeamSelect::ChangeVRButtonColors(_this->vrControls[idx], ExtendedTeamManager::sInstance->GetPlayerTeamByAID(aid, playerIdOnConsole));
    }
}

//8064aa78, every player in its row (no teams)
void VotingVRPage_SetControlState(Pages::VR* _this, u32 idx, u32 playerId, Team team, u32 type, bool isLocalPlayer) {
    if (Players24::GetVRRows() > 12 && idx < 24) PlaceVRRow(*_this, idx, false, 0, 0);
    FillVRRow(_this, idx, playerId, team, type, isLocalPlayer);
}

//8064a9f0, the team loop
void VotingVRPage_SetTeamControlState(Pages::VR* _this, u32 idx, u32 playerId, Team team, u32 type, bool isLocalPlayer) {
    if (Players24::GetVRRows() > 12 && idx < 48) {
        const bool isRed = idx % 2 == 0;
        const u32 k = idx / 2;
        u32 column, row;
        if (k < 12) {
            column = (isRed ? 0 : 2) + k / 6;
            row = k % 6;
        } else {
            column = isRed ? 3 - (k - 12) / 6 : 1 - (k - 12) / 6;
            row = 5 - (k - 12) % 6;
        }
        if (k == 0) OSReport("[VK 24P] Check Teams: first %s player, team %d\n", isRed ? "red" : "blue", team);
        idx = column * 6 + row;
        PlaceVRRow(*_this, idx, true, column, row);
    }
    FillVRRow(_this, idx, playerId, team, type, isLocalPlayer);
}

kmCall(0x8064aa78, VotingVRPage_SetControlState);
kmCall(0x8064a9f0, VotingVRPage_SetTeamControlState);

bool PageVote_FillVoteControl(Pages::Vote* _this, u32 playerId) {
    bool res = _this->FillVoteControl(playerId);
    if (ExtendedTeamManager::IsActivated() && res) {
        Pages::SELECTStageMgr* selectStageMgr = SectionMgr::sInstance->curSection->Get<Pages::SELECTStageMgr>();
        u8 aid = selectStageMgr->infos[playerId].aid;
        u8 playerIdOnConsole = selectStageMgr->infos[playerId].hudSlotid;

        VoteControl& control = _this->votes[_this->lastHandledVote - 1];
        control.animator.GetAnimationGroupById(3).PlayAnimationAtFrame(2, 0.0f);
        ExtendedTeamSelect::ChangeVRButtonColors(control, ExtendedTeamManager::sInstance->GetPlayerTeamByAID(aid, playerIdOnConsole));
    }

    return res;
}

kmCall(0x80643b3c, PageVote_FillVoteControl);

void SELECTStageMgr_PrepareRace(Pages::SELECTStageMgr* _this) {
    _this->PrepareRace();
    if (ExtendedTeamManager::IsActivated()) {
        ExtendedTeamManager::sInstance->VotePageSync();
    }
}

kmCall(0x80643ce8, SELECTStageMgr_PrepareRace);

void CtrlRace2DMapCharacter_CalcTransform(CtrlRace2DMapCharacter* _this, const Vec3& kartPosition, Vec2& dest, u32 r6) {
    _this->CalculatePosition(kartPosition, dest, r6);
    Pulsar::UI::ApplyMinimapSetting(*_this);
    RacedataScenario& menuScenario = Racedata::sInstance->menusScenario;
    RKNet::Controller* controller = RKNet::Controller::sInstance;
    if (ExtendedTeamManager::IsActivated()) {
        ExtendedTeamID selfTeams[2] = {TEAM_COUNT, TEAM_COUNT};
        const u32 racerCount = ExtendedTeamManager::GetRacerCount(); //the local player can be past 12 in a 24 players room
        for (int i = 0; i < racerCount; i++) {
            const RacedataPlayer& player = GetPlayer(menuScenario, i);
            if (player.playerType == PLAYER_REAL_LOCAL && player.hudSlotId == 0) {
                selfTeams[0] = ExtendedTeamManager::sInstance->GetPlayerTeam(i);
                if (ExtendedTeamManager::IsOnlineRoom()) {
                    RKNet::ControllerSub& currentSub = controller->subs[controller->currentSub];
                    selfTeams[0] = ExtendedTeamManager::sInstance->GetPlayerTeamByAID(currentSub.localAid, 0);
                }
            } else if (player.playerType == PLAYER_REAL_LOCAL && player.hudSlotId == 1) {
                selfTeams[1] = ExtendedTeamManager::sInstance->GetPlayerTeam(i);
                if (ExtendedTeamManager::IsOnlineRoom()) {
                    RKNet::ControllerSub& currentSub = controller->subs[controller->currentSub];
                    selfTeams[1] = ExtendedTeamManager::sInstance->GetPlayerTeamByAID(currentSub.localAid, 1);
                }
            }
        }

        ExtendedTeamID playerTeam = ExtendedTeamManager::sInstance->GetPlayerTeam(_this->playerId);
        if (playerTeam == selfTeams[0] || playerTeam == selfTeams[1]) {
            u8 r, g, b;
            ExtendedTeamSelect::GetTeamColor(ExtendedTeamManager::sInstance->GetPlayerTeam(_this->playerId), r, g, b);

            _this->SetPaneVisibility("chara_shadow_0_0", true);
            _this->SetPaneVisibility("chara_shadow_0_1", true);
            nw4r::lyt::Material* mat1 = _this->layout.GetPaneByName("chara_shadow_0_0")->GetMaterial();
            nw4r::lyt::Material* mat2 = _this->layout.GetPaneByName("chara_shadow_0_1")->GetMaterial();

            for (int i = 0; i < 2; i++) {
                mat1->tevColours[i].r = mat2->tevColours[i].r = r;
                mat1->tevColours[i].g = mat2->tevColours[i].g = g;
                mat1->tevColours[i].b = mat2->tevColours[i].b = b;
                mat1->tevColours[i].a = mat2->tevColours[i].a = 255;
            }

            _this->charaPane->alpha = 255;
            _this->charaShadow0Pane->alpha = 255;
            _this->charaShadow1Pane->alpha = 255;

            _this->zIdx = 20;
            _this->pane->trans.z = 20.0;
        }
    }
}

void CtrlRace2DMapCharacter_PlayAnimationAtFrameAndDisable(AnimationGroup* _this, u32 id, float frame) {
    if (ExtendedTeamManager::IsActivated()) {
        _this->isActive = false;
    } else {
        _this->PlayAnimationAtFrameAndDisable(id, frame);
    }
}

kmCall(0x807eb308, CtrlRace2DMapCharacter_CalcTransform);
kmCall(0x807eaf1c, CtrlRace2DMapCharacter_PlayAnimationAtFrameAndDisable);
kmCall(0x807eb9d4, CtrlRace2DMapCharacter_PlayAnimationAtFrameAndDisable);

/*
    The extended team colouring keys off hudSlotId, exactly as before the badges; the
    badges themselves are applied in CtrlRaceNameBalloon_SetName below.
*/
void CtrlRaceNameBalloon_refresh(CtrlRaceNameBalloon* _this, u8 hudSlotId) {
    _this->UpdateInfo(hudSlotId);

    const u8 playerId = hudSlotId;
    Pulsar::UI::ApplyGhostTagContent(*_this, playerId);
    if (ExtendedTeamManager::IsActivated()) {
        u8 r, g, b;
        ExtendedTeamSelect::GetTeamColor(ExtendedTeamManager::sInstance->GetPlayerTeam(playerId), r, g, b);
        nw4r::lyt::TextBox* characterName = (nw4r::lyt::TextBox*)_this->layout.GetPaneByName("chara_name");
        nw4r::lyt::Material* mat = characterName->GetMaterial();

        characterName->color1[0] = nw4r::ut::Color(r, g, b, 255);

        mat->tevColours[1].r = 255;
        mat->tevColours[1].g = 255;
        mat->tevColours[1].b = 255;

        if (static_cast<Pulsar::ExtendedTeamsLine>(Pulsar::Settings::Mgr::Get().GetUserSettingValue(static_cast<Pulsar::Settings::UserType>(Pulsar::Settings::SETTINGSTYPE_EXTENDEDTEAMS), Pulsar::RADIO_EXTENDEDTEAMSLINE)) == Pulsar::EXTENDEDTEAMS_LINE_TEAM) {
            for (int i = 0; i < 4; i++) {
                _this->layout.GetPaneByName("line")->SetVtxColor(i, nw4r::ut::Color(r, g, b, 255));
            }
        }
    }
}

void CtrlRaceNameBalloon_PlayAnimationAtFrameAndDisable(AnimationGroup* _this, u32 id, float frame) {
    if (ExtendedTeamManager::IsActivated()) {
        _this->isActive = false;
    } else {
        _this->PlayAnimationAtFrameAndDisable(id, frame);
    }
}

/*
    The name above a kart in character style (UpdateInfo's two SetTextBoxMessage with the character's name, the
    call sites Retro Rewind hooks for its custom character names). A player's balloon shows its Mii and name, and
    the staff badge on their right in handle_text (OnlineParams::rankBMG, RatingUI.cpp): nothing to add to the name.

    Online past 12 racers a player without a Mii (Race/Players24/Online24.cpp, ShowsCharacter: its Mii could not be
    loaded) has the balloon in character style, which also empties handle_text: the player's name goes in instead of
    the character's, with the staff badge after it. The control keeps the displayed player at 0x178, nameSlotId.
*/
static wchar_t sBalloonNames[24][16]; //24 racers in the online 24 players rooms

void CtrlRaceNameBalloon_SetName(CtrlRaceNameBalloon* _this, const char* paneName, u32 bmgId, const Text::Info* info) {
    const u32 playerId = _this->nameSlotId;
    if (playerId < 24 && Pulsar::Players24::ShowsCharacter((u8)playerId)) {
        wchar_t* name = sBalloonNames[playerId];
        if (Pulsar::Players24::GetRacerName((u8)playerId, name, 13)) {
            u8 aid, slot;
            bool isLocal;
            if (Pulsar::Players24::GetRacerConsole((u8)playerId, aid, slot, isLocal)) {
                const wchar_t glyph = PointRating::Staff::GetBadgeGlyph(isLocal ? PointRating::Staff::GetLocal(slot)
                    : PointRating::Staff::GetRemote(aid, slot));
                if (glyph != 0) {
                    u32 i = 0;
                    while (name[i] != 0) ++i;
                    name[i] = L' ';
                    name[i + 1] = glyph;
                    name[i + 2] = 0;
                }
            }
            Text::Info nameInfo;
            nameInfo.strings[0] = name;
            _this->SetTextBoxMessage(paneName, BMG_TEXT, &nameInfo);
            return;
        }
    }
    _this->SetTextBoxMessage(paneName, bmgId, info);
}
kmCall(0x807f0580, CtrlRaceNameBalloon_SetName);
kmCall(0x807f06b0, CtrlRaceNameBalloon_SetName);

kmCall(0x807f0c48, CtrlRaceNameBalloon_refresh);
kmCall(0x807f00f8, CtrlRaceNameBalloon_PlayAnimationAtFrameAndDisable);
kmCall(0x807efe5c, CtrlRaceNameBalloon_PlayAnimationAtFrameAndDisable);

void GPVSLeaderboardUpdate_hookSetupEntries(Pages::GPVSLeaderboardUpdate* _this) {
    _this->FillRows();
    if (_this->pageId == PAGE_GPVS_LEADERBOARD_UPDATE && ExtendedTeamManager::IsActivated()) {
        for (u8 i = 0; i < _this->GetRowCount(); i++) {
            u8 playerId = Raceinfo::sInstance->playerIdInEachPosition[i];
            CtrlRaceResult* result = _this->results[i];

            nw4r::lyt::Material* mat;
            nw4r::lyt::Pane* pane;
            if (GetPlayer(Racedata::sInstance->racesScenario, playerId).playerType == PLAYER_REAL_LOCAL) {
                pane = result->layout.GetPaneByName("select_base");
                mat = pane->GetMaterial();
                pane->alpha = 255;
            } else {
                pane = result->layout.GetPaneByName("team_color_c");
                mat = pane->GetMaterial();
                pane->alpha = 255; //opaque, as on the teams' total (ExtendedTeamResultIrregularTotal.cpp)
            }

            pane->flag |= 1;

            u8 r, g, b;
            ExtendedTeamSelect::GetTeamColor(ExtendedTeamManager::sInstance->GetPlayerTeam(playerId), r, g, b);
            for (int i = 0; i < 2; i++) {
                mat->tevColours[i].r = r;
                mat->tevColours[i].g = g;
                mat->tevColours[i].b = b;
                mat->tevColours[i].a = 255;
            }
        }
    }
}

kmCall(0x8085bfc8, GPVSLeaderboardUpdate_hookSetupEntries);

void CtrlRaceResult_InitPatchAnimation(AnimationGroup* _this, u32 id, float frame) {
    if (ExtendedTeamManager::IsActivated()) {
        _this->isActive = false;
    } else {
        _this->PlayAnimationAtFrame(id, frame);
    }
}

void CtrlRaceResult_CalcSkipAnimation(AnimationGroup* _this, u32 id, float frame) {
    if (!ExtendedTeamManager::IsActivated()) {
        _this->PlayAnimationAtFrame(id, frame);
    }
}

kmCall(0x807f6318, CtrlRaceResult_CalcSkipAnimation);
kmCall(0x807f6410, CtrlRaceResult_CalcSkipAnimation);
kmCall(0x807f63a4, CtrlRaceResult_CalcSkipAnimation);
kmCall(0x807f4f74, CtrlRaceResult_InitPatchAnimation);
kmCall(0x807f4f8c, CtrlRaceResult_InitPatchAnimation);

void WifiAwardResultItem_fillPlayerResult(Pages::WifiAwardResultItem* _this, u8 playerIdx, bool isTeamVS, int localPlayerCount) {
    // 24 giocatori online: la pagina ha 12 righe, chi e' oltre il 12esimo non ne ha una
    if (!Pulsar::Players24::FitsWifiResults(playerIdx)) return;
    _this->FillResult(playerIdx, isTeamVS, localPlayerCount);

    if (ExtendedTeamManager::IsActivated()) {
        nw4r::lyt::Pane *pane, *pane2;
        nw4r::lyt::Material* mat;

        if (Racedata::sInstance->racesScenario.players[playerIdx].playerType == PLAYER_REAL_LOCAL) {
            pane = _this->layout.GetPaneByName("p_color_r");
            pane2 = _this->layout.GetPaneByName("p_color_null");
            mat = pane->GetMaterial();

            _this->SetPaneVisibility("team_color_c", false);
            _this->SetPaneVisibility("p_color_null", true);
        } else {
            pane = _this->layout.GetPaneByName("team_color_c");
            mat = pane->GetMaterial();

            _this->SetPaneVisibility("p_color_r", false);
            _this->SetPaneVisibility("p_color_null", false);
        }

        u8 r, g, b;
        ExtendedTeamSelect::GetTeamColor(ExtendedTeamManager::sInstance->GetPlayerTeam(playerIdx), r, g, b);
        for (int i = 0; i < 2; i++) {
            mat->tevColours[i].r = r;
            mat->tevColours[i].g = g;
            mat->tevColours[i].b = b;
            mat->tevColours[i].a = 255;
        }

        pane->alpha = 255;
        pane->flag |= 1;

        if (pane2) {
            pane2->alpha = 255;
            pane2->flag |= 1;
        }
    }
}

kmCall(0x806466f4, WifiAwardResultItem_fillPlayerResult);
kmCall(0x80646728, WifiAwardResultItem_fillPlayerResult);

void WiFiVSResults_InitPatchAnimation(AnimationGroup* _this, u32 id, float frame) {
    if (ExtendedTeamManager::IsActivated()) {
        _this->isActive = false;
    } else {
        _this->PlayAnimationAtFrame(id, frame);
    }
}

void WiFiVSResults_CalcSkipAnimation(AnimationGroup* _this, u32 id, float frame) {
    if (!ExtendedTeamManager::IsActivated()) {
        _this->PlayAnimationAtFrame(id, frame);
    }
}

struct TeamScore {
    ExtendedTeamID team;
    int score;
    bool present;

    TeamScore() : team(TEAM_COUNT), score(0), present(false) {}
    TeamScore(ExtendedTeamID team) : team(team), score(0), present(false) {}
};

static int sort_by_score(const void* a, const void* b) {
    return ((TeamScore*)b)->score - ((TeamScore*)a)->score;
}

void WiFiVSResults_setCongratulationText(Pages::WiFiVSResults* _this) {
    _this->SetCongratulationUIAndSound();

    if (ExtendedTeamManager::IsActivated()) {
        RacedataScenario& scenario = Racedata::sInstance->menusScenario;

        int teamCount = 0;
        TeamScore scores[TEAM_COUNT];
        for (int i = 0; i < TEAM_COUNT; i++) {
            scores[i].team = (ExtendedTeamID)i;
        }

        const u32 racerCount = ExtendedTeamManager::GetRacerCount(); //24 in a 24 players room
        for (int i = 0; i < racerCount; i++) {
            ExtendedTeamID team = ExtendedTeamManager::sInstance->GetPlayerTeam(i);
            if (team >= TEAM_COUNT) continue;
            if (!scores[team].present) {
                teamCount++;
                scores[team].present = true;
            }

            scores[team].score += GetPlayer(scenario, i).score;
        }

        qsort(scores, TEAM_COUNT, sizeof(TeamScore), sort_by_score);

        Text::Info info;
        info.bmgToPass[0] = ExtendedTeamSelect::GetTeamNameBmg(scores[0].team);

        _this->congratulations.SetMessage(BMG_EXTENDEDTEAMS_WINNER + (scores[0].score == scores[1].score), &info);
    }
}

kmCall(0x80646128, WiFiVSResults_setCongratulationText);

kmCall(0x80645fe0, WiFiVSResults_InitPatchAnimation);
kmCall(0x80645ff8, WiFiVSResults_InitPatchAnimation);
kmCall(0x80646010, WiFiVSResults_InitPatchAnimation);
kmCall(0x80645a8c, WiFiVSResults_CalcSkipAnimation);
kmCall(0x80645a74, WiFiVSResults_CalcSkipAnimation);
kmCall(0x80645a58, WiFiVSResults_CalcSkipAnimation);
kmCall(0x80645a38, WiFiVSResults_CalcSkipAnimation);
kmCall(0x80645b0c, WiFiVSResults_CalcSkipAnimation);
kmCall(0x80645b28, WiFiVSResults_CalcSkipAnimation);
kmCall(0x80645b74, WiFiVSResults_CalcSkipAnimation);
kmCall(0x80645bac, WiFiVSResults_CalcSkipAnimation);

}  // namespace UI
}  // namespace Pulsar
