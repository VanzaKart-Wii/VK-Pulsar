#include <core/nw4r/ut/Misc.hpp>
#include <MarioKartWii/UI/Page/Menu/CourseSelect.hpp>
#include <SlotExpansion/CupsConfig.hpp>
#include <SlotExpansion/UI/ExpCupSelect.hpp>
#include <SlotExpansion/UI/ExpansionUIMisc.hpp>
#include <UI/UI.hpp>
#include <Settings/Settings.hpp>
#include <MarioKartWii/GlobalFunctions.hpp>
#include <MarioKartWii/UI/Page/Other/VR.hpp>
#include <MarioKartWii/UI/Page/Menu/CharacterSelect.hpp>




//Create
namespace Pulsar {
namespace UI {

ExpCupSelect::ExpCupSelect() {
    internControlCount += 2;
    onRightArrowSelectHandler.subject = this;
    onRightArrowSelectHandler.ptmf = &ExpCupSelect::OnRightArrowSelect;
    onLeftArrowSelectHandler.subject = this;
    onLeftArrowSelectHandler.ptmf = &ExpCupSelect::OnLeftArrowSelect;
    onStartPressHandler.subject = this;
    onStartPressHandler.subject = this;
    onStartPressHandler.ptmf = &ExpCupSelect::OnStartPress;
    onBackPressHandler.subject = this;
    onBackPressHandler.ptmf = &ExpCupSelect::OnBackPress;
    randomizedId = PULSARID_NONE;
    this->controlsManipulatorManager.SetGlobalHandler(START_PRESS, onStartPressHandler, false, false);

    CupsConfig* cupsConfig = CupsConfig::sInstance;
    cupsConfig->ToggleCTs(System::sInstance->IsContext(PULSAR_CT));
    if (cupsConfig->GetTotalCupCount() <= 8) {
        this->arrows.leftArrow.manipulator.inaccessible = true;
        this->arrows.leftArrow.isHidden = true;
        this->arrows.rightArrow.manipulator.inaccessible = true;
        this->arrows.rightArrow.isHidden = true;
    }
}

void ExpCupSelect::OnActivate() {
    this->randomizedId = PULSARID_NONE;
    CupsConfig* cupsConfig = CupsConfig::sInstance;
    const bool wasCustom = cupsConfig->IsCustomLayout();
    const PulsarCupId prevCup = cupsConfig->lastSelectedCup;
    cupsConfig->UpdateCustomLayout();
    if (wasCustom != cupsConfig->IsCustomLayout() || prevCup != cupsConfig->lastSelectedCup) {
        ExtCupSelectCupInitSelf(&this->ctrlMenuCupSelectCup);
    }
    PushButton** buttons = reinterpret_cast<PushButton**>(this->ctrlMenuCupSelectCup.childrenGroup.controlArray);
    for (int i = 0; i < 8; ++i) buttons[i]->manipulator.inaccessible = false;
    const bool hideArrows = cupsConfig->GetTotalCupCount() <= 8;
    this->arrows.leftArrow.manipulator.inaccessible = hideArrows;
    this->arrows.leftArrow.isHidden = hideArrows;
    this->arrows.rightArrow.manipulator.inaccessible = hideArrows;
    this->arrows.rightArrow.isHidden = hideArrows;
    Pages::CupSelect::OnActivate();
}


//Patch distance func to remove horizontal wrapping
static void CupSelectDistanceFunc(ControlsManipulatorManager* manipulator, u32 type) {
    if (CupsConfig::sInstance->GetCtsTrackCount() != 0) type = 1;
    manipulator->SetDistanceFunc(type);
}
kmCall(0x80841248, CupSelectDistanceFunc);
//SheetSelect
UIControl* ExpCupSelect::CreateControl(u32 controlId) {
    if (controlId == 2) {
        this->AddControl(2, this->arrows, 0);
        arrows.SetRightArrowHandler(this->onRightArrowSelectHandler);
        arrows.SetLeftArrowHandler(this->onLeftArrowSelectHandler);
        const char* rightArrow = "CupsArrowR";
        const char* leftArrow = "CupsArrowL";
        arrows.Load(UI::buttonFolder, rightArrow, rightArrow, leftArrow, leftArrow, 1, 0, false);
        ++this->controlCount;
        return &this->arrows;
    }
    else if (controlId == 3) {
        this->AddControl(3, this->randomControl, 0);
        ControlLoader loader(&this->randomControl);
        loader.Load(UI::controlFolder, "PULInstruction", "RandomCup", nullptr);
        this->randomControl.SetMessage(BMG_RANDOM_CUP);
        return &this->randomControl;
    }
    else return CupSelect::CreateControl(controlId);
}

void ExpCupSelect::OnRightArrowSelect(SheetSelectControl& control, u32 hudSlotId) {
    this->OnArrowSelect(2);
}

void ExpCupSelect::OnLeftArrowSelect(SheetSelectControl& control, u32 hudSlotId) {
    this->OnArrowSelect(-2);
}

void ExpCupSelect::OnArrowSelect(s32 direction) {
    const CupsConfig* cupsConfig = CupsConfig::sInstance;
    CtrlMenuCupSelectCup& cups = this->ctrlMenuCupSelectCup;
    cups.curCupID = cupsConfig->GetNextCupId(static_cast<PulsarCupId>(cups.curCupID), direction);
    this->ctrlMenuCupSelectCourse.UpdateTrackList(cups.curCupID);
    PushButton** buttons = reinterpret_cast<PushButton**>(cups.childrenGroup.controlArray);
    for (int i = 0; i < 8; ++i) {
        const PulsarCupId nextId = cupsConfig->GetNextCupId(static_cast<PulsarCupId>(buttons[i]->buttonId), direction);
        buttons[i]->buttonId = nextId;
        this->UpdateCupData(nextId, *buttons[i]);
    }

}

void ExpCupSelect::OnStartPress(u32 hudSlotId) {
    const GameMode gamemode = Racedata::sInstance->menusScenario.settings.gamemode;
    const bool isValid = gamemode == MODE_TIME_TRIAL || gamemode == MODE_VS_RACE;
    if (isValid && this->randomizedId == -1) {
        this->randomizedId = CupsConfig::sInstance->RandomizeDisplayTrack();
        for (int i = 0; i < 8; ++i) reinterpret_cast<PushButton**>(this->ctrlMenuCupSelectCup.childrenGroup.controlArray)[i]->manipulator.inaccessible = true;
        this->arrows.leftArrow.manipulator.inaccessible = true;
        this->arrows.rightArrow.manipulator.inaccessible = true;
        this->backButton.Select(0);
    }
}

void ExpCupSelect::AfterControlUpdate() {
    CupSelect::AfterControlUpdate();
    CupsConfig* cupsConfig = CupsConfig::sInstance;
    const GameMode gamemode = Racedata::sInstance->menusScenario.settings.gamemode;
    const bool isValid = gamemode == MODE_TIME_TRIAL || gamemode == MODE_VS_RACE;
    if (!isValid) {
        this->randomControl.isHidden = true;
    }
    else {
        this->randomControl.isHidden = false;
        PushButton** buttons = reinterpret_cast<PushButton**>(this->ctrlMenuCupSelectCup.childrenGroup.controlArray);
        if (this->randomizedId != PULSARID_NONE) {
            SheetSelectControl::SheetSelectButton* arrow;
            const u32 subtraHend = !cupsConfig->ShowsRegCups() * 8;
            const u32 randomizedCupButtonIdx = CupsConfig::ConvertCup_PulsarIdToIdx(CupsConfig::ConvertCup_PulsarTrackToCup(this->randomizedId)) - subtraHend;
            const u32 button0Idx = CupsConfig::ConvertCup_PulsarIdToIdx(static_cast<PulsarCupId>(buttons[0]->buttonId)) - subtraHend;
            const u32 button7Idx = CupsConfig::ConvertCup_PulsarIdToIdx(static_cast<PulsarCupId>(buttons[7]->buttonId)) - subtraHend;
            const u32 cupCount = cupsConfig->GetTotalCupCount();

            bool isCurOnScreen = false;
            for (int i = 0; i < 8; ++i) {
                u32 cupIdx = (button0Idx + i) % cupCount;
                if (cupIdx == randomizedCupButtonIdx) isCurOnScreen = true;
            }
            u32 low = nw4r::ut::Abs<s32>(randomizedCupButtonIdx - button0Idx);
            low = nw4r::ut::Min(low, cupCount - low);
            u32 high = nw4r::ut::Abs<s32>(randomizedCupButtonIdx - button7Idx);
            high = nw4r::ut::Min(high, cupCount - high);
            if (!isCurOnScreen) {
                if (high <= low) arrow = &this->arrows.rightArrow;
                else arrow = &this->arrows.leftArrow;
                arrow->HandleScroll(0, -1);
            }
            else {

                u32 finalButtonIdx = nw4r::ut::Abs<s32>(randomizedCupButtonIdx - button7Idx);
                finalButtonIdx = 7 - nw4r::ut::Min(finalButtonIdx, cupCount - finalButtonIdx);
                buttons[finalButtonIdx]->Select(0);
                buttons[finalButtonIdx]->HandleClick(0, 0);
                Pages::CourseSelect* coursePage = SectionMgr::sInstance->curSection->Get<Pages::CourseSelect>();
                CourseButton& courseButton = coursePage->CtrlMenuCourseSelectCourse.courseButtons[this->randomizedId % 4];
                cupsConfig->SaveSelectedCourse(courseButton);
                courseButton.Select(0);
                //coursePage->CtrlMenuCourseSelectCourse.courseButtons[this->randomizedId % 4].HandleClick(0, -1);
                this->randomizedId = PULSARID_NONE;
                for (int i = 0; i < 8; ++i) buttons[i]->manipulator.inaccessible = false;
                this->arrows.leftArrow.manipulator.inaccessible = cupsConfig->GetCtsTrackCount() == 0; //keep the arrows inaccessible if there are no cts
                this->arrows.rightArrow.manipulator.inaccessible = cupsConfig->GetCtsTrackCount() == 0; //keep the arrows inaccessible if there are no cts

            }

        }
    }
}

/*
Online the vanilla back press has nowhere to go: it opens the "Vote for a course? Vote / Random"
box, so once the combo is picked the only way to change it is to wait for the next race. In a room
that goes through the members page (the section has a Pages::VR), B goes back to the character
select instead, which is the same page the Change button opens; from there kart and drift lead
back here as usual. Nothing has been voted yet on this page, so there is nothing to take back.

OTT keeps the vanilla box: its combo change is gated by the host setting and tracked in ottMgr.
*/
static bool CanGoBackToCharacterSelect() {
    const SectionMgr* sectionMgr = SectionMgr::sInstance;
    if(sectionMgr == nullptr || sectionMgr->curSection == nullptr) return false;
    const Section* section = sectionMgr->curSection;
    if(!IsOnlineSection(section->sectionId)) return false;
    if(System::sInstance->IsContext(PULSAR_MODE_OTT)) return false;
    return section->Get<Pages::VR>() != nullptr && section->Get<Pages::CharacterSelect>() != nullptr;
}

void ExpCupSelect::OnBackPress(u32 hudSlotId) {
    this->randomizedId = PULSARID_NONE;
    if(CanGoBackToCharacterSelect()) {
        this->PlaySound(SOUND_ID_BACK_PRESS, hudSlotId);
        this->LoadPrevPageWithDelayById(PAGE_CHARACTER_SELECT, 0.0f);
        return;
    }
    CupSelect::OnBackPress(hudSlotId);
}

//Disable movies
void ExpCupSelect::OnMoviesActivate(u32 r4) {}

kmWrite32(0x808404f8, 0x60000000);

//brlyt TPL stuff
const char* regCupNames[8] ={ "kinoko", "koura", "flower", "banana", "star", "konoha", "oukan", "thunder" };



void ExpCupSelect::UpdateCupData(PulsarCupId pulsarCupId, LayoutUIControl& control) {
    u32 bmgId;
    char tplName[0x20];
    Text::Info info;
    u32 realCupId = CupsConfig::ConvertCup_PulsarIdToRealId(pulsarCupId);
    if (CupsConfig::IsRegCup(pulsarCupId)) {
        snprintf(tplName, 0x20, "tt_cup_icon_%s_00.tpl", &cupTPLs[realCupId][8]);
        bmgId = BMG_REGCUPS;
    }
    else if (CupsConfig::sInstance->IsCustomLayout()) {
        const PulsarId firstTrack = CupsConfig::sInstance->ConvertTrack_PulsarCupToTrack(pulsarCupId, 0);
        const u32 trackCup = CupsConfig::ConvertCup_PulsarIdToRealId(CupsConfig::ConvertCup_PulsarTrackToCup(firstTrack));
        wchar_t cupName[0x20];
        swprintf(cupName, 0x20, L"%d", realCupId + 1); //just the number, as the pack names its cups
        info.strings[0] = cupName;
        if (CupsConfig::IsReg(firstTrack)) snprintf(tplName, 0x20, "tt_cup_icon_%s_00.tpl", &cupTPLs[trackCup][8]);
        else snprintf(tplName, 0x20, "icon_%03d.tpl", trackCup % System::sInstance->GetInfo().GetCupIconCount());
        realCupId = 0;
        bmgId = BMG_TEXT;
    }
    else {
        u32 tplId = realCupId;
        u16 iconCount = System::sInstance->GetInfo().GetCupIconCount();
        if (realCupId > iconCount - 1) {
            wchar_t cupName[0x20];
            swprintf(cupName, 0x20, L"Cup %d", realCupId);
            info.strings[0] = cupName;
            tplId = tplId % iconCount;
            realCupId = 0;
            bmgId = BMG_TEXT;
        }
        else bmgId = BMG_CUPS;
        snprintf(tplName, 0x20, "icon_%03d.tpl", tplId);
    }
    control.SetMessage(bmgId + realCupId, &info);
    ChangeImage(control, "icon", tplName);
    ChangeImage(control, "icon_light_01", tplName);
    ChangeImage(control, "icon_light_02", tplName);
}



}//namespace UI
}//namespace Pulsar