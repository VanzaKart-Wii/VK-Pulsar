#ifndef _PUL_SETTINGSPAGESELECT_
#define _PUL_SETTINGSPAGESELECT_
#include <kamek.hpp>
#include <MarioKartWii/UI/Page/Menu/Menu.hpp>
#include <MarioKartWii/UI/Ctrl/PushButton.hpp>
#include <Settings/SettingsParam.hpp>
#include <UI/UI.hpp>

namespace Pulsar {
namespace UI {

//The settings can be opened from "Check Members", where the vote's clock keeps running: every page of theirs has to close once it
//is up, else the race starts without the player and the console is left out of the room
bool IsVoteTimeUp();

class SettingsPageSelect : public Pages::MenuInteractable {
public:
    static const PulPageId id = PULPAGE_SETTINGSPAGESELECT;
    static const u32 remapButtonId = Settings::Params::uiPageCount; //opens ButtonRemapPage, uses the brctr's "Page9" variant (it has Page0 to Page14)
    static const u32 regionButtonId = remapButtonId + 1; //opens RegionPage (from rr-pulsar), "Page10"

    SettingsPageSelect();
    ~SettingsPageSelect() override {}

    void OnInit() override;
    void OnActivate() override;
    const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const override;
    int GetActivePlayerBitfield() const override;
    int GetPlayerBitfield() const override;
    ManipulatorManager& GetManipulatorManager() override;
    UIControl* CreateExternalControl(u32 id) override { return nullptr; }
    UIControl* CreateControl(u32 id) override;
    void SetButtonHandlers(PushButton& button) override;
    void BeforeControlUpdate() override;

    void OnBackPress(u32 hudSlotId);
    void OnBackButtonClick(PushButton& button, u32 hudSlotId);

private:
    void OnButtonClick(PushButton& button, u32 hudSlotId);
    void OnButtonSelect(PushButton& button, u32 hudSlotId);
    void OnButtonDeselect(PushButton& button, u32 hudSlotId) {}

    PtmfHolder_2A<SettingsPageSelect, void, PushButton&, u32> onBackButtonClickHandler;

    PushButton pageButtons[Settings::Params::uiPageCount + 2];
};

}
}
#endif
