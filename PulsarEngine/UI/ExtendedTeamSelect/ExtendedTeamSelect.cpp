#include <UI/ExtendedTeamSelect/ExtendedTeamSelect.hpp>
#include <MarioKartWii/UI/Page/Other/FriendRoom.hpp>
#include <MarioKartWii/UI/Page/Other/Message.hpp>
#include <MarioKartWii/RKNet/RKNetController.hpp>
#include <Network/GPReport.hpp>
#include <core/nw4r/ut/Misc.hpp>
#include <MarioKartWii/System/random.hpp>
#include <Race/Players24/Players24.hpp>
#include <Race/Players24/Online24.hpp>

namespace Pulsar {
namespace UI {

ExtendedTeamSelect::ExtendedTeamSelect() {
    //Decided when the room's section is made, before anyone knows the room will have 24 players
    entryCount = Players24::IsReady() ? MAX_ENTRIES : 12;
    lastEntryCount = 0xFF;
    hasBackButton = false;
    externControlCount = 0;
    internControlCount = TEAM_ENTRY_0 + entryCount * 2;
    extraControlNumber = 0;
    controlSources = 2;
    titleBmg = 0;
    nextPageId = PAGE_CHARACTER_SELECT;
    prevPageId = PAGE_FRIEND_ROOM;
    nextSection = SECTION_NONE;
    movieStartFrame = -1;
    isLocked = false;
    activePlayerBitfield = 1;

    this->shouldDisconnect = false;
    this->isHost = false;
    this->onBackPressHandler.subject = this;
    this->onBackPressHandler.ptmf = &ExtendedTeamSelect::OnBackPress;

    this->onFrontPressHandler.subject = this;
    this->onFrontPressHandler.ptmf = &ExtendedTeamSelect::OnFrontPress;

    this->onBackClickHandler.subject = this;
    this->onBackClickHandler.ptmf = &ExtendedTeamSelect::OnBackButtonClick;

    this->onStartRaceClickHandler.subject = this;
    this->onStartRaceClickHandler.ptmf = &ExtendedTeamSelect::OnStartRaceClick;

    this->onStartRaceSelectHandler.subject = this;
    this->onStartRaceSelectHandler.ptmf = &ExtendedTeamSelect::OnStartRaceSelect;

    this->onArrowClickHandler.subject = this;
    this->onArrowClickHandler.ptmf = &ExtendedTeamSelect::OnArrowClick;

    this->onArrowSelectHandler.subject = this;
    this->onArrowSelectHandler.ptmf = &ExtendedTeamSelect::OnArrowSelect;

    this->controlsManipulatorManager.Init(1, false);
    this->SetManipulatorManager(this->controlsManipulatorManager);

    this->controlsManipulatorManager.SetGlobalHandler(FORWARD_PRESS, onFrontPressHandler, false, false);
    this->controlsManipulatorManager.SetGlobalHandler(BACK_PRESS, onBackPressHandler, false, false);

    this->manager = ExtendedTeamManager::sInstance;
}

void ExtendedTeamSelect::OnInit() {
    MenuInteractable::OnInit();
}

void ExtendedTeamSelect::BeforeEntranceAnimations() {
    MenuInteractable::BeforeEntranceAnimations();

    Pages::FriendRoomManager* friendRoomManager = SectionMgr::sInstance->curSection->Get<Pages::FriendRoomManager>();

    this->isHost = RKNet::Controller::sInstance->roomType == RKNet::ROOMTYPE_FROOM_HOST;
    this->instructionText.SetMessage(this->isHost ? BMG_TEAM_SELECT : BMG_EXTENDEDTEAMS_NONHOST_TITLE);

    // No back button to hide since it is not loaded
    // this->backButton.isHidden = this->manager->hasFriendRoomStarted;
    // this->backButton.manipulator.inaccessible = this->manager->hasFriendRoomStarted;

    this->miiGroup = &friendRoomManager->miiGroup;
    this->PlaceEntries(ExtendedTeamManager::IsRoom24());
    this->lastEntryCount = 0xFF;
    this->manager->ClearAidTeams();

    this->shouldDisconnect = false;

    this->teamPlayerArrows[0].SelectInitial(0);
}

void ExtendedTeamSelect::BeforeExitAnimations() {
    MenuInteractable::BeforeExitAnimations();

    // Report team info to GPCM
    if (this->manager->hasFriendRoomStarted) {
        RKNet::Controller* controller = RKNet::Controller::sInstance;
        RKNet::ControllerSub& sub = controller->subs[controller->currentSub];

        u8 numPlayersOnAid = sub.localPlayerCount; //connectionUserDatas stops at aid 11, a 24 players room goes on
        for (int playerOnAid = 0; playerOnAid < numPlayersOnAid; playerOnAid++) {
            char buffer[64];
            snprintf(buffer, sizeof(buffer), "hi=%d|tm=%d", playerOnAid, this->manager->GetPlayerTeamByAID(sub.localAid, playerOnAid));
            Network::Report("wl:mkw_extended_teams", buffer);
        }
    }
}

void ExtendedTeamSelect::OnResume() {
    MenuInteractable::OnResume();

    RKNet::Controller* controller = RKNet::Controller::sInstance;
    RKNet::ControllerSub& sub = controller->subs[controller->currentSub];

    if (sub.localPlayerCount > 1) {
        SectionMgr::sInstance->SetNextSection(SECTION_P2_WIFI_FROM_FROOM_RACE, 0);
    } else {
        SectionMgr::sInstance->SetNextSection(SECTION_P1_WIFI_FROM_FROOM_RACE, 0);
    }

    SectionMgr::sInstance->RequestSceneChange(0.0, 0xff);
}

void ExtendedTeamSelect::BeforeControlUpdate() {
    Pages::FriendRoomManager* friendRoomManager = SectionMgr::sInstance->curSection->Get<Pages::FriendRoomManager>();
    friendRoomManager->unknownStruct.Update();
    this->manager->Update();

    this->busySymbol.isHidden = this->isHost && !this->manager->IsWaitingStatus();
    this->startRaceButton.isHidden = !this->busySymbol.isHidden || !this->manager->hasFriendRoomStarted;
    this->startRaceButton.manipulator.inaccessible = !this->busySymbol.isHidden || !this->manager->hasFriendRoomStarted;

    if (this->manager->IsDoneStatus())
        this->OnStartRaceClick(this->startRaceButton, 0);

    const RKNet::Controller* controller = RKNet::Controller::sInstance;
    const u8 localAid = controller->subs[controller->currentSub].localAid;

    u8 aids[MAX_ENTRIES];
    u8 slots[MAX_ENTRIES];
    u8 miiIdxs[MAX_ENTRIES];
    const u32 count = this->GetEntries(aids, slots, miiIdxs, this->entryCount);

    /*
    Read before the rows are given their players again: a row's team is its player's. A player no row has yet keeps
    the row's own team: the host's teams reach a console by row (HandleExtendedTeamUpdates), with the room's start,
    before this page has put anyone in its rows. Giving them aid % TEAM_COUNT instead threw away what the host had
    chosen, a different draw on every console, until the host changed a team again.
    */
    //The other consoles only have the host's teams, sent by row (the rows are the same everywhere): their rows keep them
    ExtendedTeamID savedTeams[MAX_ENTRIES];
    bool isNewLayout = count != this->lastEntryCount;
    for (u32 i = 0; i < count; i++) {
        savedTeams[i] = this->isHost ? this->manager->GetPlayerTeamByAID(aids[i], slots[i]) : TEAM_COUNT;
        if (savedTeams[i] >= TEAM_COUNT) savedTeams[i] = this->manager->GetPlayerTeamDeprecated(i);
        if (savedTeams[i] >= TEAM_COUNT) savedTeams[i] = (ExtendedTeamID)(aids[i] % TEAM_COUNT);
        const u8 entry = aids[i] * 2 + slots[i];
        if (entry != this->lastEntries[i]) isNewLayout = true;
        this->lastEntries[i] = entry;
    }
    this->lastEntryCount = count;

    for (u32 i = 0; i < count; i++) {
        LayoutUIControl& entry = this->teamPlayerControl[i];
        const u8 aid = aids[i];
        Mii* mii = miiIdxs[i] < 24 ? this->miiGroup->GetMii(miiIdxs[i]) : static_cast<Mii*>(nullptr);
        entry.SetPaneVisibility("chara_icon", mii != nullptr);
        entry.SetPaneVisibility("chara_icon_sha", mii != nullptr);
        if (mii != nullptr) {
            Text::Info textInfo;
            textInfo.miis[0] = mii;
            entry.SetMiiPane("chara_icon", *this->miiGroup, miiIdxs[i], 2);
            entry.SetMiiPane("chara_icon_sha", *this->miiGroup, miiIdxs[i], 2);
            entry.SetTextBoxMessage("mii_name", BMG_MII_NAME, &textInfo);
        } else {
            entry.ResetTextBoxMessage("mii_name"); //a console of a 24 players room whose Mii is missing
        }

        this->manager->SetPlayerIndexes(i, miiIdxs[i], aid, slots[i]);
        this->UpdatePlayerTeam(i, savedTeams[i]);

        entry.isHidden = false;
        this->teamPlayerArrows[i].isHidden = !this->isHost;
        this->teamPlayerArrows[i].manipulator.inaccessible = !this->isHost;

        const u32 frame = localAid == aid ? 0 : 1;
        entry.animator.GetAnimationGroupById(1).PlayAnimationAtFrame(frame, 0.0f);  // Local::Local / Local::NetOther
        entry.animator.GetAnimationGroupById(2).PlayAnimationAtFrame(frame, 0.0f);  // FlashLocal::FlashLocal / FlashNetOther
    }

    for (u32 i = count; i < this->entryCount; i++) {
        this->teamPlayerControl[i].isHidden = true;
        this->teamPlayerArrows[i].isHidden = true;
        this->teamPlayerArrows[i].manipulator.inaccessible = true;
    }

    this->playerCount = count;

    //Someone joined or left: the rows moved, the other consoles need the host's teams again in the new order
    if (isNewLayout && this->isHost && this->manager->hasFriendRoomStarted) this->manager->SendUpdateTeamsPacket();

    if (this->playerCount <= 1 && (this->manager->IsSelectingStatus() || this->manager->IsWaitingStatus()) && !this->shouldDisconnect) {
        Pages::MessageBox* messageBox = SectionMgr::sInstance->curSection->Get<Pages::MessageBox>();
        messageBox->Reset();
        messageBox->SetMessageWindowText(BMG_DISCONNECTED_FROM_OTHER_PLAYERS);
        this->AddPageLayer(Pages::MessageBox::id, 0);
        this->shouldDisconnect = true;
    }
}

void ExtendedTeamSelect::AfterControlUpdate() {
    if (this->isHost && this->manager->IsDoneStatus()) {
        this->nextPageId = PAGE_CHARACTER_SELECT;
        this->EndStateAnimated(0, this->startRaceButton.GetAnimationFrameSize());
    }
}

int ExtendedTeamSelect::GetActivePlayerBitfield() const {
    return this->activePlayerBitfield;
}

int ExtendedTeamSelect::GetPlayerBitfield() const {
    return this->playerBitfield;
}

ManipulatorManager& ExtendedTeamSelect::GetManipulatorManager() {
    return this->controlsManipulatorManager;
}

UIControl* ExtendedTeamSelect::CreateExternalControl(u32 id) {
    return nullptr;
}

/*
12 players: every player of aids 0-11, Mii aid * 2 + slot. A 24 players room: every console of aids 0-23 (one player
each), the Mii of its bubble (Race/Players24/Online24Room.cpp), as on the red/blue page (TeamSelect::GetEntries).
*/
u32 ExtendedTeamSelect::GetEntries(u8* aids, u8* slots, u8* miiIdxs, u32 maxCount) const {
    u32 count = 0;
    if (ExtendedTeamManager::IsRoom24()) {
        for (u8 aid = 0; aid < ExtendedTeamManager::MAX_AIDS; aid++) {
            const u8 players = Players24::PlayersAtAid(aid);
            for (u8 slot = 0; slot < players && count < maxCount; slot++) {
                aids[count] = aid;
                slots[count] = slot;
                miiIdxs[count] = slot == 0 ? Players24::RoomMiiOfAid(aid) : 0xFF;
                count++;
            }
        }
        return count;
    }

    const RKNet::Controller* controller = RKNet::Controller::sInstance;
    const RKNet::ControllerSub* sub = &controller->subs[0];
    if (sub->connectionUserDatas[sub->localAid].playersAtConsole == 0) sub = &controller->subs[1];
    for (u8 aid = 0; aid < 12; aid++) {
        if (sub->availableAids & (1 << aid)) {
            const u8 players = sub->connectionUserDatas[aid].playersAtConsole;
            for (u8 slot = 0; slot < players && count < maxCount; slot++) {
                aids[count] = aid;
                slots[count] = slot;
                miiIdxs[count] = aid * 2 + slot;
                count++;
            }
        }
    }
    return count;
}

/*
24 rows: the pack's 12 (Member00-11 in two columns at x -170 and 170, their arrows at -25 and 25, a row every 40 from
y 120) in the same two columns, 12 rows each, scaled to 0.58 around x 0 and a row every 25 from y 124: row 2k and
2k + 1 side by side, from the variants of row k % 6. The screen is 608 wide whatever the TV (16:9 stretches it), so
the rows stay inside x -150 to 150. The control's four transforms, the third being the animation's delta, which stays;
12 rows put back what was loaded.
*/
void ExtendedTeamSelect::PlaceEntries(bool is24) {
    const float scale = 0.58f;
    for (u32 idx = 0; idx < this->entryCount; idx++) {
        UIControl* controls[2] = {&this->teamPlayerControl[idx], &this->teamPlayerArrows[idx]};
        const PositionAndScale* loaded[2] = {this->entryTransforms[idx], this->arrowTransforms[idx]};
        const float rowY = 124.0f - 25.0f * (idx / 2);
        const float baseY = this->entryTransforms[idx][0].position.y;
        for (int c = 0; c < 2; c++) {
            PositionAndScale* transforms = controls[c]->positionAndscale;
            for (int i = 0; i < 4; i++) {
                if (i == 2) continue;
                const PositionAndScale& base = loaded[c][i];
                transforms[i].position.x = is24 ? base.position.x * scale : base.position.x;
                transforms[i].position.y = is24 ? rowY + (base.position.y - baseY) * scale : base.position.y;
                transforms[i].scale.x = is24 ? base.scale.x * scale : base.scale.x;
                transforms[i].scale.z = is24 ? base.scale.z * scale : base.scale.z; //Vec2 is x, z
            }
        }
    }
}

UIControl* ExtendedTeamSelect::CreateControl(u32 id) {
    const u32 count = this->controlCount;
    this->controlCount++;
    if (id == INSTRUCTION_TEXT) {
        this->AddControl(count, this->instructionText, 1);
        this->instructionText.Load();
        this->instructionText.SetMessage(BMG_TEAM_SELECT);
        this->instructionText.layout.GetPaneByName("message_nul")->trans.y -= 12.0f;
        this->instructionText.layout.GetPaneByName("text_null")->trans.y -= 12.0f;
        this->instructionText.layout.GetPaneByName("text")->trans.y -= 12.0f;

        return &this->instructionText;
    } else if (id == BUSY_SYMBOL) {
        this->AddControl(count, this->busySymbol, 0);
        this->busySymbol.Load("message_window", "FriendRoomBusySymbol", "BusySymbol");
        return &this->busySymbol;
    } else if (id == START_RACE_BUTTON) {
        this->AddControl(count, this->startRaceButton, 0);
        this->startRaceButton.Load("button", "ExpandedTeamButton", "ExpandedTeamButton", 1, 0, false);
        this->startRaceButton.buttonId = 1;
        this->startRaceButton.SetOnClickHandler(this->onStartRaceClickHandler, 0);
        this->startRaceButton.SetOnSelectHandler(this->onStartRaceSelectHandler);
        return &this->startRaceButton;
    } else if (id >= TEAM_ENTRY_0 && id < TEAM_ENTRY_0 + this->entryCount) {
        const u32 idx = id - TEAM_ENTRY_0;
        this->AddControl(count, this->teamPlayerControl[idx], 0);

        const char* anims[] = {
            "Loop", "Loop", nullptr,
            "Local", "Local", "NetOther", nullptr,
            "LocalFlash", "FlashLocal", "FlashNetOther", nullptr,
            nullptr};

        char variant[16];
        snprintf(variant, 16, "Member%02d", idx % 12);

        ControlLoader loader(&this->teamPlayerControl[idx]);
        loader.Load("button", "ExpandedTeamPlayerEntry", variant, anims);

        this->teamPlayerControl[idx].animator.GetAnimationGroupById(0).PlayAnimationAtFrame(0, 0.0f);
        this->teamPlayerControl[idx].animator.GetAnimationGroupById(1).PlayAnimationAtFrame(1, 0.0f);
        this->teamPlayerControl[idx].animator.GetAnimationGroupById(2).PlayAnimationAtFrame(1, 0.0f);

        this->teamPlayerControl[idx].isHidden = true;
        memcpy(this->entryTransforms[idx], this->teamPlayerControl[idx].positionAndscale, sizeof(this->entryTransforms[idx]));
        return &this->teamPlayerControl[idx];
    } else if (id >= TEAM_ENTRY_0 + this->entryCount && id < TEAM_ENTRY_0 + this->entryCount * 2) {
        const u32 idx = id - TEAM_ENTRY_0 - this->entryCount;
        this->AddControl(count, this->teamPlayerArrows[idx], 0);

        char variant[16];
        snprintf(variant, 16, "player%d", idx % 12 + 1);

        this->teamPlayerArrows[idx].Load(UI::buttonFolder, "ExpandedTeamPlayerArrow", variant, 1, 0, true);
        this->teamPlayerArrows[idx].buttonId = 2 + idx;
        this->teamPlayerArrows[idx].SetOnClickHandler(this->onArrowClickHandler, 0);
        this->teamPlayerArrows[idx].SetOnSelectHandler(this->onArrowSelectHandler);

        if (idx == 0) {
            this->teamPlayerArrows[idx].SelectInitial(0);
        }

        // Rotate left-side arrows
        if (idx % 2 == 0) {
            this->teamPlayerArrows[idx].layout.layout.rootPane->rotate.z = -180.0f;
        }

        this->teamPlayerArrows[idx].isHidden = true;
        memcpy(this->arrowTransforms[idx], this->teamPlayerArrows[idx].positionAndscale, sizeof(this->arrowTransforms[idx]));
        return &this->teamPlayerArrows[idx];
    }

    return nullptr;
}

void ExtendedTeamSelect::OnBackPress(u32 hudSlotId) {
    if (!this->manager->hasFriendRoomStarted) {
        this->nextPageId = PAGE_NONE;
        this->EndStateAnimated(1, 30.0f);
    }
}

void ExtendedTeamSelect::OnStartRaceClick(PushButton& button, u32 hudSlotId) {
    Pages::FriendRoomWaiting* friendRoomWaiting = SectionMgr::sInstance->curSection->Get<Pages::FriendRoomWaiting>();

    if (!this->manager->IsInactiveStatus()) {
        if (this->isHost) {
            this->manager->SendStartRacePacket();
            if (this->manager->IsSelectingStatus()) {
                this->manager->SetStatusExternal(ExtendedTeamManager::STATUS_WAITING_POST);
            }
        } else {
            this->manager->SendAckStartRacePacket();
            this->nextPageId = PAGE_CHARACTER_SELECT;
            this->EndStateAnimated(0, this->startRaceButton.GetAnimationFrameSize());
        }

        friendRoomWaiting->countdown.SetInitial(20.0f);
        friendRoomWaiting->countdown.isActive = true;
    }
}

void ExtendedTeamSelect::OnArrowClick(PushButton& button, u32 hudSlotId) {
    u32 id = button.buttonId - 2;
    this->UpdatePlayerTeam(id, static_cast<ExtendedTeamID>((this->manager->GetPlayerTeamDeprecated(id) + 1) % TEAM_COUNT)); //the row's
    this->manager->SendUpdateTeamsPacket();
}

void ExtendedTeamSelect::UpdatePlayerTeam(u32 idx, ExtendedTeamID team) {
    this->manager->SetPlayerTeam(idx, team);
    if (idx >= this->entryCount) return; //24 rows, 12 if the 24 players patches are off
    ExtendedTeamSelect::ChangeVRButtonColors(this->teamPlayerControl[idx], team);

    u8 nr, ng, nb;
    ExtendedTeamSelect::GetTeamColor(static_cast<ExtendedTeamID>((team + 1) % TEAM_COUNT), nr, ng, nb);

    nw4r::lyt::Material* arrowBorder = this->teamPlayerArrows[idx].layout.GetPaneByName("border")->GetMaterial();
    arrowBorder->tevColours[0].r = nr;
    arrowBorder->tevColours[0].g = ng;
    arrowBorder->tevColours[0].b = nb;
    arrowBorder->tevColours[0].a = 255;
    arrowBorder->tevColours[1].r = nr;
    arrowBorder->tevColours[1].g = ng;
    arrowBorder->tevColours[1].b = nb;
    arrowBorder->tevColours[1].a = 255;
}

void ExtendedTeamSelect::UpdatePlayerTeamByAID(u8 aid, u8 playerIdOnConsole, ExtendedTeamID team) {
    for (int i = 0; i < this->entryCount; ++i) {
        if (this->manager->GetPlayerAID(i, playerIdOnConsole) == aid) {
            this->UpdatePlayerTeam(i, team);
        }
    }
}

const void ExtendedTeamSelect::ChangeVRButtonColors(LayoutUIControl& button, ExtendedTeamID team) {
    button.SetPaneVisibility("blue_null", false);
    button.SetPaneVisibility("red_null", true);

    nw4r::lyt::Pane* teamColorPane1 = button.layout.GetPaneByName("black_parts_r_l");
    nw4r::lyt::Pane* teamColorPane2 = button.layout.GetPaneByName("black_parts_r_r");
    nw4r::lyt::Material* teamColor1 = teamColorPane1->GetMaterial();
    nw4r::lyt::Material* teamColor2 = teamColorPane2->GetMaterial();
    teamColorPane1->alpha = teamColorPane2->alpha = 255;

    u8 r, g, b;
    ExtendedTeamSelect::GetTeamColor(team, r, g, b);

    for (int i = 0; i < 2; i++) {
        teamColor1->tevColours[i].r = teamColor2->tevColours[i].r = r;
        teamColor1->tevColours[i].g = teamColor2->tevColours[i].g = g;
        teamColor1->tevColours[i].b = teamColor2->tevColours[i].b = b;
        teamColor1->tevColours[i].a = teamColor2->tevColours[i].a = 255;
    }
}

struct InternalTeamColor {
    u8 color[3];
    u8 text1[3];  // Lighter color
    u8 text2[3];  // Darker color
};

static const InternalTeamColor TEAM_COLORS[TEAM_COUNT] = {
    {// TEAM_RED
     {255, 0, 0},
     {230, 70, 0},
     {180, 30, 0}},
    {// TEAM_ORANGE
     {255, 165, 0},
     {255, 165, 0},
     {255, 165, 0}},
    {// TEAM_YELLOW
     {255, 255, 0},
     {255, 255, 0},
     {255, 255, 0}},
    {// TEAM_GREEN
     {0, 255, 0},
     {0, 255, 0},
     {0, 255, 0}},
    {// TEAM_BLUE
     {0, 64, 255},
     {0, 180, 255},
     {80, 80, 255}},
    {// TEAM_PURPLE
     {128, 0, 128},
     {128, 0, 128},
     {128, 0, 128}

    }};

//The colour each team shows in an offline set, shuffled on its first race (ConfigureOfflineTeams); the rooms keep the
//order, so that every console shows the same colours
static ExtendedTeamID teamColors[TEAM_COUNT] = {TEAM_RED, TEAM_ORANGE, TEAM_YELLOW, TEAM_GREEN, TEAM_BLUE, TEAM_PURPLE};

static ExtendedTeamID GetShownColor(ExtendedTeamID team) {
    return ExtendedTeamManager::IsOfflineActivated() ? teamColors[team] : team;
}

void ExtendedTeamSelect::ResetTeamColors() {
    for (u32 i = 0; i < TEAM_COUNT; ++i) teamColors[i] = static_cast<ExtendedTeamID>(i);
}

void ExtendedTeamSelect::RandomizeTeamColors() {
    ResetTeamColors();
    Random random;
    for (u32 i = TEAM_COUNT; i > 1; --i) {
        const u32 other = random.NextLimited(i);
        const ExtendedTeamID color = teamColors[i - 1];
        teamColors[i - 1] = teamColors[other];
        teamColors[other] = color;
    }
}

//The team names are colour names ("Team Red"), so they follow the colour
u32 ExtendedTeamSelect::GetTeamNameBmg(ExtendedTeamID team) {
    return BMG_EXTENDEDTEAMS_TEAM_NAME + (team < TEAM_COUNT ? GetShownColor(team) : team);
}

void ExtendedTeamSelect::GetTeamColor(ExtendedTeamID team, u8& r, u8& g, u8& b) {
    if (team >= TEAM_COUNT) {
        r = 0;
        g = 0;
        b = 0;
    } else {
        const ExtendedTeamID color = GetShownColor(team);
        r = TEAM_COLORS[color].color[0];
        g = TEAM_COLORS[color].color[1];
        b = TEAM_COLORS[color].color[2];
    }
}

}  // namespace UI
}  // namespace Pulsar
