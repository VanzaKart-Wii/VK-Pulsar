#include <Settings/UI/RegionPage.hpp>
#include <Settings/UI/SettingsPageSelect.hpp>
#include <Settings/DisplayRegion.hpp>
#include <Settings/Settings.hpp>
#include <MarioKartWii/3D/GlobeMgr.hpp>
#include <MarioKartWii/UI/Layout/ControlLoader.hpp>
#include <MarioKartWii/UI/Page/Menu/Menu.hpp>
#include <core/nw4r/lyt/TextBox.hpp>
#include <core/nw4r/ut/Font.hpp>

/*
Region page, ported from rr-pulsar (Retro Rewind, https://github.com/Retro-Rewind-Team/rr-pulsar, commit 0e615e0
"Add selectable region support" by ZPL and patchzyy). As there, the page lives alone in the WFC section, the one
that loads the globe: the settings' Region button switches to it and leaving it goes back to the section it came
from, with the settings page on top again.

Vanza Kart has no layouts of its own for it, so the rows are the pack's settings buttons (SettingsPageSelect, the
left column's variants), the arrows the friend list's of the globe scene and the name the globe's NameWindow, as in
rr-pulsar. Once loaded the rows are centered above the Mii, smaller and wider (their panes stretched), with the
arrows at their sides. A name wider than its row is written narrower (measured with the font's character widths);
the longest names also have shorter versions in Common.bmg.
*/

