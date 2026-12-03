// SPDX-License-Identifier: GPL-2.0-or-later
// Yharnam Together's item trading in the port's overlay. The trade calls are the game thread's:
// GameTick (run there by the co-op code) fills a snapshot and runs what the window queued.
#include "bbport_coop_trade.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "bbcoop.h"
#include "imgui.h"
#include "ui_strings.h"

namespace Extra::Ui {
namespace {

using UI::L;
using Clock = std::chrono::steady_clock;

constexpr uint32_t Echoes = 1, Goods = 2, Item = 3; // bbcoop_trade_*'s kinds
constexpr uint32_t GoodsCategory = 0x40000000;

struct Entry {
    uint32_t kind, id, held;
};
struct Partner {
    std::string member, name;
};
struct State {
    Clock::time_point at{}; // the last game tick
    std::vector<Partner> partners;
    std::vector<Entry> items;
    uint64_t ask = 0;
    std::string question, notice;
    Clock::time_point notice_until{};
};

std::mutex mutex;
State shared;
std::vector<std::function<void()>> commands; // run on the game's thread

void GameTick() {
    std::vector<std::function<void()>> run;
    {
        std::scoped_lock lock{mutex};
        run.swap(commands);
    }
    for (const auto& command : run) command();

    static Clock::time_point read_at{};
    const auto now = Clock::now();
    if (run.empty() && now - read_at < std::chrono::milliseconds(500)) return;
    read_at = now;

    State next;
    next.at = now;
    for (int i = 0, n = bbcoop_trade_partner_count(); i < n; ++i) {
        char member[64]{}, name[64]{};
        if (bbcoop_trade_partner(i, member, sizeof(member), name, sizeof(name))) {
            next.partners.push_back({member, name});
        }
    }
    const auto add = [&](uint32_t kind, uint32_t id) {
        const uint32_t held = bbcoop_trade_held(kind, id);
        if (held > 0 && bbcoop_trade_tradeable(kind, id)) next.items.push_back({kind, id, held});
    };
    add(Echoes, 0);
    static uint32_t ids[2048];
    const int count = bbcoop_trade_items(ids, 2048);
    std::sort(ids, ids + count);
    for (int i = 0; i < count; ++i) {
        if (i > 0 && ids[i] == ids[i - 1]) continue;
        if ((ids[i] & 0xF0000000) == GoodsCategory) {
            add(Goods, ids[i] & ~GoodsCategory);
        } else {
            add(Item, ids[i]);
        }
    }
    char text[512]{};
    if (bbcoop_trade_ask(&next.ask, text, sizeof(text))) {
        next.question = text;
    } else {
        next.ask = 0;
    }
    char notice[256]{};
    const bool noticed = bbcoop_trade_notice(notice, sizeof(notice)) != 0;

    std::scoped_lock lock{mutex};
    next.notice = noticed ? notice : shared.notice;
    next.notice_until = noticed ? now + std::chrono::seconds(6) : shared.notice_until;
    shared = std::move(next);
}

void Queue(std::function<void()> command) {
    std::scoped_lock lock{mutex};
    commands.push_back(std::move(command));
}

// shortcut: only these have names here; the rest show their id. Name them when the game's item
// text is read.
std::string Label(const Entry& e) {
    if (e.kind == Echoes) return L("Blood Echoes", "Ecos de Sangue", "Отголоски крови");
    if (e.kind == Goods && e.id == 1000) return L("Blood Vial", "Frasco de Sangue", "Склянка");
    if (e.kind == Goods && e.id == 900) return L("Quicksilver Bullet", "Bala de Mercúrio", "Пуля");
    char text[48]{};
    std::snprintf(text, sizeof(text), e.kind == Goods ? "%s #%u" : "%s 0x%08X",
                  e.kind == Goods ? L("Goods", "Item", "Предмет")
                                  : L("Equipment", "Equipamento", "Снаряжение"),
                  e.id);
    return text;
}

void DrawWindow(const State& state, float scale) {
    static int partner = 0;
    static uint32_t kind = 0, id = 0;
    static int amount = 1;
    static bool confirm = false;
    ImGui::SetNextWindowSize({380.0f * scale, 420.0f * scale}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(L("Item Trade###coop_trade", "Troca de Itens###coop_trade",
                        "Обмен###coop_trade"))) {
        ImGui::End();
        return;
    }
    if (state.ask != 0) {
        ImGui::TextWrapped("%s", state.question.c_str());
        const uint64_t ask = state.ask;
        if (ImGui::Button(L("Accept", "Aceitar", "Принять"))) {
            Queue([ask] { bbcoop_trade_answer(ask, 1); });
        }
        ImGui::SameLine();
        if (ImGui::Button(L("Decline", "Recusar", "Отклонить"))) {
            Queue([ask] { bbcoop_trade_answer(ask, 0); });
        }
        ImGui::Separator();
    }
    if (state.partners.empty()) {
        ImGui::TextWrapped("%s", L("Nobody to give to on this map.",
                                   "Ninguém neste mapa para receber.", "Некому передать."));
        ImGui::End();
        return;
    }
    partner = std::clamp(partner, 0, static_cast<int>(state.partners.size()) - 1);
    if (ImGui::BeginCombo(L("To", "Para", "Кому"), state.partners[partner].name.c_str())) {
        for (int i = 0; i < static_cast<int>(state.partners.size()); ++i) {
            ImGui::PushID(i);
            if (ImGui::Selectable(state.partners[i].name.c_str(), i == partner)) {
                partner = i;
                confirm = false;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    const Entry* chosen = nullptr;
    ImGui::BeginChild("##items", {0.0f, 240.0f * scale}, ImGuiChildFlags_Borders);
    for (const Entry& e : state.items) {
        const bool selected = e.kind == kind && e.id == id;
        const std::string line = Label(e) + "  (" + std::to_string(e.held) + ")";
        if (ImGui::Selectable(line.c_str(), selected)) {
            kind = e.kind;
            id = e.id;
            amount = 1;
            confirm = false;
        }
        if (e.kind == kind && e.id == id) chosen = &e;
    }
    ImGui::EndChild();
    if (chosen) {
        // An item of its own goes one at a time (the first entry of its id).
        const int most = chosen->kind == Item ? 1 : static_cast<int>(
            std::min<uint32_t>(chosen->held, chosen->kind == Echoes ? 999'999'999u : 99u));
        if (ImGui::InputInt(L("Quantity", "Quantidade", "Количество"), &amount)) confirm = false;
        amount = std::clamp(amount, 1, std::max(most, 1));
        if (!confirm) {
            confirm = ImGui::Button(L("Offer", "Oferecer", "Предложить"));
        } else if (ImGui::Button(L("Confirm: give", "Confirmar: dar", "Подтвердить"))) {
            const std::string to = state.partners[partner].member;
            const uint32_t k = kind, i = id, n = static_cast<uint32_t>(amount);
            Queue([to, k, i, n] { bbcoop_trade_offer_to(to.c_str(), k, i, n, 0); });
            confirm = false;
        }
    }
    ImGui::End();
}

} // namespace

void DrawCoopTrade(float scale, bool window) {
    bbcoop_trade_set_ui_tick(GameTick);
    State state;
    {
        std::scoped_lock lock{mutex};
        state = shared;
    }
    const auto now = Clock::now();
    const bool live = now - state.at < std::chrono::seconds(2);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const float x = 40.0f * scale, y = ImGui::GetIO().DisplaySize.y * 0.7f;
    if (now < state.notice_until) {
        dl->AddText({x, y}, IM_COL32(245, 205, 110, 240), state.notice.c_str());
    }
    if (!window) {
        if (live && state.ask != 0) {
            dl->AddText({x, y + 22.0f * scale}, IM_COL32_WHITE,
                        L("Trade offer: open the Yharnam Together window to answer",
                          "Oferta de troca: abra a janela Yharnam Together para responder",
                          "Предложение обмена: откройте окно Yharnam Together"));
        }
        return;
    }
    if (live) DrawWindow(state, scale);
}

} // namespace Extra::Ui
