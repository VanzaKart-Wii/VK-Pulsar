#include <UI/ExtendedTeamSelect/Result/ExtendedTeamResultTotal.hpp>
#include <MarioKartWii/Race/RaceInfo/RaceInfo.hpp>
#include <Race/Players24/Players24.hpp>

namespace Pulsar {
namespace UI {

PageId ExtendedTeamResultTotal::GetNextPage() const {
    SectionId currentId = SectionMgr::sInstance->curSection->sectionId;
    if ((currentId != SECTION_P1_WIFI_FRIEND_VS) && (currentId != SECTION_P1_WIFI_FRIEND_BALLOON) && (currentId != SECTION_P1_WIFI_FRIEND_COIN) && (currentId != SECTION_P1_WIFI_FRIEND_TEAMVS)) {
        if (currentId != SECTION_GP) {
            return PAGE_VS_RACEENDMENU;
        }
        return PAGE_GP_ENDMENU;
    }

    return PAGE_WIFI_VS_RESULTS;
}

void ExtendedTeamResultTotal::OnInit() {
    RacedataScenario& scenario = Racedata::sInstance->racesScenario;

    //Red/blue past 12 racers: the two stock columns with 12 rows each (TeamVSLeaderboardTotal can only show 6)
    if (ExtendedTeamManager::IsRedBlue24()) {
        this->resultCount = 2;
        this->InitControlGroup(this->resultCount);
        for (int i = 0; i < this->resultCount; i++) {
            this->AddControl(i, this->results[i], 0);
            this->results[i].LoadWide(i, static_cast<ExtendedTeamID>(i), true);
        }
        return;
    }

    int teamCount = 0;
    bool teamPresent[TEAM_COUNT];
    for (int i = 0; i < TEAM_COUNT; i++) {
        teamPresent[i] = false;
    }

    const u32 racerCount = ExtendedTeamManager::GetRacerCount();
    for (int i = 0; i < racerCount; i++) {
        ExtendedTeamID team = ExtendedTeamManager::sInstance->GetPlayerTeam(i);
        if (team >= TEAM_COUNT) continue;
        if (!teamPresent[team]) {
            teamCount++;
            teamPresent[team] = true;
        }
    }

    int controlLoadedCount = 0;
    this->InitControlGroup(teamCount);
    for (int i = 0; i < TEAM_COUNT; i++) {
        if (!teamPresent[i])
            continue;

        this->AddControl(controlLoadedCount, this->results[controlLoadedCount], 0);
        //Two teams of up to 12 (ExpGPVSLeaderboardUpdate::GetNextPage): red/blue's 24 columns, recoloured
        if (teamCount == 2 && racerCount > 12) results[controlLoadedCount].LoadWide(controlLoadedCount, (ExtendedTeamID)i, false);
        else results[controlLoadedCount].Load((ExtendedTeamID)i, teamCount, controlLoadedCount);

        controlLoadedCount++;
    }
    this->resultCount = controlLoadedCount;
}

bool ExtendedTeamResultTotal::CanEnd() {
    for (int i = 0; i < this->resultCount; i++) {
        if (this->results[i].IsResultAnimDone()) {
            return true;
        }
    }

    return false;
}

/*
Red/blue past 12 racers: who won, as TeamVSLeaderboardTotal::FillRows (8085e9e4) writes it in
SectionParams::lastBattleWinningTeam for the results after the set (WiFiVSResults' congratulations, 806463a0: red,
blue, or 2 for a draw). This page replaces that one, so the value stayed at the room start's 2 and every set ended in a
draw. The teams' points are their racers' totals, as in the columns (CtrlRaceResultExtendedTeams).
*/
void ExtendedTeamResultTotal::FillRows() {
    if (!ExtendedTeamManager::IsRedBlue24()) return;
    const RacedataScenario& scenario = Racedata::sInstance->menusScenario;
    const u32 racerCount = ExtendedTeamManager::GetRacerCount();
    u32 red = 0;
    u32 blue = 0;
    for (u32 i = 0; i < racerCount && i < ExtendedTeamManager::MAX_PLAYERS; i++) {
        const RacedataPlayer& player = Players24::GetPlayer(scenario, i);
        if (player.playerType == PLAYER_NONE) continue;
        if (player.team == ::TEAM_RED) red += player.score;
        else if (player.team == ::TEAM_BLUE) blue += player.score;
    }
    SectionMgr::sInstance->sectionParams->lastBattleWinningTeam = red > blue ? ::TEAM_RED : red < blue ? ::TEAM_BLUE : ::TEAM_NONE; //the game's Team, not ExtendedTeamID
}

}  // namespace UI
}  // namespace Pulsar