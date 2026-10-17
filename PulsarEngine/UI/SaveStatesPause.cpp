#include <kamek.hpp>
#include <core/nw4r/lyt/Pane.hpp>
#include <MarioKartWii/Archive/ArchiveMgr.hpp>
#include <MarioKartWii/UI/Page/RaceMenu/TTPause.hpp>
#include <Race/SaveStates.hpp>
#include <UI/UI.hpp>

namespace Pulsar {
namespace UI {

/*
With save states on, the time trial pause gets Save State and Load State between Restart and Change Course, in place of
the Minus combo (no feedback, hard to get right). They use two variants of RaceMenu::buttonVariants that this pause never
has, ButtonGoFriendRoom (0x1d) and ButtonNotGoFriendRoom (0x1e), so those are their buttonIds; PauseMenuSaveStates.brctr in
RaceAssets.szs places them with the game's five. A click leaves a request to SaveStates and resumes the race as Continue
does. Load State is greyed out until a state has been saved.
*/
class SaveStatesPause : public Pages::TTPause {
public:
    void OnButtonClick(PushButton& button, u32 hudSlotId);
};

static const u32 buttonCount = 7;
static const u32 saveButtonIdx = 2;
static const u32 loadButtonIdx = 3;
static const s32 continueButtonId = 0;
//The game's array is 0 Continue, 2 Restart, 5 Change Course, 6 Change Character, 1 Quit
static const u32 variants[buttonCount] = { 0, 2, 0x1d, 0x1e, 5, 6, 1 };

//A pack whose RaceAssets.szs predates the brctr keeps the game's pause: loading the buttons from a missing brctr crashes
//in PushButton::Load (a Code.pul updated without its assets, as the SD of the console launcher had)
static bool HasButtons() {
    if(!SaveStates::IsEnabled()) return false;
    const ArchiveMgr* archiveMgr = ArchiveMgr::sInstance;
    return archiveMgr != nullptr && archiveMgr->GetFile(ARCHIVE_HOLDER_UI, "button/ctrl/PauseMenuSaveStates.brctr") != nullptr;
}

static u32 GetButtonCount(const Pages::TTPause& page) {
    if(HasButtons()) return buttonCount;
    return page.Pages::TTPause::GetButtonCount();
}
kmWritePointer(0x808bded8, GetButtonCount); //TTPause vtable 0x6c

static const u32* GetVariantsIdxArray(const Pages::TTPause& page) {
    if(HasButtons()) return variants;
    return page.Pages::TTPause::GetVariantsIdxArray();
}
kmWritePointer(0x808bdedc, GetVariantsIdxArray); //0x70

static const char* GetButtonsBRCTRName(const Pages::TTPause& page) {
    if(HasButtons()) return "PauseMenuSaveStates";
    return page.Pages::TTPause::GetButtonsBRCTRName();
}
kmWritePointer(0x808bdee4, GetButtonsBRCTRName); //0x78

static void OnActivate(Pages::TTPause& page) {
    page.Pages::RaceMenu::OnActivate();
    if(page.buttonCount != buttonCount || !HasButtons()) return;
    page.onButtonClickHandler.ptmf = &SaveStatesPause::OnButtonClick;

    PushButton& save = page.buttons[saveButtonIdx];
    save.buttonId = variants[saveButtonIdx]; //a click turns it into Continue
    save.SetMessage(BMG_SAVESTATE_SAVE);

    PushButton& load = page.buttons[loadButtonIdx];
    load.buttonId = variants[loadButtonIdx];
    load.SetMessage(BMG_SAVESTATE_LOAD);
    const bool hasState = SaveStates::HasState();
    load.manipulator.inaccessible = !hasState;
    nw4r::lyt::Pane* root = load.rootPane;
    if(root != nullptr) {
        root->alpha = hasState ? 0xFF : 0x60;
        root->flag |= 1 << 1; //influenced alpha: the button's panes fade with it
    }
}
kmWritePointer(0x808bde9c, OnActivate); //0x30

//The id is not put back: the game may still read it while the page closes, and OnActivate sets it again
void SaveStatesPause::OnButtonClick(PushButton& button, u32 hudSlotId) {
    if(button.buttonId == variants[saveButtonIdx]) SaveStates::SetRequest(SaveStates::REQUEST_SAVE);
    else if(button.buttonId == variants[loadButtonIdx]) {
        if(!SaveStates::HasState()) return;
        SaveStates::SetRequest(SaveStates::REQUEST_LOAD);
    }
    else return this->RaceMenu::OnButtonClick(button, hudSlotId);
    button.buttonId = continueButtonId;
    this->RaceMenu::OnButtonClick(button, hudSlotId);
}

}//namespace UI
}//namespace Pulsar
