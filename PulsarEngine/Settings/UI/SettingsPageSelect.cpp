#include <Settings/UI/SettingsPageSelect.hpp>
#include <Settings/UI/SettingsPanel.hpp>
#include <Settings/UI/RegionPage.hpp>
#include <UI/ButtonRemap/ButtonRemapPage.hpp>
#include <Race/ButtonRemap.hpp>
#include <Settings/Settings.hpp>
#include <MarioKartWii/UI/Page/Menu/VSSettings.hpp>
#include <MarioKartWii/UI/Page/Other/SELECTStageMgr.hpp>

namespace Pulsar {
namespace UI {

SettingsPageSelect::SettingsPageSelect() {
    externControlCount = 0;
    internControlCount = Settings::Params::uiPageCount + 2;
    hasBackButton = true;
    nextPageId = PAGE_NONE;
    titleBmg = BMG_SETTINGS_TITLE;
    activePlayerBitfield = 1;
    movieStartFrame = -1;
    extraControlNumber = 0;
    isLocked = false;
    controlCount = 0;
    nextSection = SECTION_NONE;
    controlSources = 2;

    SectionId sectionId = SectionMgr::sInstance->curSection->sectionId;
    if(sectionId == SECTION_OPTIONS)
        prevPageId = PAGE_OPTIONS;
    else if((sectionId == SECTION_P1_WIFI) || (sectionId == SECTION_P1_WIFI_FROM_FROOM_RACE) ||
            (sectionId == SECTION_P1_WIFI_FROM_FIND_FRIEND) || (sectionId == SECTION_P2_WIFI) ||
            (sectionId == SECTION_P2_WIFI_FROM_FROOM_RACE))
        prevPageId = PAGE_WFC_MAIN;
    else if(sectionId >= SECTION_LICENSE_SETTINGS_MENU && sectionId <= SECTION_SINGLE_P_LIST_RACE_GHOST)
        prevPageId = PAGE_SINGLE_PLAYER_MENU;
    else
        prevPageId = PAGE_FRIEND_ROOM;

    onButtonClickHandler.subject = this;
    onButtonClickHandler.ptmf = &SettingsPageSelect::OnButtonClick;
    onButtonSelectHandler.subject = this;
    onButtonSelectHandler.ptmf = &SettingsPageSelect::OnButtonSelect;
    onButtonDeselectHandler.subject = this;
    onButtonDeselectHandler.ptmf = &SettingsPageSelect::OnButtonDeselect;
    onBackPressHandler.subject = this;
    onBackPressHandler.ptmf = &SettingsPageSelect::OnBackPress;
    onBackButtonClickHandler.subject = this;
    onBackButtonClickHandler.ptmf = &SettingsPageSelect::OnBackButtonClick;

    this->controlsManipulatorManager.Init(1, false);
    this->SetManipulatorManager(controlsManipulatorManager);
    this->controlsManipulatorManager.SetGlobalHandler(BACK_PRESS, onBackPressHandler, false, false);
}

void SettingsPageSelect::OnInit() {
    MenuInteractable::OnInit();
    this->SetTransitionSound(0, 0);
    this->backButton.SetOnClickHandler(this->onBackButtonClickHandler, 0);
}

UIControl* SettingsPageSelect::CreateControl(u32 id) {
    if(id < Settings::Params::uiPageCount) {
        PushButton& button = this->pageButtons[id];
        this->AddControl(this->controlCount++, button, 0);

        char variant[16];
        snprintf(variant, 16, "Page%d", id);

        button.Load(UI::buttonFolder, "SettingsPageSelect", variant, this->activePlayerBitfield, 0, false);
        button.buttonId = id;
        button.SetOnClickHandler(this->onButtonClickHandler, 0);
        button.SetOnSelectHandler(this->onButtonSelectHandler);
        button.SetOnDeselectHandler(this->onButtonDeselectHandler);

        button.SetMessage(Settings::Params::uiPages[id].nameBmg);

        return &button;
    }
    if(id == remapButtonId) {
        PushButton& button = this->pageButtons[id];
        this->AddControl(this->controlCount++, button, 0);

        char variant[16];
        snprintf(variant, 16, "Page%d", id);

        button.Load(UI::buttonFolder, "SettingsPageSelect", variant, this->activePlayerBitfield, 0, false);
        button.buttonId = id;
        button.SetOnClickHandler(this->onButtonClickHandler, 0);
        button.SetOnSelectHandler(this->onButtonSelectHandler);
        button.SetOnDeselectHandler(this->onButtonDeselectHandler);

        wchar_t name[16];
        const wchar_t* src = ButtonRemap::IsItalian() ? L"Comandi" : L"Controls";
        u32 len = 0;
        for(; src[len] != L'\0' && len < 15; ++len) name[len] = src[len];
        name[len] = L'\0';
        Text::Info info;
        info.strings[0] = name;
        button.SetMessage(BMG_TEXT, &info);

        return &button;
    }
    if(id == regionButtonId) {
        PushButton& button = this->pageButtons[id];
        this->AddControl(this->controlCount++, button, 0);

        char variant[16];
        snprintf(variant, 16, "Page%d", id);

        button.Load(UI::buttonFolder, "SettingsPageSelect", variant, this->activePlayerBitfield, 0, false);
        button.buttonId = id;
        button.SetOnClickHandler(this->onButtonClickHandler, 0);
        button.SetOnSelectHandler(this->onButtonSelectHandler);
        button.SetOnDeselectHandler(this->onButtonDeselectHandler);
        button.SetMessage(BMG_REGION_BUTTON);

        return &button;
    }
    return nullptr;
}

void SettingsPageSelect::SetButtonHandlers(PushButton& button) {
    button.SetOnClickHandler(this->onButtonClickHandler, 0);
    button.SetOnSelectHandler(this->onButtonSelectHandler);
    button.SetOnDeselectHandler(this->onButtonDeselectHandler);
}

void SettingsPageSelect::OnActivate() {
    this->pageButtons[0].Select(0);

    this->bottomText->SetMessage(BMG_SETTINGS_BOTTOM);

    SectionId sectionId = SectionMgr::sInstance->curSection->sectionId;
    bool isVotingSection = (sectionId >= SECTION_P1_WIFI_FROOM_VS_VOTING && sectionId <= SECTION_P2_WIFI_FROOM_COIN_VOTING) ||
                           (sectionId == SECTION_P1_WIFI_VS_VOTING) || (sectionId == SECTION_P1_WIFI_BATTLE_VOTING);
    bool isOnlineSection = (sectionId == SECTION_P1_WIFI || sectionId == SECTION_P2_WIFI ||
                            sectionId == SECTION_P1_WIFI_FROM_FROOM_RACE || sectionId == SECTION_P2_WIFI_FROM_FROOM_RACE ||
                            sectionId == SECTION_P1_WIFI_FROM_FIND_FRIEND || sectionId == SECTION_P2_WIFI_FROM_FIND_FRIEND);

    for(int i = 0; i < Settings::Params::uiPageCount; ++i) {
        //Misc (language, patches) reloads the menus when it changes
        bool isHidden = false;
        if(isVotingSection) isHidden = i == Settings::UIPAGE_KO || i == Settings::UIPAGE_OTT || i == Settings::UIPAGE_MISC;
        if(isOnlineSection) isHidden |= i == Settings::UIPAGE_MISC;

        this->pageButtons[i].isHidden = isHidden;
        this->pageButtons[i].manipulator.inaccessible = isHidden;
    }
    //As in rr-pulsar, only offline: the Region page takes the WFC section (the one with the globe) for itself
    const bool regionHidden = sectionId < SECTION_SINGLE_P_FROM_MENU || sectionId > SECTION_SINGLE_P_LIST_RACE_GHOST;
    this->pageButtons[regionButtonId].isHidden = regionHidden;
    this->pageButtons[regionButtonId].manipulator.inaccessible = regionHidden;

    MenuInteractable::OnActivate();
}

const ut::detail::RuntimeTypeInfo* SettingsPageSelect::GetRuntimeTypeInfo() const {
    return Pages::VSSettings::typeInfo;
}

int SettingsPageSelect::GetActivePlayerBitfield() const {
    return this->activePlayerBitfield;
}

int SettingsPageSelect::GetPlayerBitfield() const {
    return this->playerBitfield;
}

ManipulatorManager& SettingsPageSelect::GetManipulatorManager() {
    return this->controlsManipulatorManager;
}

void SettingsPageSelect::OnBackPress(u32 hudSlotId) {
    this->backButton.SelectFocus();
    this->LoadPrevPage(this->backButton);
}

void SettingsPageSelect::OnBackButtonClick(PushButton& button, u32 hudSlotId) {
    this->OnBackPress(hudSlotId);
}

void SettingsPageSelect::OnButtonClick(PushButton& button, u32 hudSlotId) {
    const u32 selectedPage = button.buttonId;
    if(selectedPage == remapButtonId) {
        this->nextPageId = static_cast<PageId>(ButtonRemapPage::id);
        this->EndStateAnimated(0, button.GetAnimationFrameSize());
        return;
    }
    if(selectedPage == regionButtonId) {
        RegionPage::Open(*this, button);
        return;
    }

    SettingsPanel* settingsPanel = ExpSection::GetSection()->GetPulPage<SettingsPanel>();
    if(settingsPanel != nullptr) {
        settingsPanel->sheetIdx = selectedPage;

        this->nextPageId = static_cast<PageId>(SettingsPanel::id);
        this->EndStateAnimated(0, button.GetAnimationFrameSize());
    }
}

void SettingsPageSelect::OnButtonSelect(PushButton& button, u32 hudSlotId) {
    if(button.buttonId == remapButtonId) {
        wchar_t text[64];
        const wchar_t* src = ButtonRemap::IsItalian() ? L"Cambia i tasti usati in gara." : L"Change the buttons used in races.";
        u32 len = 0;
        for(; src[len] != L'\0' && len < 63; ++len) text[len] = src[len];
        text[len] = L'\0';
        Text::Info info;
        info.strings[0] = text;
        this->bottomText->SetMessage(BMG_TEXT, &info);
        return;
    }
    if(button.buttonId == regionButtonId) {
        this->bottomText->SetMessage(BMG_REGION_EXPLANATION);
        return;
    }
    this->bottomText->SetMessage(Settings::Params::uiPages[button.buttonId].titleBmg);
}

bool IsVoteTimeUp() {
    const Pages::SELECTStageMgr* stageMgr = SectionMgr::sInstance->curSection->Get<Pages::SELECTStageMgr>(); //only in the vote's sections
    return stageMgr != nullptr && stageMgr->countdown.countdown <= 0.0f;
}

void SettingsPageSelect::BeforeControlUpdate() {
    if(IsVoteTimeUp()) this->OnBackPress(0);
}

}
}