namespace Pulsar {
namespace UI {
size_assert(GlobeMgr, 0x40);
size_assert(EarthModel, 0x110);
size_assert(GlobeMii, 0x1a8);
static bool regionScene = false;
static RegionPage* activePage = nullptr;
static bool returnToSettings = false;
static SectionId returnSection = SECTION_SINGLE_P_FROM_MENU;

static const char* rowVariants[RegionPage::rowCount] ={ "Page0", "Page3", "Page6", "Page9", "Page12" };
static const float rowTopY = 150.0f;
static const float rowSpacing = 44.0f;
static const float rowScale = 0.875f; //of the variants' 0.8: 0.7, so that 5 rows fit above the Mii
static const float rowWidening = 1.3f; //SettingsButton's panes are 500 wide
static const float arrowY = rowTopY - 2.0f * rowSpacing;
static const float arrowX = 270.0f;
static const float rowTextMargin = 0.92f; //of the text pane's width
static const float minFontHeight = 0.8f; //a long name gets narrower, and only this much shorter

//SettingsButton.brlyt: the panes as wide as the button, and the ones at its edges
static const char* widePanes[] ={ "touch", "color_base", "shadow", "fuchi_black", "fuchi_pattern", "text", "text_light_01",
    "color_down" };
static const char* edgePanes[] ={ "shadow_top_l", "shadow_top_r", "shadow_bottom_l", "shadow_bottom_r", "hi_light_left",
    "hi_light_right" };
static const char* textPanes[] ={ "text", "text_light_01" };

//The control's four transforms, the third being the animation's delta, which stays (see ExtendedTeamSelect::PlaceEntries)
static void MoveControl(UIControl& control, float x, float y) {
    for(int i = 0; i < 4; ++i) {
        if(i == 2) continue;
        control.positionAndscale[i].position.x = x;
        control.positionAndscale[i].position.y = y;
    }
}

static void ScaleControl(UIControl& control, float factor) {
    for(int i = 0; i < 4; ++i) {
        if(i == 2) continue;
        control.positionAndscale[i].scale.x *= factor;
        control.positionAndscale[i].scale.z *= factor; //Vec2 is x, z
    }
}

static void WidenRow(LayoutUIControl& row) {
    for(u32 i = 0; i < sizeof(widePanes) / sizeof(widePanes[0]); ++i) {
        nw4r::lyt::Pane* pane = row.layout.GetPaneByName(widePanes[i]);
        if(pane != nullptr) pane->size.x *= rowWidening;
    }
    for(u32 i = 0; i < sizeof(edgePanes) / sizeof(edgePanes[0]); ++i) {
        nw4r::lyt::Pane* pane = row.layout.GetPaneByName(edgePanes[i]);
        if(pane != nullptr) pane->trans.x *= rowWidening;
    }
}

//The layout's font size, made narrower for a name wider than the row: its width at that size is the font's character
//widths scaled by fontSize / font width (as nw4r's TextWriter does) plus the spacing between the characters
static void FitRowText(LayoutUIControl& row, float baseSizeX, float baseSizeY) {
    for(u32 i = 0; i < sizeof(textPanes) / sizeof(textPanes[0]); ++i) {
        nw4r::lyt::TextBox* text = static_cast<nw4r::lyt::TextBox*>(row.layout.GetPaneByName(textPanes[i]));
        if(text == nullptr) continue;
        float factor = 1.0f;
        const nw4r::ut::Font* font = text->font;
        if(font != nullptr && font->GetWidth() > 0 && text->stringBuf != nullptr && text->stringLength > 0) {
            float charWidths = 0.0f;
            for(u32 c = 0; c < text->stringLength; ++c) charWidths += font->GetCharWidth(text->stringBuf[c]);
            const float width = charWidths * baseSizeX / font->GetWidth() + text->charSpace * (text->stringLength - 1);
            const float room = text->size.x * rowTextMargin;
            if(width > room) factor = room / width;
        }
        text->fontSizeX = baseSizeX * factor;
        text->fontSizeY = baseSizeY * (factor < minFontHeight ? minFontHeight : factor);
    }
}

bool RegionPage::IsOpen() {
    const SectionMgr* manager = SectionMgr::sInstance;
    return regionScene && manager != nullptr && manager->curSection != nullptr && manager->curSection->sectionId == SECTION_P1_WIFI;
}

void RegionPage::Open(Pages::Menu& source, PushButton& button) {
    returnSection = SectionMgr::sInstance->curSection->sectionId;
    regionScene = true;
    source.ChangeSectionById(SECTION_P1_WIFI, button);
}

void RegionPage::Leave() {
    leaving = true;
    regionScene = false;
    returnToSettings = true;
    this->ChangeSectionBySceneChange(returnSection, 0, 0.0f);
}

bool RegionPage::CreatePages(ExpSection& section) {
    if(!regionScene || section.sectionId != SECTION_P1_WIFI) return false;
    ExpSection::CreateAndInitPage(section, id);
    return true;
}

bool RegionPage::AddInitialLayers(Section& section, SectionId sectionId) {
    if(!IsOpen()) return false;
    ExpSection::AddPageLayer(static_cast<ExpSection&>(section), id);
    return true;
}

void RegionPage::ReopenSettings(Section& section, SectionId sectionId) {
    if(!returnToSettings || sectionId != returnSection) return;
    returnToSettings = false;
    ExpSection& expSection = static_cast<ExpSection&>(section);
    if(expSection.GetPulPage<SettingsPageSelect>() == nullptr) return;
    section.RemoveTopLayerPage();
    ExpSection::AddPageLayer(expSection, SettingsPageSelect::id);
}

RegionPage::RegionPage() : fontSizeX(0.0f), fontSizeY(0.0f), firstRow(0), frames(0), previewCountry(0), previewSubregion(0), subregionPage(false),
    miiDisplayed(false), ready(false), leaving(false) {
    onPrevious.subject = this;
    onPrevious.ptmf = &RegionPage::OnPrevious;
    onNext.subject = this;
    onNext.ptmf = &RegionPage::OnNext;
    onClick.subject = this;
    onClick.ptmf = &RegionPage::OnClick;
    onSelect.subject = this;
    onSelect.ptmf = &RegionPage::OnSelect;
    onDeselect.subject = this;
    onDeselect.ptmf = &RegionPage::OnDeselect;
    onBack.subject = this;
    onBack.ptmf = &RegionPage::OnBack;
    manager.Init(1, false);
    manager.SetDistanceFunc(1);
    this->SetManipulatorManager(manager);
    manager.SetGlobalHandler(BACK_PRESS, onBack, false, false);
}

void RegionPage::OnInit() {
    this->InitControlGroup(rowCount + 4);

    this->AddControl(0, titleText, 0);
    titleText.Load(false);
    titleText.SetMessage(BMG_REGION_BUTTON);

    for(u32 i = 0; i < rowCount; ++i) {
        PushButton& button = buttons[i];
        this->AddControl(i + 1, button, 0);
        button.Load(buttonFolder, "SettingsPageSelect", rowVariants[i], 1, 0, false);
        MoveControl(button, 0.0f, rowTopY - rowSpacing * i);
        ScaleControl(button, rowScale);
        WidenRow(button);
        if(i == 0) {
            const nw4r::lyt::TextBox* text = static_cast<nw4r::lyt::TextBox*>(button.layout.GetPaneByName("text"));
            fontSizeX = text != nullptr ? text->fontSizeX : 0.0f;
            fontSizeY = text != nullptr ? text->fontSizeY : 0.0f;
        }
        button.buttonId = i;
        button.SetOnClickHandler(onClick, 0);
        button.SetOnSelectHandler(onSelect);
        button.SetOnDeselectHandler(onDeselect);
    }

    this->AddControl(rowCount + 1, backButton, 0);
    backButton.Load(buttonFolder, "Back", "ButtonBack", 1, 0, false);
    backButton.buttonId = rowCount;
    backButton.SetOnClickHandler(onClick, 0);

    this->AddControl(rowCount + 2, arrows, 0);
    arrows.SetLeftArrowHandler(onPrevious);
    arrows.SetRightArrowHandler(onNext);
    arrows.Load(buttonFolder, "FriendListArrowRight", "ButtonArrowRight", "FriendListArrowLeft", "ButtonArrowLeft", 1, false, false);
    MoveControl(arrows.leftArrow, -arrowX, arrowY);
    MoveControl(arrows.rightArrow, arrowX, arrowY);

    this->AddControl(rowCount + 3, miiName, 0);
    ControlLoader loader(&miiName);
    loader.Load("globe", "NameWindow", "Name", nullptr);
    miiName.ResetTextBoxMessage("user_id");
    miiName.ResetTextBoxMessage("user_id_shadow");
    miiName.SetPaneVisibility("flag_null", false);
    miiName.isHidden = true;
}

void RegionPage::OnActivate() {
    activePage = this;
    leaving = false;
    ready = false;
    miiDisplayed = false;
    miiName.isHidden = true;
    frames = 0;
    subregionPage = false;
    previewCountry = Region::GetSelectedCountry();
    previewSubregion = Region::GetSelectedSubregion();
    const u32 index = Region::GetListIndex(previewCountry);
    firstRow = index / rowCount * rowCount;
    this->RefreshRows();
    buttons[index - firstRow].SelectInitial(0);
}

void RegionPage::OnDeactivate() {
    if(activePage == this) activePage = nullptr;
    ready = false;
    miiDisplayed = false;
}

u32 RegionPage::GetChoiceCount() const {
    if(!subregionPage) return Region::GetCountryChoiceCount();
    const u32 count = Region::GetSubregionCount(previewCountry);
    return count == 0 ? 0 : count + 1;
}

void RegionPage::RefreshRows() {
    const u32 count = this->GetChoiceCount();
    for(u32 row = 0; row < rowCount; ++row) {
        PushButton& button = buttons[row];
        const u32 index = firstRow + row;
        const bool hidden = index >= count;
        button.isHidden = hidden;
        button.manipulator.inaccessible = hidden;
        if(hidden) continue;

        if(!subregionPage) {
            const u8 country = Region::GetCountryAt(index);
            if(country == 0) button.SetMessage(BMG_REGION_USE_WII_LOCATION);
            else button.SetMessage(Region::GetCountry(country)->nameBmg);
        }
        else if(index == 0) button.SetMessage(BMG_REGION_DEFAULT_LOCATION);
        else button.SetMessage(Region::GetSubregionAt(previewCountry, index - 1)->nameBmg);
        if(fontSizeX > 0.0f) FitRowText(button, fontSizeX, fontSizeY);
    }

    const bool paging = count > rowCount;
    arrows.isHidden = !paging;
    arrows.leftArrow.isHidden = !paging;
    arrows.rightArrow.isHidden = !paging;
    arrows.leftArrow.manipulator.inaccessible = !paging;
    arrows.rightArrow.manipulator.inaccessible = !paging;
}

void RegionPage::Preview() {
    if(!ready || GlobeMgr::sInstance == nullptr) return;
    GlobeMgr* globe = GlobeMgr::sInstance;
    miiName.isHidden = true;
    globe->earthmodel->isMiiShown = false;
    globe->ResetGlobeMii();
    SectionMgr* sectionMgr = SectionMgr::sInstance;
    if(sectionMgr != nullptr && sectionMgr->sectionParams != nullptr && sectionMgr->sectionParams->localPlayerMiis.miiCount != 0) {
        Mii* mii = sectionMgr->sectionParams->localPlayerMiis.GetMii(0);
        if(mii != nullptr) globe->SetMii(*mii);
    }
    u16 longitude, latitude;
    Region::GetPreview(previewCountry, previewSubregion, longitude, latitude);
    globe->SetPosition(1, static_cast<s16>(latitude) * (360.0f / 65536.0f), static_cast<s16>(longitude) * (360.0f / 65536.0f));
    miiDisplayed = false;
    this->UpdateMiiNameAndFlag();
}

void RegionPage::UpdateMiiNameAndFlag() {
    SectionMgr* sectionMgr = SectionMgr::sInstance;
    if(sectionMgr != nullptr && sectionMgr->sectionParams != nullptr && sectionMgr->sectionParams->localPlayerMiis.miiCount != 0) {
        Mii* mii = sectionMgr->sectionParams->localPlayerMiis.GetMii(0);
        if(mii != nullptr) {
            Text::Info info;
            info.miis[0] = mii;
            miiName.SetTextBoxMessage("mii_name", BMG_MII_NAME, &info);
            miiName.SetTextBoxMessage("shadow", BMG_MII_NAME, &info);
        }
    }

    const u8 country = previewCountry == 0 ? Region::GetWiiCountry() : previewCountry;
    char flagPane[4];
    snprintf(flagPane, sizeof(flagPane), "%03u", country);
    const bool hasFlag = miiName.PicturePaneExists(flagPane);
    if(hasFlag) {
        miiName.SetPicturePane("flag", flagPane);
        miiName.SetPicturePane("flag_shadow", flagPane);
    }
    miiName.SetPaneVisibility("flag_null", hasFlag);

    const Region::Country* entry = Region::GetCountry(country);
    if(entry != nullptr) {
        miiName.SetTextBoxMessage("user_id", entry->nameBmg);
        miiName.SetTextBoxMessage("user_id_shadow", entry->nameBmg);
    }
    else {
        miiName.ResetTextBoxMessage("user_id");
        miiName.ResetTextBoxMessage("user_id_shadow");
    }
}

void RegionPage::OpenSubregions(u8 country) {
    for(u32 i = 0; i < rowCount; ++i) {
        if(buttons[i].IsSelected()) buttons[i].HandleDeselect(0, -1);
    }
    previewCountry = country;
    previewSubregion = 0;
    subregionPage = true;
    firstRow = 0;
    this->RefreshRows();
    buttons[0].Select(0);
    this->Preview();
}

void RegionPage::SaveAndExit(u8 country, u8 subregion) {
    if(leaving) return;
    Settings::Mgr::SetDisplayLocation(country, subregion);
    previewCountry = country;
    previewSubregion = subregion;
    this->Leave();
}

void RegionPage::OnClick(PushButton& button, u32) {
    if(leaving) return;
    const u32 selected = button.buttonId;
    if(selected == rowCount) {
        this->OnBack(0);
        return;
    }
    if(selected >= rowCount) return;

    const u32 index = firstRow + selected;
    if(index >= this->GetChoiceCount()) return;

    if(!subregionPage) {
        const u8 country = Region::GetCountryAt(index);
        if(country == 0 || Region::GetSubregionCount(country) == 0) this->SaveAndExit(country, 0);
        else this->OpenSubregions(country);
        return;
    }

    if(index == 0) {
        this->SaveAndExit(previewCountry, 0);
        return;
    }
    const Region::Subregion* subregion = Region::GetSubregionAt(previewCountry, index - 1);
    if(subregion != nullptr) this->SaveAndExit(previewCountry, subregion->state);
}

void RegionPage::OnSelect(PushButton& button, u32) {
    if(leaving || button.buttonId >= rowCount) return;
    const u32 index = firstRow + button.buttonId;
    if(index >= this->GetChoiceCount()) return;

    if(!subregionPage) {
        previewCountry = Region::GetCountryAt(index);
        previewSubregion = 0;
    }
    else if(index == 0) previewSubregion = 0;
    else {
        const Region::Subregion* subregion = Region::GetSubregionAt(previewCountry, index - 1);
        if(subregion == nullptr) return;
        previewSubregion = subregion->state;
    }
    this->Preview();
}

void RegionPage::OnPrevious(SheetSelectControl&, u32) {
    this->ChangeListPage(false);
}

void RegionPage::OnNext(SheetSelectControl&, u32) {
    this->ChangeListPage(true);
}

void RegionPage::ChangeListPage(bool next) {
    if(leaving) return;
    const u32 pageCount = (this->GetChoiceCount() + rowCount - 1) / rowCount;
    if(pageCount < 2) return;
    firstRow = ((firstRow / rowCount + (next ? 1 : pageCount - 1)) % pageCount) * rowCount;
    this->RefreshRows();
    buttons[0].Select(0);
}

void RegionPage::OnBack(u32) {
    if(leaving) return;
    if(subregionPage) {
        for(u32 i = 0; i < rowCount; ++i) {
            if(buttons[i].IsSelected()) buttons[i].HandleDeselect(0, -1);
        }
        subregionPage = false;
        previewSubregion = 0;
        const u32 index = Region::GetListIndex(previewCountry);
        firstRow = index / rowCount * rowCount;
        this->RefreshRows();
        buttons[index - firstRow].Select(0);
        this->Preview();
        return;
    }

    this->Leave();
}

void RegionPage::BeforeControlUpdate() {
    ++frames;
}

void RegionPage::ComposeGlobe() {
    GlobeMgr* globe = GlobeMgr::sInstance;
    if(leaving || globe == nullptr || globe->earthmodel == nullptr) return;

    if(!ready && frames > 2) {
        ready = true;
        this->Preview();
    }

    //SetPosition temporarily hides the Mii while the globe rotates. The stock globe page waits for this flag before
    //displaying it at the new location.
    if(ready && !miiDisplayed && globe->IsMiiShown()) {
        globe->DisplayMii();
        miiName.isHidden = false;
        miiDisplayed = true;
    }
}

bool RegionPageAddInitialLayers(Section& section, SectionId id) { return RegionPage::AddInitialLayers(section, id); }
void RegionPageReopenSettings(Section& section, SectionId id) { RegionPage::ReopenSettings(section, id); }

static void UpdateGlobe(GlobeMgr& globe) {
    globe.Update();
    if(activePage != nullptr) activePage->ComposeGlobe();
}
kmCall(0x80553b3c, UpdateGlobe);

}//namespace UI
}//namespace Pulsar
