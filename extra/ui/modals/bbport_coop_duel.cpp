// SPDX-License-Identifier: GPL-2.0-or-later
// Yharnam Together's teams' duels in the port's overlay. The one-on-one duel's buttons (accept,
// decline, cancel) stay in the Yharnam Together window.
#include "bbport_coop_duel.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>

#include "bbcoop.h"
#include "imgui.h"
#include "ui_strings.h"

namespace Extra::Ui {
namespace {

using UI::L;

const char* TeamName(int team) {
    switch (team) {
    case BBCOOP_DUEL_TEAM_YHARNAMITES: return "Yharnamites";
    case BBCOOP_DUEL_TEAM_HUNTERS: return L("Hunters", "Caçadores", "Охотники");
    case BBCOOP_DUEL_TEAM_GREAT_ONES: return L("Great Ones", "Grandes Seres", "Великие");
    default: return L("Out", "Fora", "Нет");
    }
}

} // namespace

void DrawCoopTeamDuel(float scale) {
    uint32_t ask = 0;
    char from[64]{};
    int mine = 0;
    static char names[3][256];
    const bool asked = bbcoop_duel_ask(&ask, from, sizeof(from)) &&
                       bbcoop_duel_ask_teams(ask, &mine, names);
    bbcoop_duel duel{};
    bbcoop_duel_view(&duel);
    bbcoop_duel_candidate hunters[BBCOOP_DUEL_CANDIDATES]{};
    const int count =
        duel.may_propose ? bbcoop_duel_candidates(hunters, BBCOOP_DUEL_CANDIDATES) : 0;
    if (!asked && count < 2) return;

    ImGui::SetNextWindowSize({360.0f * scale, 0.0f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin(L("Team Duel###coop_duel", "Duelo em Times###coop_duel",
                       "Командная дуэль###coop_duel"))) {
        if (asked) {
            for (int t = 0; t < 3; ++t) {
                if (!names[t][0]) continue;
                ImGui::TextWrapped("%s%s: %s", TeamName(t + 1), mine == t + 1 ? " *" : "",
                                   names[t]);
            }
        } else {
            static std::map<std::string, int> picks; // by member
            int teams[BBCOOP_DUEL_CANDIDATES]{};
            std::set<int> used;
            for (int i = 0; i < count; ++i) {
                int& pick = picks.try_emplace(hunters[i].member, hunters[i].self ? 1 : 2)
                                .first->second;
                ImGui::PushID(i);
                ImGui::SetNextItemWidth(160.0f * scale);
                if (ImGui::BeginCombo(hunters[i].name, TeamName(pick))) {
                    for (int t = 0; t <= 3; ++t) {
                        if (ImGui::Selectable(TeamName(t), pick == t)) pick = t;
                    }
                    ImGui::EndCombo();
                }
                ImGui::PopID();
                teams[i] = pick;
                if (pick != 0) used.insert(pick);
            }
            ImGui::BeginDisabled(used.size() < 2);
            if (ImGui::Button(L("Propose team duel", "Propor duelo em times", "Предложить"))) {
                bbcoop_duel_propose_teams(hunters, teams, count);
            }
            ImGui::EndDisabled();
        }
    }
    ImGui::End();
}

} // namespace Extra::Ui
