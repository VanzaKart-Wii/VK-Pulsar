#include <UI/RoomKick/RoomKickPage.hpp>
#include <Race/Players24/Players24.hpp>
#include <Race/Players24/Online24.hpp>

namespace Pulsar {
namespace UI {

RoomKickPage::RoomKickPage() {
    //Made with the room's section, before anyone knows the room will have 24 players: 24 whenever there can be 24
    miiCount = Players24::IsReady() ? maxMiis : 12;
    shownMiis = 12;
    hasBackButton = true;
    externControlCount = 0;
    internControlCount = miiCount + 1;
    extraControlNumber = 0;
    controlSources = 2;
    titleBmg = BMG_KICK_BOTTOM;
    nextPageId = PAGE_NONE;
    prevPageId = PAGE_FRIEND_ROOM;
    nextSection = SECTION_NONE;
    movieStartFrame = -1;
    isLocked = false;
    activePlayerBitfield = 1;

    playerCount = 0;
    selectedIdx = -1;
    kickedCount = 0;

    onButtonClickHandler.subject = this;
    onButtonClickHandler.ptmf = &RoomKickPage::OnButtonClick;
    onButtonSelectHandler.subject = this;
    onButtonSelectHandler.ptmf = &RoomKickPage::OnButtonSelect;
    onButtonDeselectHandler.subject = this;
    onButtonDeselectHandler.ptmf = &RoomKickPage::OnButtonDeselect;
    onBackPressHandler.subject = this;
    onBackPressHandler.ptmf = &RoomKickPage::OnBackPress;
    onYesNoClickHandler.subject = this;
    onYesNoClickHandler.ptmf = &RoomKickPage::OnYesNoClick;

    this->controlsManipulatorManager.Init(1, false);
    this->SetManipulatorManager(controlsManipulatorManager);
    this->controlsManipulatorManager.SetGlobalHandler(START_PRESS, onStartPressHandler, false, false);
    this->controlsManipulatorManager.SetGlobalHandler(BACK_PRESS, onBackPressHandler, false, false);
    activePlayerBitfield = 1;
}

void RoomKickPage::OnInit() {
    this->miiGroup = &SectionMgr::sInstance->curSection->Get<Pages::FriendRoomManager>()->miiGroup;
    Menu::OnInit();
}

void RoomKickPage::BeforeEntranceAnimations() {
    MenuInteractable::BeforeEntranceAnimations();

    this->nextPageId = PAGE_NONE;
    this->prevPageId = PAGE_FRIEND_ROOM;

    const bool is24 = this->miiCount > 12 && Players24::IsHostingRoom24();
    this->shownMiis = is24 ? this->miiCount : 12;
    this->PlaceMiis(is24);
}

/*
24 Miis: the pack's KickMii0-11 (two rows of 6, x -150 to 150 every 60, y 75 and -55) as three rows of 8, x -210 to
210 every 60 and y 100, 30 and -40, above the name (the menus are 608 wide whatever the TV). The control's four
transforms, the third being the animation's delta, which stays; 12 Miis put back what was loaded.
*/
void RoomKickPage::PlaceMiis(bool is24) {
    for(u32 idx = 0; idx < this->miiCount; ++idx) {
        const PositionAndScale* loaded = this->miiTransforms[idx];
        const float dx = is24 ? -210.0f + 60.0f * (idx % 8) - loaded[0].position.x : 0.0f;
        const float dy = is24 ? 100.0f - 70.0f * (idx / 8) - loaded[0].position.y : 0.0f;
        PositionAndScale* transforms = this->miis[idx].positionAndscale;
        for(int i = 0; i < 4; ++i) {
            if(i == 2) continue;
            transforms[i].position.x = loaded[i].position.x + dx;
            transforms[i].position.y = loaded[i].position.y + dy;
        }
    }
}

void RoomKickPage::BeforeControlUpdate() {
    const RKNet::Controller* controller = RKNet::Controller::sInstance;
    const RKNet::ControllerSub* sub = &controller->subs[0];
    if(sub->connectionUserDatas[sub->localAid].playersAtConsole == 0)
        sub = &controller->subs[1];

    //A 24 players room: every console of aids 0-23 (one player each), the Mii of its bubble (Race/Players24/Online24Room.cpp)
    const bool is24 = this->shownMiis > 12;
    const u8 localAid = controller->subs[controller->currentSub].localAid;
    int idx = 0;
    for(int aid = 0; aid < (is24 ? 24 : 12); ++aid) {
        const u8 players = is24 ? Players24::PlayersAtAid(aid)
            : (sub->availableAids & (1 << aid)) ? sub->connectionUserDatas[aid].playersAtConsole : 0;
        for(int player = 0; player < players && idx < this->shownMiis; ++player) {
            this->miiIdx[idx] = is24 ? (player == 0 ? Players24::RoomMiiOfAid(aid) : 0xFF) : aid * 2 + player;
            this->aidIdx[idx] = aid;

            PushButton& mii = this->miis[idx];
            mii.isHidden = false;
            mii.manipulator.inaccessible = false;
            const bool hasMii = this->miiIdx[idx] < maxMiis && this->miiGroup->GetMii(this->miiIdx[idx]) != nullptr;
            static const char* panes[5] = { "chara", "chara_shadow", "chara_c_down", "chara_light_01", "chara_light_02" };
            for(int pane = 0; pane < 5; ++pane) {
                if(hasMii) mii.SetMiiPane(panes[pane], *this->miiGroup, this->miiIdx[idx], 2);
                else mii.SetPicturePane(panes[pane], "no_linkmii"); //a console of a 24 players room whose Mii is missing
            }

            if (aid == (is24 ? localAid : sub->localAid)) {
                this->miis[idx].animator.GetAnimationGroupById(4).PlayAnimationAtFrame(2, 0.0f);
            } else {
                this->miis[idx].animator.GetAnimationGroupById(4).PlayAnimationAtFrame(1, 0.0f);
            }

            mii.SetPaneVisibility("w_null", true);

            ++idx;
        }
    }

    this->playerCount = idx;

    for(int remIdx = idx; remIdx < this->miiCount; ++remIdx) {
        this->miis[remIdx].isHidden = true;
        this->miis[remIdx].manipulator.inaccessible = true;
        this->miis[remIdx].SetPicturePane("chara", "no_linkmii");
        this->miis[remIdx].SetPicturePane("chara_shadow", "no_linkmii");
        this->miis[remIdx].SetPicturePane("chara_c_down", "no_linkmii");
        this->miis[remIdx].SetPicturePane("chara_light_01", "no_linkmii");
        this->miis[remIdx].SetPicturePane("chara_light_02", "no_linkmii");
        
        this->miis[remIdx].animator.GetAnimationGroupById(4).PlayAnimationAtFrame(0, 0.0f);
      
        this->miis[remIdx].SetPaneVisibility("w_null", false);
    }
}

UIControl* RoomKickPage::CreateControl(u32 id) {
    const u32 count = this->controlCount;
    char variant[0x40];
    if(id < this->miiCount) {
        this->AddControl(count, this->miis[id], 0);
        snprintf(variant, 0x40, "KickMii%d", id % 12);

        const char *anims[] = {
            "State", "Offline", "Online", "RandomMatching", "FriendParent", nullptr,
            nullptr,
        };

        this->miis[id].LoadWithAnims(anims, "button", "KickMii", variant, 1, 0);
        memcpy(this->miiTransforms[id], this->miis[id].positionAndscale, sizeof(this->miiTransforms[id]));
        
        this->miis[id].animator.GetAnimationGroupById(4).PlayAnimationAtFrame(1, 0.0f);
        this->miis[id].buttonId = id;
        this->miis[id].SetOnClickHandler(this->onButtonClickHandler, 0);
        this->miis[id].SetOnSelectHandler(this->onButtonSelectHandler);
        this->controlCount++;
        return &this->miis[id];
    }
    else if(id == this->miiCount) {
        this->AddControl(count, this->name, 0);
        ControlLoader loader(&this->name);
        const char* brctr = "TeamName";
        loader.Load(UI::controlFolder, brctr, brctr, nullptr);
        
        this->controlCount++;
        return &this->name;
    }

    return nullptr;
}

int RoomKickPage::GetActivePlayerBitfield() const {
    return this->activePlayerBitfield;
}

int RoomKickPage::GetPlayerBitfield() const {
    return this->playerBitfield;
}

ManipulatorManager& RoomKickPage::GetManipulatorManager() {
    return this->controlsManipulatorManager;
}

UIControl* RoomKickPage::CreateExternalControl(u32 id) {
    return nullptr;
}

void RoomKickPage::SetButtonHandlers(PushButton& button) {
    button.SetOnClickHandler(this->onButtonClickHandler, 0);
    button.SetOnSelectHandler(this->onButtonSelectHandler);
    button.SetOnDeselectHandler(this->onButtonDeselectHandler);
}

void RoomKickPage::OnBackPress(u32 hudSlotId) {
    this->nextPageId = PAGE_NONE;
    this->prevPageId = PAGE_FRIEND_ROOM;
    this->EndStateAnimated(1, 0.0f);
}

void RoomKickPage::OnYesNoClick(u32 choice, PushButton& button) {
    if (choice == 0) {
        DWC::NodeInfo* nodes = DWC::MatchControl::sInstance->nodes;
        for (int i = 0; i < 32; ++i) {
            if (nodes[i].aid == this->aidIdx[this->selectedIdx]) {
                this->kickedPIDs[this->kickedCount % 64] = nodes[i].pid;
                ++this->kickedCount;
                break;
            }
        }

        DWC::CloseConnectionHard(this->aidIdx[this->selectedIdx]);
    }
}

void RoomKickPage::ClearKickHistory() {
    this->kickedCount = 0;
}

u32* RoomKickPage::GetKickHistory(u32& outCount) {
    outCount = this->kickedCount;
    return this->kickedPIDs;
}

void RoomKickPage::OnButtonClick(PushButton& button, u32 hudSlotId) {

    RKNet::Controller* controller = RKNet::Controller::sInstance;
    RKNet::ControllerSub* sub = &controller->subs[controller->currentSub];

    this->nextPageId = PAGE_NONE;
    this->prevPageId = PAGE_FRIEND_ROOM;

    const u32 btnIdx = button.buttonId;
    if (btnIdx < this->playerCount) {
        if (sub->localAid != this->aidIdx[btnIdx]) {
            Pages::YesNoPopUp* msgBox = SectionMgr::sInstance->curSection->Get<Pages::YesNoPopUp>();

            Text::Info info;
            const int selected = this->selectedIdx >= 0 ? this->selectedIdx : btnIdx;
            info.miis[0] = this->miiIdx[selected] < maxMiis ? this->miiGroup->GetMii(this->miiIdx[selected]) : static_cast<Mii*>(nullptr);
            this->selectedIdx = selected;
            msgBox->Reset();
            msgBox->SetMessageBoxMsg(BMG_KICK_CONFIRM, &info);
            msgBox->PrepareButton(0, BMG_YES, nullptr, 0, this->onYesNoClickHandler);
            msgBox->PrepareButton(1, BMG_NO, nullptr, 0, this->onYesNoClickHandler);

            msgBox->initialButtonIdx = 1;

            this->nextPageId = PAGE_VOTERANDOM_MESSAGE_BOX;

            this->EndStateAnimated(1, 0.0f);
        }
    }
}

void RoomKickPage::OnButtonSelect(PushButton& button, u32 hudSlotId) {
    const u32 btnIdx = button.buttonId;
    if (btnIdx < this->playerCount) {
        Mii* mii = this->miiIdx[btnIdx] < maxMiis ? this->miiGroup->GetMii(this->miiIdx[btnIdx]) : static_cast<Mii*>(nullptr);
        if(mii != nullptr) {
            Text::Info info;
            info.miis[0] = mii;
            this->name.SetMessage(BMG_MII_NAME, &info);
        }
        this->selectedIdx = btnIdx;
    }
}

}//namespace UI
}//namespace Pulsar