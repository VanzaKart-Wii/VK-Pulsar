#include <UI/ExtendedTeamSelect/Result/ExtendedTeamResultIrregularTotal.hpp>
#include <Race/Players24/Players24.hpp>

namespace Pulsar {
namespace UI {

PageId ExtendedTeamResultIrregularTotal::GetNextPage() const {
    SectionId currentId = SectionMgr::sInstance->curSection->sectionId;
    if ((currentId != SECTION_P1_WIFI_FRIEND_VS) && (currentId != SECTION_P1_WIFI_FRIEND_BALLOON) && (currentId != SECTION_P1_WIFI_FRIEND_COIN) && (currentId != SECTION_P1_WIFI_FRIEND_TEAMVS)) {
        if (currentId != SECTION_GP) {
            return PAGE_VS_RACEENDMENU;
        }
        return PAGE_GP_ENDMENU;
    }

    return PAGE_WIFI_VS_RESULTS;
}

void ExtendedTeamResultIrregularTotal::OnInit() {
    Pages::GPVSLeaderboardTotal::OnInit();

    this->AddControl(this->GetRowCount(), this->textMessage, 0);

    ControlLoader loader(&this->textMessage);
    loader.Load("game_image", "ExpandedTeamMessage", "ExpandedTeamMessage", nullptr);

    this->textMessage.SetMessage(BMG_EXTENDEDTEAMS_IRREGULAR_WARNING, nullptr);
    this->textMessage.isHidden = false;
}

void patch_InitControlGroup(Page* _this, int count) {
    if (_this->pageId == PULPAGE_EXTENDEDTEAMS_RESULT_TOTAL_IRREGULAR) {
        return _this->InitControlGroup(count + 1);
    }

    return _this->InitControlGroup(count);
}

kmCall(0x8085ca20, patch_InitControlGroup);

struct TeamScore {
    ExtendedTeamID team;
    int score;
    bool present;

    TeamScore() : team(TEAM_COUNT), score(0), present(false) {}
    TeamScore(ExtendedTeamID team) : team(team), score(0), present(false) {}
};

int sort_by_score(const void* a, const void* b) {
    return ((TeamScore*)b)->score - ((TeamScore*)a)->score;
}

void ExtendedTeamResultIrregularTotal::FillRows() {
    RacedataScenario& menuScenario = Racedata::sInstance->menusScenario;

    int teamCount = 0;
    TeamScore scores[TEAM_COUNT];
    for (int i = 0; i < TEAM_COUNT; i++) {
        scores[i].team = (ExtendedTeamID)i;
    }

    const u32 racerCount = ExtendedTeamManager::GetRacerCount(); //the menu scenario says 12 in a 24 players room
    for (int i = 0; i < racerCount; i++) {
        ExtendedTeamID team = ExtendedTeamManager::sInstance->GetPlayerTeam(i);
        if (team >= TEAM_COUNT) continue;
        if (!scores[team].present) {
            teamCount++;
            scores[team].present = true;
        }

        scores[team].score += Players24::GetPlayer(menuScenario, i).score;
    }

    qsort(scores, TEAM_COUNT, sizeof(TeamScore), sort_by_score);

    for (int i = teamCount; i < this->GetRowCount(); i++) {
        this->results[i]->isHidden = true;
    }

    RKNet::Controller* controller = RKNet::Controller::sInstance;
    ExtendedTeamID selfTeams[2] = {TEAM_COUNT, TEAM_COUNT};
    for (int i = 0; i < racerCount; i++) {
        const RacedataPlayer& player = Players24::GetPlayer(menuScenario, i);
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

    /*
    Every row in its team's colour, the whole bar (select_base). CtrlRaceResult::Fill takes a racer and shows that bar
    only for a local one: the rows passed racer 0 or 1, local on some consoles and not on others (in a 24 players room
    racer 0 is whoever has aid 0), and the other rows only had the small team_color_c at 200, so they showed through.
    Every row now passes a local racer; the local team's row stays the brighter one.
    */
    const u8 localPlayerId = Racedata::sInstance->racesScenario.settings.hudPlayerIds[0];
    for (int i = 0; i < teamCount; i++) {
        this->results[i]->isHidden = false;

        this->results[i]->Fill(i + 1, localPlayerId);
        const bool isSelfTeam = scores[i].team == selfTeams[0] || scores[i].team == selfTeams[1];
        nw4r::lyt::Pane* panes[2] = {this->results[i]->layout.GetPaneByName("select_base"), this->results[i]->layout.GetPaneByName("team_color_c")};
        u8 r, g, b;
        ExtendedTeamSelect::GetTeamColor(scores[i].team, r, g, b);
        if (!isSelfTeam) { //a little darker than the local team's
            r = r * 3 / 4;
            g = g * 3 / 4;
            b = b * 3 / 4;
        }
        for (int p = 0; p < 2; p++) {
            nw4r::lyt::Pane* pane = panes[p];
            if (pane == nullptr) continue;
            nw4r::lyt::Material* mat = pane->GetMaterial();
            pane->alpha = 255;
            pane->flag |= 1;
            if (mat == nullptr) continue;
            for (int c = 0; c < 2; c++) {
                mat->tevColours[c].r = r;
                mat->tevColours[c].g = g;
                mat->tevColours[c].b = b;
                mat->tevColours[c].a = 255;
            }
        }

        this->results[i]->SetPaneVisibility("chara_icon", false);
        this->results[i]->SetPaneVisibility("chara_icon_sha", false);

        this->results[i]->SetTextBoxMessage("player_name", ExtendedTeamSelect::GetTeamNameBmg(scores[i].team), nullptr);

        this->results[i]->FillScore(scores[i].score, BMG_SCORE_PTS);
        this->results[i]->ResetTextBoxMessage("get_point");
    }
}

}  // namespace UI
}  // namespace Pulsar
