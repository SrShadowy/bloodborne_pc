// SPDX-License-Identifier: GPL-2.0-or-later
// Yharnam Together's pings and team map in the port's overlay.
#include "bbport_coop_map.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "bbcoop.h"
#include "imgui.h"
#include "ui_strings.h"

namespace Extra::Ui {
namespace {

using UI::L;

constexpr ImU32 PingColor = IM_COL32(245, 205, 110, 240);
constexpr ImU32 EnemyColor = IM_COL32(235, 95, 80, 240);

void DrawPings(float scale) {
    bbcoop_pings pings{};
    if (!bbcoop_pings_view(&pings)) return;
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    for (int i = 0; i < pings.count; ++i) {
        const bbcoop_ping& p = pings.pings[i];
        if (!p.on_screen) continue;
        // shortcut: the game's picture is taken as the whole display; adjust if letterboxed.
        const ImVec2 at{p.screen_x * size.x, p.screen_y * size.y};
        const float r = 8.0f * scale;
        dl->AddQuadFilled({at.x, at.y - r}, {at.x + r, at.y}, {at.x, at.y + r}, {at.x - r, at.y},
                          p.enemy ? EnemyColor : PingColor);
        char text[96]{};
        bbcoop_ping_label(p.name, p.here, p.distance, "", text, sizeof(text));
        const ImVec2 ts = ImGui::CalcTextSize(text);
        const float x = std::clamp(at.x - ts.x * 0.5f, 0.0f, std::max(size.x - ts.x, 0.0f));
        dl->AddText({x, at.y + r + 2.0f * scale}, PingColor, text);
    }
}

// The player's current map from above (x east, z north): lamps, party and pings.
void DrawPlot(const bbcoop_map& map, float scale) {
    const float side = 360.0f * scale;
    const ImVec2 o = ImGui::GetCursorScreenPos();
    ImGui::Dummy({side, side});
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(o, {o.x + side, o.y + side}, IM_COL32(14, 14, 18, 230), 6.0f * scale);
    if (!map.has_me) return;
    float reach = 20.0f; // metres from the player to the edge
    const auto widen = [&](float x, float z) {
        reach = std::max({reach, std::fabs(x - map.x), std::fabs(z - map.z)});
    };
    for (int i = 0; i < map.lamp_count; ++i) {
        if (map.lamps[i].map == map.map) widen(map.lamps[i].x, map.lamps[i].z);
    }
    for (int i = 0; i < map.member_count; ++i) {
        const auto& m = map.members[i];
        if (m.map == map.map && m.has_at) widen(m.x, m.z);
    }
    const auto put = [&](float x, float z, ImU32 color, const char* text) {
        const float k = side * 0.45f / reach;
        const ImVec2 at{o.x + side * 0.5f + (x - map.x) * k, o.y + side * 0.5f - (z - map.z) * k};
        if (at.x < o.x || at.x > o.x + side || at.y < o.y || at.y > o.y + side) return;
        dl->AddCircleFilled(at, 4.0f * scale, color);
        if (text) dl->AddText({at.x + 6.0f * scale, at.y - 7.0f * scale}, color, text);
    };
    for (int i = 0; i < map.lamp_count; ++i) {
        const auto& lamp = map.lamps[i];
        if (lamp.map != map.map) continue;
        char id[16]{};
        std::snprintf(id, sizeof(id), "%d", lamp.warp_point);
        put(lamp.x, lamp.z, lamp.lit ? IM_COL32(120, 170, 255, 255) : IM_COL32(110, 110, 120, 255),
            id);
    }
    for (int i = 0; i < map.member_count; ++i) {
        const auto& m = map.members[i];
        if (m.map == map.map && m.has_at) put(m.x, m.z, IM_COL32(90, 220, 160, 255), m.name);
    }
    bbcoop_pings pings{};
    bbcoop_pings_view(&pings);
    for (int i = 0; i < pings.count; ++i) {
        const auto& p = pings.pings[i];
        if (p.map == map.map) put(p.x, p.z, p.enemy ? EnemyColor : PingColor, p.name);
    }
    put(map.x, map.z, IM_COL32_WHITE, L("You", "Você", "Вы"));
}

void DrawMap(float scale) {
    bool open = true;
    ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f},
                            ImGuiCond_Appearing, {0.5f, 0.5f});
    if (ImGui::Begin(L("Team Map###coop_map", "Mapa do Time###coop_map", "Карта###coop_map"),
                     &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        bbcoop_map map{};
        if (!bbcoop_map_view(&map, 1) || !map.in_world) {
            ImGui::TextUnformatted(L("Reading the world...", "Lendo o mundo...", "Загрузка..."));
        } else {
            DrawPlot(map, scale);
            ImGui::SameLine();
            ImGui::BeginChild("##lamps", {240.0f * scale, 360.0f * scale});
            ImGui::TextUnformatted(L("Lit lamps (travel)", "Lanternas acesas (viajar)", "Лампы"));
            ImGui::BeginDisabled(map.block != BBCOOP_MAP_GO);
            for (int i = 0; i < map.lamp_count; ++i) {
                const auto& lamp = map.lamps[i];
                if (!lamp.lit) continue;
                char text[48]{};
                std::snprintf(text, sizeof(text), "m%02u_%02u  #%d", (lamp.map >> 24) & 0xFFu,
                              (lamp.map >> 16) & 0xFFu, lamp.warp_point);
                if (ImGui::Button(text, {-1.0f, 0.0f})) {
                    bbcoop_map_travel(lamp.warp_point);
                    open = false;
                }
            }
            ImGui::EndDisabled();
            ImGui::EndChild();
        }
    }
    ImGui::End();
    if (!open || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) bbcoop_map_menu(0);
}

} // namespace

void DrawCoopPingsAndMap(float scale) {
    DrawPings(scale);
    if (bbcoop_map_screen()) DrawMap(scale);
}

} // namespace Extra::Ui
