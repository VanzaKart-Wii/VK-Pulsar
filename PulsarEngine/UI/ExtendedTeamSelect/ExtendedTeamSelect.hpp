#ifndef _EXT_TEAMSELECT_HPP_
#define _EXT_TEAMSELECT_HPP_

#include <MarioKartWii/UI/Page/Menu/Menu.hpp>
#include <MarioKartWii/UI/Ctrl/CtrlRace/CtrlRaceResult.hpp>
#include <UI/UI.hpp>
#include <UI/ToggleControls.hpp>
#include <UI/ExtendedTeamSelect/ExtendedTeamManager.hpp>

namespace Pulsar {
namespace UI {

class ExtendedTeamSelect : public Pages::MenuInteractable {
   public:
    static const PulPageId id = PULPAGE_EXTENDEDTEAMSELECT;

    ExtendedTeamSelect();

    void OnInit() override;
    void BeforeEntranceAnimations() override;
    void BeforeExitAnimations() override;
    void BeforeControlUpdate() override;
    void AfterControlUpdate() override;
    void OnResume() override;

    int GetActivePlayerBitfield() const override;
    int GetPlayerBitfield() const override;
    ManipulatorManager& GetManipulatorManager() override;
    UIControl* CreateExternalControl(u32 id) override;
    UIControl* CreateControl(u32 id) override;

    void OnBackPress(u32 hudSlotId);
    void OnFrontPress(u32 hudSlotId) {}
    void OnDisconnectClick(u32 hudSlotId) {}

    void OnBackButtonClick(PushButton& button, u32 hudSlotId) {
        OnBackPress(hudSlotId);
    }

    void OnStartRaceClick(PushButton& button, u32 hudSlotId);
    void OnStartRaceSelect(PushButton& button, u32 hudSlotId) {}

    void OnArrowClick(PushButton& button, u32 hudSlotId);
    void OnArrowSelect(PushButton& button, u32 hudSlotId) {}

    void UpdatePlayerTeam(u32 idx, ExtendedTeamID team);
    void UpdatePlayerTeamByAID(u8 aid, u8 playerIdOnConsole, ExtendedTeamID team);

    static void GetTeamColor(ExtendedTeamID team, u8& r, u8& g, u8& b);
    static void RandomizeTeamColors();
    static void ResetTeamColors();
    static u32 GetTeamNameBmg(ExtendedTeamID team);

   private:
    PtmfHolder_1A<ExtendedTeamSelect, void, u32> onFrontPressHandler;
    PtmfHolder_1A<Page, void, Pages::Click&> onDisconnectClickHandler;

    PtmfHolder_2A<ExtendedTeamSelect, void, PushButton&, u32> onBackClickHandler;

    PtmfHolder_2A<ExtendedTeamSelect, void, PushButton&, u32> onStartRaceClickHandler;
    PtmfHolder_2A<ExtendedTeamSelect, void, PushButton&, u32> onStartRaceSelectHandler;

    PtmfHolder_2A<ExtendedTeamSelect, void, PushButton&, u32> onArrowClickHandler;
    PtmfHolder_2A<ExtendedTeamSelect, void, PushButton&, u32> onArrowSelectHandler;

    //A row per player of the room: 12, or 24 in the 24 players rooms (Race/Players24/Online24.hpp), one per console
    static const u32 MAX_ENTRIES = 24;

    //The rows' controls follow the first three, entryCount of them and then their arrows
    enum InternalControls {
        INSTRUCTION_TEXT,
        BUSY_SYMBOL,
        START_RACE_BUTTON,
        TEAM_ENTRY_0
    };

    //The players shown, in the order of the rows, the same on every console (the packets' teams follow it)
    u32 GetEntries(u8* aids, u8* slots, u8* miiIdxs, u32 maxCount) const;
    //The pack's 12 rows (two columns of 6), or 24 in the same two columns from the same variants
    void PlaceEntries(bool is24);

    CtrlMenuInstructionText instructionText;
    BusySymbol busySymbol;
    PushButton startRaceButton;
    LayoutUIControl teamPlayerControl[MAX_ENTRIES];
    PushButton teamPlayerArrows[MAX_ENTRIES];
    PositionAndScale entryTransforms[MAX_ENTRIES][4]; //as loaded, for PlaceEntries
    PositionAndScale arrowTransforms[MAX_ENTRIES][4];
    u32 entryCount;
    u8 lastEntries[MAX_ENTRIES]; //aid * 2 + slot of every row, to tell when the rows change
    u32 lastEntryCount;
    MiiGroup* miiGroup;
    ExtendedTeamManager* manager;

    bool shouldDisconnect;
    bool isHost;
    u32 playerCount;

   public:
    static const void ChangeVRButtonColors(LayoutUIControl& button, ExtendedTeamID team);
};

}  // namespace UI
}  // namespace Pulsar

#endif  // _EXT_TEAMSELECT_HPP_