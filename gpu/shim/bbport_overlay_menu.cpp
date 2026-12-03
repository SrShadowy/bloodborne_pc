// SPDX-FileCopyrightText: Copyright 2026 bbport contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#include "bbport_overlay.h"
#include "bbport_overlay_internal.h"
#include "bbport_overlay_sections.h"
#include "bbport_settings.h"
#include "bbcoop.h"
#include "bbcoop_api.h"
#include "extra/ui/modals/bbport_coop_duel.h"  // [extra]
#include "extra/ui/modals/bbport_coop_map.h"   // [extra]
#include "extra/ui/modals/bbport_coop_trade.h" // [extra]
#include "ui_manager.h"
#include "adw_menu.h"
#include "imgui.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

extern "C" void runtime_restart(void); // bb-probe (probe.c)

namespace BbOverlay::detail {

static bool yharnam_window_open = false;

static inline const char* L(int lang, const char* en, const char* pt, const char* ru) {
    return (lang == 1) ? pt : (lang == 2) ? ru : en;
}

static const char* TabTitle(int i, int lang) {
    static const char* const t[][3] = {
        {"Game", "Jogo", "Игра"},
        {"Display", "Tela", "Экран"},
        {"Graphics", "Gráficos", "Графика"},
        {"Effects", "Efeitos", "Эффекты"},
        {"Performance", "Desempenho", "Производительность"},
        {"Controls", "Controles", "Управление"},
        {"Mods & Patches", "Mods e patches", "Моды"},
        {"Developer", "Desenvolvedor", "Разработчик"},
        {"Trophies", "Troféus", "Трофеи"},
        {"Online", "Online", "Онлайн"},
        {"Log", "Registro", "Журнал"},
    };
    return (i >= 0 && i < 11) ? t[i][(lang == 1) ? 1 : (lang == 2) ? 2 : 0] : "";
}

static const char* TabSubtitle(int i, int lang) {
    static const char* const s[][3] = {
        {"Game files, language, and process actions.", "Configurações de idioma e gerenciamento do processo.", "Язык и управление процессом."},
        {"Output resolution, aspect ratio, and display mode.", "Resolução de saída, formato de tela e modo de exibição.", "Разрешение и режим экрана."},
        {"Temporal upscaler, internal resolution, and sharpness.", "Apskeler temporal, resolução interna e nitidez.", "Временной апскейлер и резкость."},
        {"Visual post-processing, lighting, and photo mode.", "Pós-processamento visual, iluminação e modo foto.", "Постобработка и фоторежим."},
        {"Frame rate limit, frame generation, and metrics.", "Taxa de quadros, geração de quadros e métricas de desempenho.", "Частота кадров и оверлей."},
        {"Controller, keyboard, and mouse settings.", "Controle, teclado e câmera do mouse.", "Управление, клавиатура e мышь."},
        {"Loaded game modifications and patches.", "Modificações carregadas e patches da comunidade.", "Загруженные модификации."},
        {"Memory inspection and debugging tools.", "Ferramentas de análise de memória e depuração.", "Инструменты отладки."},
        {"Earned achievements and campaign progress.", "Conquistas obtidas e progresso da campanha.", "Трофеи и прогресс."},
        {"Discord Rich Presence and network connectivity.", "Discord Rich Presence e conexões de rede.", "Discord Rich Presence."},
        {"Shader compilation and runtime diagnostic history.", "Compilação de shaders e histórico do runtime.", "Компиляция шейдеров."},
    };
    return (i >= 0 && i < 11) ? s[i][(lang == 1) ? 1 : (lang == 2) ? 2 : 0] : "";
}

static void DrawTabIcon(ImDrawList* draw, int tab, ImVec2 p, float s, ImU32 col) {
    const float th = std::max(1.4f * s, 1.0f);
    const float x = p.x, y = p.y;
    switch (tab) {
    case 0: // Game (Gamepad)
        draw->AddRect(ImVec2(x + 1.0f * s, y + 3.0f * s), ImVec2(x + 15.0f * s, y + 13.0f * s), col, 4.0f * s, 0, th);
        draw->AddLine(ImVec2(x + 3.5f * s, y + 8.0f * s), ImVec2(x + 7.5f * s, y + 8.0f * s), col, th);
        draw->AddLine(ImVec2(x + 5.5f * s, y + 6.0f * s), ImVec2(x + 5.5f * s, y + 10.0f * s), col, th);
        draw->AddCircleFilled(ImVec2(x + 11.5f * s, y + 6.8f * s), 1.1f * s, col);
        draw->AddCircleFilled(ImVec2(x + 13.0f * s, y + 9.2f * s), 1.1f * s, col);
        break;
    case 1: // Display (Screen)
        draw->AddRect(ImVec2(x + 1.5f * s, y + 2.0f * s), ImVec2(x + 14.5f * s, y + 11.5f * s), col, 1.5f * s, 0, th);
        draw->AddLine(ImVec2(x + 8.0f * s, y + 11.5f * s), ImVec2(x + 8.0f * s, y + 14.5f * s), col, th);
        draw->AddLine(ImVec2(x + 5.0f * s, y + 14.5f * s), ImVec2(x + 11.0f * s, y + 14.5f * s), col, th);
        break;
    case 2: // Graphics (Palette)
        draw->AddCircle(ImVec2(x + 8.0f * s, y + 8.0f * s), 6.5f * s, col, 0, th);
        draw->AddCircleFilled(ImVec2(x + 6.0f * s, y + 5.5f * s), 1.2f * s, col);
        draw->AddCircleFilled(ImVec2(x + 9.5f * s, y + 5.5f * s), 1.2f * s, col);
        draw->AddCircleFilled(ImVec2(x + 11.5f * s, y + 8.5f * s), 1.2f * s, col);
        draw->AddCircleFilled(ImVec2(x + 7.0f * s, y + 11.0f * s), 1.3f * s, col);
        break;
    case 3: // Effects (Moon)
        draw->PathArcTo(ImVec2(x + 7.5f * s, y + 8.0f * s), 6.0f * s, -1.2f, 2.2f);
        draw->PathArcTo(ImVec2(x + 10.0f * s, y + 8.0f * s), 4.6f * s, 2.0f, -1.0f);
        draw->PathStroke(col, ImDrawFlags_Closed, th);
        break;
    case 4: // Performance (Gauge / Speedometer)
        draw->PathArcTo(ImVec2(x + 8.0f * s, y + 9.5f * s), 6.0f * s, 3.14159f * 0.85f, 3.14159f * 2.15f);
        draw->PathStroke(col, 0, th);
        draw->AddLine(ImVec2(x + 8.0f * s, y + 9.5f * s), ImVec2(x + 11.5f * s, y + 6.0f * s), col, th);
        draw->AddCircleFilled(ImVec2(x + 8.0f * s, y + 9.5f * s), 1.5f * s, col);
        break;
    case 5: // Controls (Keyboard)
        draw->AddRect(ImVec2(x + 1.5f * s, y + 3.0f * s), ImVec2(x + 14.5f * s, y + 13.0f * s), col, 2.0f * s, 0, th);
        draw->AddLine(ImVec2(x + 3.5f * s, y + 6.0f * s), ImVec2(x + 5.5f * s, y + 6.0f * s), col, th);
        draw->AddLine(ImVec2(x + 7.0f * s, y + 6.0f * s), ImVec2(x + 9.0f * s, y + 6.0f * s), col, th);
        draw->AddLine(ImVec2(x + 10.5f * s, y + 6.0f * s), ImVec2(x + 12.5f * s, y + 6.0f * s), col, th);
        draw->AddLine(ImVec2(x + 4.5f * s, y + 9.5f * s), ImVec2(x + 11.5f * s, y + 9.5f * s), col, th);
        break;
    case 6: // Mods (Folder)
        draw->AddLine(ImVec2(x + 2.0f * s, y + 4.0f * s), ImVec2(x + 6.0f * s, y + 4.0f * s), col, th);
        draw->AddLine(ImVec2(x + 6.0f * s, y + 4.0f * s), ImVec2(x + 8.0f * s, y + 6.0f * s), col, th);
        draw->AddRect(ImVec2(x + 2.0f * s, y + 6.0f * s), ImVec2(x + 14.5f * s, y + 13.5f * s), col, 1.5f * s, 0, th);
        break;
    case 7: // Developer (Terminal)
        draw->AddRect(ImVec2(x + 1.5f * s, y + 2.5f * s), ImVec2(x + 14.5f * s, y + 13.5f * s), col, 2.0f * s, 0, th);
        draw->AddLine(ImVec2(x + 4.0f * s, y + 5.5f * s), ImVec2(x + 6.5f * s, y + 8.0f * s), col, th);
        draw->AddLine(ImVec2(x + 6.5f * s, y + 8.0f * s), ImVec2(x + 4.0f * s, y + 10.5f * s), col, th);
        draw->AddLine(ImVec2(x + 8.5f * s, y + 10.5f * s), ImVec2(x + 11.5f * s, y + 10.5f * s), col, th);
        break;
    case 8: { // Trophies (Star)
        const ImVec2 center(x + 8.0f * s, y + 8.0f * s);
        ImVec2 pts[10];
        for (int k = 0; k < 10; ++k) {
            const float a = -1.570796f + k * (3.14159265f / 5.0f);
            const float r = (k % 2 == 0) ? (6.2f * s) : (2.8f * s);
            pts[k] = ImVec2(center.x + std::cos(a) * r, center.y + std::sin(a) * r);
        }
        draw->AddPolyline(pts, 10, col, ImDrawFlags_Closed, th);
        break;
    }
    case 9: // Online (Globe)
        draw->AddCircle(ImVec2(x + 8.0f * s, y + 8.0f * s), 6.5f * s, col, 0, th);
        draw->AddLine(ImVec2(x + 1.5f * s, y + 8.0f * s), ImVec2(x + 14.5f * s, y + 8.0f * s), col, th);
        draw->AddLine(ImVec2(x + 8.0f * s, y + 1.5f * s), ImVec2(x + 8.0f * s, y + 14.5f * s), col, th);
        draw->AddEllipse(ImVec2(x + 8.0f * s, y + 8.0f * s), ImVec2(3.2f * s, 6.5f * s), col, 0.0f, 0, th);
        break;
    case 10: // Log (Document)
        draw->AddLine(ImVec2(x + 3.0f * s, y + 2.0f * s), ImVec2(x + 10.0f * s, y + 2.0f * s), col, th);
        draw->AddLine(ImVec2(x + 10.0f * s, y + 2.0f * s), ImVec2(x + 13.0f * s, y + 5.0f * s), col, th);
        draw->AddLine(ImVec2(x + 13.0f * s, y + 5.0f * s), ImVec2(x + 13.0f * s, y + 14.0f * s), col, th);
        draw->AddLine(ImVec2(x + 13.0f * s, y + 14.0f * s), ImVec2(x + 3.0f * s, y + 14.0f * s), col, th);
        draw->AddLine(ImVec2(x + 3.0f * s, y + 14.0f * s), ImVec2(x + 3.0f * s, y + 2.0f * s), col, th);
        draw->AddLine(ImVec2(x + 5.5f * s, y + 7.0f * s), ImVec2(x + 10.5f * s, y + 7.0f * s), col, th);
        draw->AddLine(ImVec2(x + 5.5f * s, y + 9.5f * s), ImVec2(x + 10.5f * s, y + 9.5f * s), col, th);
        draw->AddLine(ImVec2(x + 5.5f * s, y + 12.0f * s), ImVec2(x + 8.5f * s, y + 12.0f * s), col, th);
        break;
    }
}

static void RenderTabContent(int tab, BbSettings::Values& s, int lang, float scale) {
    switch (tab) {
    case 0: { // Jogo
        static const char* languages[] = {"English", "Português (Brasil)", "Русский"};
        int cur_lang = s.menu_language.load();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(L(lang, "Language:", "Idioma:", "Язык:"));
        ImGui::SameLine(90.0f * scale);
        ImGui::SetNextItemWidth(240.0f * scale);
        if (ImGui::Combo("##menu_language", &cur_lang, languages, 3)) {
            s.menu_language = cur_lang;
            s.menu_language_chosen = true;
            BbSettings::Save();
        }
        ImGui::Dummy(ImVec2(0.0f, 6.0f * scale));
        Checkbox(L(lang, "FPS counter in corner", "Contador de FPS no canto da tela", "Счётчик FPS в углу"), s.show_fps);

        ImGui::Dummy(ImVec2(0.0f, 16.0f * scale));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0.0f, 10.0f * scale));

        ImGui::TextDisabled("bbport 0.7 - Bloodborne (CUSA03173)");
        ImGui::TextDisabled("%s", L(lang, "Settings are saved to bbport.ini", "As configurações são salvas em bbport.ini", "Настройки сохраняются в bbport.ini"));

        ImGui::Dummy(ImVec2(0.0f, 14.0f * scale));
        const float btn_w = 200.0f * scale, btn_h = 36.0f * scale;
        if (ImGui::Button(L(lang, "Restart runtime", "Reiniciar runtime", "Перезапуск рантайма"), ImVec2(btn_w, btn_h))) {
            runtime_restart();
        }
        ImGui::SameLine(0.0f, 14.0f * scale);
        static bool quit_confirm = false;
        const char* quit_txt = quit_confirm ?
            L(lang, "Confirm Quit", "Confirmar saída", "Подтвердить") :
            L(lang, "Quit Game", "Sair do jogo", "Выйти из игры");
        if (ImGui::Button(quit_txt, ImVec2(btn_w, btn_h))) {
            if (quit_confirm) {
                SDL_Event quit{};
                quit.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quit);
            }
            quit_confirm = !quit_confirm;
        }
        break;
    }
    case 1: // Tela
        OutputSection(s);
        break;
    case 2: { // Gráficos
        const bool taa = UpscalerSection(s);
        ReactiveMaskSection(s, taa);
        BbOverlaySections::RenderLightGridCheckbox(s, lang, dirty);
        break;
    }
    case 3: // Efeitos
        BbOverlaySections::RenderPhotoModeSection(s, lang, dirty);
        BbOverlaySections::RenderPostProcessingAndLightingSection(s, lang, dirty);
        GameEffectsSection(s);
        break;
    case 4: // Desempenho
        FrameRateLimitSection(s);
        BbOverlaySections::RenderFpsOverlaySection(s, lang, dirty);
        BbOverlaySections::RenderInfoHudSection(s, lang, dirty);
        break;
    case 5: { // Controles
        ImGui::SeparatorText(L(lang, "Mouse Look", "Câmera com o Mouse", "Камера мышью"));
        Checkbox(L(lang, "Mouse capture (F1 releases)", "Captura do mouse (F1 libera)", "Захват мыши (F1 отпускает)"), s.mouse_capture);
        Slider(L(lang, "Mouse sensitivity", "Sensibilidade do mouse", "Чувствительность мыши"), s.mouse_sensitivity, 0.10f, 10.0f);
        Checkbox(L(lang, "Invert mouse Y", "Inverter o eixo Y do mouse", "Инвертировать мышь по вертикали"), s.mouse_invert_y);
        Checkbox(L(lang, "Invert mouse X", "Inverter eixo X do mouse", "Инвертировать мышь по горизонтали"), s.mouse_invert_x);
        Checkbox(L(lang, "Raw 1:1 mouse camera", "Câmera raw 1:1 do mouse", "Прямой ввод мыши 1:1"), s.raw_mouse_camera);
        Checkbox(L(lang, "Slope auto-rotation", "Giro automático em declives", "Автоповорот на склонах"), s.mouse_hold_auto_rotate);

        ImGui::Spacing();
        ImGui::SeparatorText(L(lang, "Right Stick (Camera)", "Velocidade da Câmera (Analógico)", "Скорость камеры (стик)"));
        Slider(L(lang, "Horizontal speed", "Velocidade horizontal", "Скорость по горизонтали"), s.camera_speed[1], 0.25f, 2.0f);
        Slider(L(lang, "Vertical speed", "Velocidade vertical", "Скорость по вертикали"), s.camera_speed[0], 0.25f, 2.0f);

        ImGui::Spacing();
        BbOverlaySections::RenderPromptLayoutSection(s, lang, dirty);

        ImGui::Spacing();
        BbOverlaySections::RenderCameraSection(s, lang, dirty);
        break;
    }
    case 6: // Mods e patches
        ImGui::TextUnformatted(L(lang, "Mods and textures loaded from mods/ directory.",
                                      "Mods e pacotes de texturas carregados da pasta mods/.",
                                      "Моды и текстуры из папки mods/."));
        ImGui::Spacing();
        if (ImGui::Button(L(lang, "Open mods folder", "Abrir pasta de mods", "Открыть папку модов"), ImVec2(200.0f * scale, 34.0f * scale))) {
            (void)std::system("xdg-open \"mods\" &");
        }
        break;
    case 7: // Desenvolvedor
        BbOverlaySections::RenderMemoryToolsSection(scale);
        break;
    case 8: // Troféus
        BbOverlaySections::RenderTrophiesSection(s, lang, dirty, scale);
        break;
    case 9: // Online
        BbOverlaySections::RenderDiscordRpcSection(s, lang, dirty);
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextUnformatted(L(lang, "Yharnam Together (Co-op)",
                                      "Yharnam Together (Co-op)",
                                      "Yharnam Together (Кооператив)"));
        if (!bbcoop_is_active()) {
            ImGui::TextDisabled("%s", L(lang,
                "Inactive (start with BB_BBSC=1 and without BB_NET_BACKEND=thd).",
                "Inativo (inicie com BB_BBSC=1 e sem BB_NET_BACKEND=thd).",
                "Неактивно (запустите с BB_BBSC=1 и без BB_NET_BACKEND=thd)."));
        } else {
            const char* btn_label = yharnam_window_open
                ? L(lang, "Close Yharnam Together window",
                          "Fechar janela Yharnam Together",
                          "Закрыть окно Yharnam Together")
                : L(lang, "Open Yharnam Together window",
                          "Abrir janela Yharnam Together",
                          "Открыть окно Yharnam Together");
            if (ImGui::Button(btn_label, ImVec2(260.0f * scale, 34.0f * scale))) {
                yharnam_window_open = !yharnam_window_open;
            }
        }
        break;
    case 10: // Registro
        ShadersSection();
        break;
    }
}

enum MenuTabId {
    TabGame = 0,
    TabDisplay,
    TabGraphics,
    TabEffects,
    TabPerformance,
    TabControls,
    TabMods,
    TabDeveloper,
    TabTrophies,
    TabOnline,
    TabLog,
    TabCount
};

void Menu() {
    auto& s = BbSettings::Get();
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float scale = base_scale;
    const int lang = s.menu_language.load();

    const float win_w = std::min(1000.0f * scale, vp->WorkSize.x - 40.0f * scale);
    const float win_h = std::min(680.0f * scale, vp->WorkSize.y - 40.0f * scale);
    const float header_h = 48.0f * scale;
    const float sidebar_w = 215.0f * scale;
    const float body_h = win_h - header_h;
    const float content_w = win_w - sidebar_w;

    static int active_tab = TabControls;
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1)) active_tab = (active_tab + TabCount - 1) % TabCount;
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1)) active_tab = (active_tab + 1) % TabCount;

    bool keep_open = true;
    {
        UI::Adw::ScopedTheme theme(scale);
        if (UI::Adw::ModalWindow::Begin("##bbport_overlay_main", &keep_open, win_w, win_h, scale)) {
            const UI::Adw::TopBar::Config top_cfg{
                .brand_prefix = "bbport 0.7",
                .brand_title = "Bloodborne",
                .active_tab_title = TabTitle(active_tab, lang),
                .sidebar_width = sidebar_w,
                .height = header_h,
                .scale = scale,
                .show_close_button = true
            };
            UI::Adw::TopBar::Render(top_cfg, &keep_open);

            if (UI::Adw::Sidebar::Begin(sidebar_w, header_h, body_h, scale)) {
                for (int i = 0; i < TabCount; ++i) {
                    if (UI::Adw::Sidebar::TabItem(i, TabTitle(i, lang), active_tab == i, sidebar_w, scale, DrawTabIcon)) {
                        active_tab = i;
                    }
                }
                UI::Adw::Sidebar::End();
            }

            if (UI::Adw::ContentArea::Begin(sidebar_w, header_h, content_w, body_h, scale)) {
                UI::Adw::ContentArea::Subtitle(TabSubtitle(active_tab, lang), scale);
                RenderTabContent(active_tab, s, lang, scale);
                UI::Adw::ContentArea::End();
            }

            UI::Adw::ModalWindow::End();
        }
    }

    if (!keep_open) {
        BbOverlay::SetOpen(false);
    }

    // Secondary tool windows
    UI::UiManager::Render();
    BbOverlaySections::RenderDiscordRpcWindow(s, s.menu_language, dirty);
    BbOverlaySections::RenderFpsOverlayWindow(s, s.menu_language, dirty);
}

static void DrawYharnamCompass(float scale) {
    bbcoop_compass compass{};
    if (!bbcoop_compass_view(&compass)) return;

    ImGuiIO& io = ImGui::GetIO();
    const float w = 440.0f * scale;
    const float h = 28.0f * scale;
    const float cx = io.DisplaySize.x * 0.5f;
    const float x0 = cx - w * 0.5f;
    const float x1 = cx + w * 0.5f;
    const float y0 = 18.0f * scale;
    const float y1 = y0 + h;
    const float half_w = w * 0.46f;

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(14, 14, 18, 175), 6.0f * scale);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(140, 125, 95, 130), 6.0f * scale);
    dl->AddLine(ImVec2(cx, y0 + 2.0f * scale), ImVec2(cx, y0 + 8.0f * scale),
                IM_COL32(230, 210, 160, 200), 1.5f * scale);

    constexpr float pi = 3.14159265f;
    constexpr float half_span = 1.5707964f;
    struct Cardinal {
        const char* label;
        float angle;
    };
    static constexpr Cardinal cardinals[] = {
        {"N", 0.0f}, {"E", pi * 0.5f}, {"S", pi}, {"W", -pi * 0.5f},
    };
    for (const auto& c : cardinals) {
        float diff = c.angle - compass.heading;
        while (diff > pi) diff -= 2.0f * pi;
        while (diff < -pi) diff += 2.0f * pi;
        if (std::fabs(diff) <= half_span) {
            const float px = cx + (diff / half_span) * half_w;
            dl->AddLine(ImVec2(px, y1 - 6.0f * scale), ImVec2(px, y1 - 2.0f * scale),
                        IM_COL32(185, 175, 155, 160), 1.0f * scale);
            const ImVec2 ts = ImGui::CalcTextSize(c.label);
            dl->AddText(ImVec2(px - ts.x * 0.5f, y0 + 3.0f * scale),
                        IM_COL32(210, 200, 180, 190), c.label);
        }
    }

    if (compass.has_stain) {
        const float sx = cx + std::clamp(compass.stain.x, -1.0f, 1.0f) * half_w;
        char buf[32]{};
        std::snprintf(buf, sizeof(buf), "%.0fm", compass.stain.distance);
        dl->AddCircleFilled(ImVec2(sx, y0 + h * 0.52f), 4.0f * scale, IM_COL32(90, 220, 160, 240));
        const ImVec2 ts = ImGui::CalcTextSize(buf);
        dl->AddText(ImVec2(sx - ts.x * 0.5f, y1 + 2.0f * scale),
                    IM_COL32(90, 220, 160, 230), buf);
    }

    for (int i = 0; i < compass.count; ++i) {
        const auto& m = compass.markers[i];
        const float mx = cx + std::clamp(m.x, -1.0f, 1.0f) * half_w;
        const bool down = (m.vital == BBCOOP_VITAL_DOWN || m.vital == BBCOOP_VITAL_DEAD);
        const ImU32 col = down ? IM_COL32(255, 95, 75, 250) : IM_COL32(245, 205, 110, 250);
        dl->AddCircleFilled(ImVec2(mx, y0 + h * 0.52f), 5.0f * scale, col);
        char label[48]{};
        const char* prefix = (m.pinned && m.x < 0.0f) ? "< " : "";
        const char* suffix = (m.pinned && m.x > 0.0f) ? " >" : "";
        std::snprintf(label, sizeof(label), "%s%s %.0fm%s",
                      prefix, m.name[0] ? m.name : "Hunter", m.distance, suffix);
        const ImVec2 ts = ImGui::CalcTextSize(label);
        dl->AddText(ImVec2(mx - ts.x * 0.5f, y1 + 2.0f * scale + (i % 2) * 14.0f * scale),
                    col, label);
    }
}

static void DrawYharnamHud(float scale, int lang) {
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    float y = 66.0f * scale;
    const float x = 22.0f * scale;

    bbcoop_panel panel{};
    if (bbcoop_party_panel(&panel)) {
        if (panel.vital == BBCOOP_VITAL_DOWN || panel.vital == BBCOOP_VITAL_DEAD) {
            char buf[96]{};
            if (panel.give_up > 0.01f) {
                std::snprintf(buf, sizeof(buf), "%s (%.0f%%)",
                              L(lang, "Giving up...", "Desistindo...", "Сдача..."),
                              panel.give_up * 100.0f);
            } else if (panel.needed > 0) {
                std::snprintf(buf, sizeof(buf), "%s (%u/%u)",
                              L(lang, "Downed - waiting revive", "Caído - aguardando revive", "Повержен"),
                              panel.landed, panel.needed);
            } else {
                std::snprintf(buf, sizeof(buf), "%s",
                              L(lang, "Downed", "Caído", "Повержен"));
            }
            dl->AddText(ImVec2(x, y), IM_COL32(255, 110, 90, 240), buf);
            y += 18.0f * scale;
        } else if (panel.vital == BBCOOP_VITAL_SPECTATE && panel.watching) {
            char buf[96]{};
            std::snprintf(buf, sizeof(buf), "%s: %s",
                          L(lang, "Spectating", "Observando", "Наблюдение"),
                          panel.watching_name[0] ? panel.watching_name : "Hunter");
            dl->AddText(ImVec2(x, y), IM_COL32(200, 220, 255, 235), buf);
            y += 18.0f * scale;
        }
        if (panel.revive_target >= 0 && panel.revive_target < panel.member_count) {
            const auto& t = panel.members[panel.revive_target];
            char buf[96]{};
            std::snprintf(buf, sizeof(buf), "%s %s (%u/%u)",
                          L(lang, "Reviving", "Revivendo", "Возрождение"),
                          t.name[0] ? t.name : "Hunter", t.landed, t.needed);
            dl->AddText(ImVec2(x, y), IM_COL32(120, 235, 160, 240), buf);
            y += 18.0f * scale;
        }
    }

    bbcoop_rot rot{};
    if (bbcoop_rot_view(&rot) && rot.count > 0) {
        char buf[64]{};
        std::snprintf(buf, sizeof(buf), "%s: %d", L(lang, "Rot stacks", "Podridão", "Гниль"), rot.count);
        dl->AddText(ImVec2(x, y), IM_COL32(235, 130, 90, 230), buf);
        y += 18.0f * scale;
    }

    static char last_duel_msg[96]{};
    static double duel_msg_until = 0.0;
    int d_kind = 0, d_team = 0;
    char d_name[64]{};
    if (bbcoop_duel_notice(&d_kind, &d_team, d_name, sizeof(d_name)) && d_kind != 0) {
        std::snprintf(last_duel_msg, sizeof(last_duel_msg), "%s: %s",
                      L(lang, "Duel", "Duelo", "Дуэль"), d_name[0] ? d_name : "-");
        duel_msg_until = ImGui::GetTime() + 5.0;
    }
    if (ImGui::GetTime() < duel_msg_until && last_duel_msg[0]) {
        dl->AddText(ImVec2(x, y), IM_COL32(245, 205, 110, 240), last_duel_msg);
    }
}

void YharnamTogetherWindow() {
    static bool was_open = false;
    const bool active = bbcoop_is_active() != 0;
    const int lang = BbSettings::Get().menu_language.load();
    if (active) {
        DrawYharnamCompass(base_scale);
        DrawYharnamHud(base_scale, lang);
        Extra::Ui::DrawCoopPingsAndMap(base_scale); // [extra]
    }
    if (!active) {
        yharnam_window_open = false;
    }
    if (was_open != yharnam_window_open) {
        was_open = yharnam_window_open;
        if (active) bbcoop_team_menu(yharnam_window_open ? 1 : 0);
    }
    if (active) Extra::Ui::DrawCoopTrade(base_scale, yharnam_window_open); // [extra]
    if (!yharnam_window_open) return;
    Extra::Ui::DrawCoopTeamDuel(base_scale); // [extra]
    const float scale = base_scale;
    ImGui::SetNextWindowSize(ImVec2(520.0f * scale, 480.0f * scale), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Yharnam Together (Online)", &yharnam_window_open)) {
        ImGui::End();
        return;
    }

    char srv[128]{}, reason[256]{};
    const int problem = bbcoop_sign_in_problem(srv, sizeof(srv), reason, sizeof(reason));
    if (problem != BBCOOP_SIGN_IN_OK) {
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s (%s): %s",
                           L(lang, "Sign-in problem", "Erro de login", "Ошибка входа"),
                           srv[0] ? srv : "?", reason[0] ? reason : "?");
        ImGui::Separator();
    }

    bbcoop_lobby lobby{};
    if (bbcoop_lobby_view(&lobby)) {
        ImGui::Text("%s: %s | %s",
                    L(lang, "Player", "Jogador", "Игрок"),
                    lobby.me[0] ? lobby.me : "-",
                    lobby.signed_in ? L(lang, "Connected", "Conectado", "Подключено")
                                    : L(lang, "Connecting...", "Conectando...", "Подключение..."));
        if (lobby.notice[0]) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.75f, 0.35f, 1.0f));
            ImGui::TextWrapped("%s", lobby.notice);
            ImGui::PopStyleColor();
        }
        ImGui::Separator();

        if (!lobby.in_team) {
            if (ImGui::Button(L(lang, "Create Team", "Criar Time", "Создать команду"))) {
                bbcoop_lobby_request(BBCOOP_TEAM_CREATE, "");
            }
            ImGui::SameLine();
            if (lobby.quick_match &&
                ImGui::Button(L(lang, "Quick Match", "Partida Rápida", "Быстрый поиск"))) {
                bbcoop_lobby_request(BBCOOP_TEAM_QUICK_MATCH, "");
            }
            static char code_buf[16]{};
            ImGui::SetNextItemWidth(140.0f * scale);
            ImGui::InputText("##yt_code", code_buf, sizeof(code_buf));
            ImGui::SameLine();
            if (ImGui::Button(L(lang, "Join by Code", "Entrar por Código", "Войти по коду"))) {
                bbcoop_lobby_request(BBCOOP_TEAM_JOIN_CODE, code_buf);
            }
            if (lobby.open_count > 0 &&
                ImGui::CollapsingHeader(L(lang, "Open Teams", "Times Abertos", "Открытые команды"))) {
                for (int i = 0; i < lobby.open_count; ++i) {
                    const auto& ot = lobby.open_teams[i];
                    ImGui::PushID(2000 + i);
                    ImGui::Text("%s (%d/%d)", ot.name[0] ? ot.name : "Team", ot.members,
                                lobby.team_size);
                    ImGui::SameLine();
                    if (ot.asked) {
                        if (ImGui::SmallButton(L(lang, "Cancel", "Cancelar", "Отмена"))) {
                            bbcoop_lobby_request(BBCOOP_TEAM_ASK_CANCEL, ot.id);
                        }
                    } else {
                        const char* lbl = ot.open
                            ? L(lang, "Join", "Entrar", "Войти")
                            : L(lang, "Ask", "Pedir", "Запрос");
                        if (ImGui::SmallButton(lbl)) {
                            bbcoop_lobby_request(BBCOOP_TEAM_ASK_JOIN, ot.id);
                        }
                    }
                    ImGui::PopID();
                }
            }
            // [extra] The server's world list is sent even before the player has a team (the
            // server keeps the pick for the team it later makes). Reuse the same list the game's
            // native team screen shows, so an open world can be picked from here too.
            if (lobby.world_count > 0 &&
                ImGui::CollapsingHeader(L(lang, "Server Worlds", "Mundos do Servidor", "Миры сервера"))) {
                ImGui::TextDisabled("%s", L(lang,
                    "Pick a world, then create a team or use Quick Match.",
                    "Escolha um mundo, depois crie um time ou use Partida Rápida.",
                    "Выберите мир, затем создайте команду или быстрый поиск."));
                for (int i = 0; i < lobby.world_count; ++i) {
                    const auto& w = lobby.worlds[i];
                    ImGui::PushID(2500 + i);
                    ImGui::TextUnformatted(w.name[0] ? w.name : "World");
                    ImGui::SameLine();
                    ImGui::TextDisabled("(%d lamps%s%s)", w.lamps, w.when[0] ? ", " : "",
                                        w.when[0] ? w.when : "");
                    ImGui::SameLine();
                    if (w.busy) {
                        ImGui::TextDisabled("%s", L(lang, "in use", "em uso", "занят"));
                    } else if (ImGui::SmallButton(L(lang, "Pick", "Escolher", "Выбрать"))) {
                        bbcoop_lobby_request(BBCOOP_TEAM_WORLD, w.id);
                    }
                    if (w.created[0] || w.characters[0]) {
                        ImGui::TextDisabled("  %s%s%s", w.created[0] ? w.created : "",
                                            w.created[0] && w.characters[0] ? " - " : "",
                                            w.characters[0] ? w.characters : "");
                    }
                    ImGui::PopID();
                }
                if (ImGui::SmallButton(L(lang, "New World", "Novo Mundo", "Новый мир"))) {
                    bbcoop_lobby_request(BBCOOP_TEAM_WORLD, "");
                }
            }
        } else {
            ImGui::Text("%s: %s", L(lang, "Team Code", "Código do Time", "Код команды"),
                        lobby.code[0] ? lobby.code : "-");
            ImGui::SameLine();
            if (ImGui::Button(L(lang, "Leave Team", "Sair do Time", "Покинуть"))) {
                bbcoop_lobby_request(BBCOOP_TEAM_LEAVE, "");
            }
            if (lobby.leader) {
                ImGui::SameLine();
                if (ImGui::Button(L(lang, "New Code", "Novo Código", "Новый код"))) {
                    bbcoop_lobby_request(BBCOOP_TEAM_NEW_CODE, "");
                }
                bool allow_inv = lobby.allow_invaders != 0;
                if (ImGui::Checkbox(L(lang, "Allow Invaders", "Permitir Invasões", "Вторжения"),
                                    &allow_inv)) {
                    bbcoop_team_allow_invaders(allow_inv ? 1 : 0);
                }
                const char* join_labels[] = {
                    L(lang, "Invite Only", "Só Convite", "По приглашению"),
                    L(lang, "Ask to Join", "Pedir p/ Entrar", "По запросу"),
                    L(lang, "Open", "Aberto", "Открыто"),
                };
                int jmode = std::clamp(lobby.join, 0, 2);
                ImGui::SetNextItemWidth(160.0f * scale);
                if (ImGui::Combo(L(lang, "Team Privacy", "Privacidade", "Доступ"), &jmode, join_labels, 3)) {
                    char buf[4]{};
                    std::snprintf(buf, sizeof(buf), "%d", jmode);
                    bbcoop_lobby_request(BBCOOP_TEAM_OPEN, buf);
                }
                if (lobby.world_count > 0 &&
                    ImGui::CollapsingHeader(L(lang, "Shared Worlds", "Mundos Compartilhados", "Общие миры"))) {
                    if (ImGui::SmallButton(L(lang, "New World", "Novo Mundo", "Новый мир"))) {
                        bbcoop_lobby_request(BBCOOP_TEAM_WORLD, "");
                    }
                    for (int i = 0; i < lobby.world_count; ++i) {
                        const auto& w = lobby.worlds[i];
                        ImGui::PushID(3000 + i);
                        const bool selected = (lobby.world == i);
                        if (ImGui::RadioButton(w.name[0] ? w.name : w.id, selected) && !w.busy) {
                            bbcoop_lobby_request(BBCOOP_TEAM_WORLD, w.id);
                        }
                        ImGui::SameLine();
                        ImGui::TextDisabled("(%d lamps%s)", w.lamps, w.busy ? ", busy" : "");
                        if (!selected && !w.busy) {
                            ImGui::SameLine();
                            if (ImGui::SmallButton(L(lang, "Forget", "Esquecer", "Удалить"))) {
                                bbcoop_lobby_request(BBCOOP_TEAM_FORGET_WORLD, w.id);
                            }
                        }
                        ImGui::PopID();
                    }
                }
                if (ImGui::CollapsingHeader(L(lang, "Host Rules", "Regras do Host", "Правила"))) {
                    const char* death_labels[] = {
                        L(lang, "Revive (Downed)", "Reviver (Caído)", "Возрождение"),
                        L(lang, "Spectate", "Espectador", "Наблюдение"),
                    };
                    int dmode = std::clamp(lobby.death_mode, 0, 1);
                    ImGui::SetNextItemWidth(160.0f * scale);
                    if (ImGui::Combo(L(lang, "Death Mode", "Modo de Morte", "Смерть"), &dmode, death_labels, 2)) {
                        char buf[4]{};
                        std::snprintf(buf, sizeof(buf), "%d", dmode);
                        bbcoop_lobby_request(BBCOOP_TEAM_DEATH_MODE, buf);
                    }
                    bool rot = lobby.rule_rot != 0;
                    bool travel = lobby.rule_travel != 0;
                    bool vote = lobby.rule_vote != 0;
                    bool scale_en = lobby.rule_scale != 0;
                    bool ff = lobby.rule_friendly_fire != 0;
                    bool changed = false;
                    changed |= ImGui::Checkbox(L(lang, "Friendly Fire", "Fogo Amigo", "Огонь по своим"), &ff);
                    changed |= ImGui::Checkbox(L(lang, "Rot Penalty", "Penalidade de Podridão", "Гниль"), &rot);
                    changed |= ImGui::Checkbox(L(lang, "Travel Together", "Viajar Junto", "Путешествовать вместе"), &travel);
                    changed |= ImGui::Checkbox(L(lang, "Cutscene Vote", "Votar Cutscene", "Пропуск сцен"), &vote);
                    changed |= ImGui::Checkbox(L(lang, "Enemy Scaling", "Escala de Inimigos", "Масштабирование"), &scale_en);
                    if (changed) {
                        char rbuf[96]{};
                        std::snprintf(rbuf, sizeof(rbuf), "%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%d",
                                      rot ? 1 : 0, travel ? 1 : 0, vote ? 1 : 0, scale_en ? 1 : 0,
                                      lobby.rule_tempo, lobby.rule_hp, lobby.rule_damage,
                                      lobby.rule_poise, ff ? 1 : 0);
                        bbcoop_lobby_request(BBCOOP_TEAM_RULES, rbuf);
                    }
                }
                if (lobby.ask_count > 0) {
                    ImGui::TextUnformatted(L(lang, "Join Requests:", "Pedidos p/ Entrar:", "Запросы:"));
                    for (int i = 0; i < lobby.ask_count; ++i) {
                        ImGui::PushID(4000 + i);
                        ImGui::Text("%s", lobby.asks[i].name);
                        ImGui::SameLine();
                        if (ImGui::SmallButton(L(lang, "Accept", "Aceitar", "Принять"))) {
                            bbcoop_lobby_request(BBCOOP_TEAM_ASK_ACCEPT, lobby.asks[i].id);
                        }
                        ImGui::SameLine();
                        if (ImGui::SmallButton(L(lang, "Decline", "Recusar", "Отклонить"))) {
                            bbcoop_lobby_request(BBCOOP_TEAM_ASK_DECLINE, lobby.asks[i].id);
                        }
                        ImGui::PopID();
                    }
                }
            }
            if (!lobby.in_hunt) {
                if (ImGui::Button(L(lang, "Start / Join Hunt", "Iniciar / Entrar na Caçada", "Начать охоту"))) {
                    bbcoop_team_choose(BBCOOP_TEAM_GO_START);
                }
            } else {
                ImGui::TextColored(ImVec4(0.45f, 0.90f, 0.55f, 1.0f), "%s",
                                   L(lang, "In Hunt", "Na Caçada", "В охоте"));
                ImGui::SameLine();
                if (ImGui::SmallButton(L(lang, "Play Alone", "Jogar Sozinho", "Играть одному"))) {
                    bbcoop_team_choose(BBCOOP_TEAM_GO_ALONE);
                }
            }
            if (lobby.member_count > 0) {
                ImGui::TextUnformatted(L(lang, "Team Members:", "Membros do Time:", "Участники:"));
                for (int i = 0; i < lobby.member_count; ++i) {
                    ImGui::BulletText("%s", lobby.members[i].name);
                }
            }
        }

        if (lobby.invite_count > 0) {
            ImGui::Separator();
            ImGui::TextUnformatted(L(lang, "Invites:", "Convites:", "Приглашения:"));
            for (int i = 0; i < lobby.invite_count; ++i) {
                ImGui::PushID(i);
                ImGui::Text("%s", lobby.invites[i].name);
                ImGui::SameLine();
                if (ImGui::SmallButton(L(lang, "Accept", "Aceitar", "Принять"))) {
                    bbcoop_lobby_request(BBCOOP_TEAM_ACCEPT, lobby.invites[i].id);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton(L(lang, "Decline", "Recusar", "Отклонить"))) {
                    bbcoop_lobby_request(BBCOOP_TEAM_DECLINE, lobby.invites[i].id);
                }
                ImGui::PopID();
            }
        }

        if (lobby.player_count > 0 && (!lobby.in_team || lobby.leader)) { // [extra] join when alone
            if (ImGui::CollapsingHeader(L(lang, "Online Players", "Jogadores Online", "Игроки онлайн"))) {
                for (int i = 0; i < lobby.player_count; ++i) {
                    if (lobby.players[i].in_my_team) continue;
                    ImGui::PushID(1000 + i);
                    ImGui::Text("%s", lobby.players[i].name);
                    if (lobby.players[i].team_leader[0]) { // [extra] which team they are in
                        ImGui::SameLine();
                        ImGui::TextDisabled("(%s: %d%s)", lobby.players[i].team_leader,
                                            lobby.players[i].team_members,
                                            lobby.players[i].team_open
                                                ? L(lang, ", open", ", aberto", ", открыт") : "");
                    }
                    ImGui::SameLine();
                    if (lobby.in_team && lobby.leader) {
                        if (ImGui::SmallButton(L(lang, "Invite", "Convidar", "Пригласить"))) {
                            bbcoop_lobby_request(BBCOOP_TEAM_INVITE, lobby.players[i].id);
                        }
                    } else if (!lobby.in_team && lobby.players[i].team_id[0]) { // [extra] ask to join
                        if (ImGui::SmallButton(L(lang, "Ask to Join", "Pedir Entrar", "Запрос"))) {
                            bbcoop_lobby_request(BBCOOP_TEAM_ASK_JOIN, lobby.players[i].team_id);
                        }
                    }
                    ImGui::PopID();
                }
            }
        }
        if (ImGui::CollapsingHeader(L(lang, "Friends & Search", "Amigos e Busca", "Друзья и поиск"))) {
            static char search_buf[40]{};
            ImGui::SetNextItemWidth(160.0f * scale);
            ImGui::InputText("##yt_search", search_buf, sizeof(search_buf));
            ImGui::SameLine();
            if (ImGui::SmallButton(L(lang, "Search", "Buscar", "Поиск"))) {
                bbcoop_lobby_request(BBCOOP_TEAM_SEARCH, search_buf);
            }
            if (lobby.in_team && lobby.leader && search_buf[0]) {
                ImGui::SameLine();
                if (ImGui::SmallButton(L(lang, "Invite Name", "Convidar Nome", "Пригласить"))) {
                    bbcoop_lobby_request(BBCOOP_TEAM_INVITE_NAME, search_buf);
                }
            }
            for (int i = 0; i < lobby.request_count; ++i) {
                ImGui::PushID(5000 + i);
                ImGui::Text("%s (%s)", lobby.requests[i].name, L(lang, "Friend Req", "Pedido", "Запрос"));
                ImGui::SameLine();
                if (ImGui::SmallButton(L(lang, "Accept", "Aceitar", "Принять"))) {
                    bbcoop_lobby_request(BBCOOP_TEAM_FRIEND_ADD, lobby.requests[i].id);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton(L(lang, "Decline", "Recusar", "Отклонить"))) {
                    bbcoop_lobby_request(BBCOOP_TEAM_FRIEND_DECLINE, lobby.requests[i].id);
                }
                ImGui::PopID();
            }
            for (int i = 0; i < lobby.friend_count; ++i) {
                ImGui::PushID(6000 + i);
                ImGui::Text("%s", lobby.friends[i].name);
                if (lobby.in_team && lobby.leader) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton(L(lang, "Invite", "Convidar", "Пригласить"))) {
                        bbcoop_lobby_request(BBCOOP_TEAM_INVITE, lobby.friends[i].id);
                    }
                }
                ImGui::SameLine();
                if (ImGui::SmallButton(L(lang, "Remove", "Remover", "Удалить"))) {
                    bbcoop_lobby_request(BBCOOP_TEAM_FRIEND_REMOVE, lobby.friends[i].id);
                }
                ImGui::PopID();
            }
            for (int i = 0; i < lobby.search_count; ++i) {
                ImGui::PushID(7000 + i);
                ImGui::Text("%s", lobby.search[i].name);
                if (lobby.search[i].relation == BBCOOP_FRIEND_NONE) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton(L(lang, "Add Friend", "Adicionar", "В друзья"))) {
                        bbcoop_lobby_request(BBCOOP_TEAM_FRIEND_ADD, lobby.search[i].id);
                    }
                }
                if (lobby.in_team && lobby.leader) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton(L(lang, "Invite", "Convidar", "Пригласить"))) {
                        bbcoop_lobby_request(BBCOOP_TEAM_INVITE, lobby.search[i].id);
                    }
                }
                ImGui::PopID();
            }
        }
    }

    bbcoop_map map_info{};
    const int has_map = bbcoop_map_view(&map_info, 0);
    if (has_map && map_info.in_world && map_info.map != 0) {
        ImGui::Text("Map: m%02u_%02u",
                    (map_info.map >> 24) & 0xFFu, (map_info.map >> 16) & 0xFFu);
    }
    if (has_map && map_info.member_count > 0) {
        for (int i = 0; i < map_info.member_count; ++i) {
            const auto& mm = map_info.members[i];
            if (mm.map != 0) {
                ImGui::TextDisabled("  %s -> m%02u_%02u",
                                    mm.name[0] ? mm.name : "Hunter",
                                    (mm.map >> 24) & 0xFFu, (mm.map >> 16) & 0xFFu);
            }
        }
    }

    bbcoop_panel panel{};
    if (bbcoop_party_panel(&panel) && panel.member_count > 0) {
        ImGui::Separator();
        ImGui::TextUnformatted(L(lang, "Party Status:", "Status do Grupo:", "Статус группы:"));
        for (int i = 0; i < panel.member_count; ++i) {
            const auto& m = panel.members[i];
            const char* loc = m.here
                ? L(lang, "Same map", "Mesmo mapa", "На этой карте")
                : L(lang, "Other map", "Outro mapa", "На другой карте");
            ImGui::BulletText("%s  [%s]  HP: %d/%d  V:%u B:%u",
                              m.name[0] ? m.name : "Hunter", loc, m.hp, m.hp_max, m.vials, m.bullets);
        }
    }

    bbcoop_team_travel travel{};
    if (bbcoop_team_travel_view(&travel) && travel.question != 0) {
        ImGui::Separator();
        ImGui::Text("%s (%.0fs)", L(lang, "Team Travel Vote", "Votação de Viagem", "Голосование"),
                    travel.seconds_left);
        if (ImGui::Button(L(lang, "Travel Together", "Viajar Junto", "Вместе"))) {
            bbcoop_team_travel_answer(1);
        }
        ImGui::SameLine();
        if (ImGui::Button(L(lang, "Travel Alone", "Viajar Sozinho", "Одному"))) {
            bbcoop_team_travel_answer(0);
        }
    }

    bbcoop_duel duel{};
    bbcoop_duel_view(&duel);
    uint32_t duel_id = 0;
    char duel_from[64]{};
    if (bbcoop_duel_ask(&duel_id, duel_from, sizeof(duel_from))) {
        ImGui::Separator();
        ImGui::Text("%s: %s", L(lang, "Duel Invite", "Convite de Duelo", "Вызов на дуэль"), duel_from);
        if (ImGui::Button(L(lang, "Accept Duel", "Aceitar Duelo", "Принять"))) {
            bbcoop_duel_answer(duel_id, 1);
        }
        ImGui::SameLine();
        if (ImGui::Button(L(lang, "Decline Duel", "Recusar Duelo", "Отклонить"))) {
            bbcoop_duel_answer(duel_id, 0);
        }
    } else if (duel.may_propose || duel.may_cancel) {
        ImGui::Separator();
        if (duel.may_propose && ImGui::Button(L(lang, "Propose Duel", "Propor Duelo", "Дуэль"))) {
            bbcoop_duel_propose();
        }
        if (duel.may_cancel && ImGui::Button(L(lang, "Cancel Duel", "Cancelar Duelo", "Отменить дуэль"))) {
            bbcoop_duel_cancel();
        }
    }

    bbcoop_invasion inv{};
    const int inv_active = bbcoop_invasion_view(&inv);
    if (inv_active || !lobby.in_team) {
        ImGui::Separator();
        if (inv_active && inv.phase != 0) {
            const char* phase_text = "";
            switch (inv.phase) {
            case BBCOOP_INVASION_SEARCHING:
                phase_text = L(lang, "Searching for target...", "Procurando alvo...", "Поиск цели...");
                break;
            case BBCOOP_INVASION_APPROACHING:
                phase_text = L(lang, "Approaching", "Aproximando", "Приближение");
                break;
            case BBCOOP_INVASION_ACTIVE:
                phase_text = L(lang, "Invasion Active", "Invasão Ativa", "Вторжение активно");
                break;
            case BBCOOP_INVASION_RETURNING:
                phase_text = L(lang, "Returning...", "Retornando...", "Возвращение...");
                break;
            case BBCOOP_INVASION_ENDED:
                phase_text = L(lang, "Invasion Ended", "Invasão Encerrada", "Вторжение завершено");
                break;
            default:
                break;
            }
            const char* role_text = inv.role == BBCOOP_INVASION_TARGET
                ? L(lang, "Target", "Alvo", "Цель")
                : L(lang, "Invader", "Invasor", "Захватчик");
            if (inv.phase == BBCOOP_INVASION_APPROACHING && inv.seconds > 0) {
                ImGui::Text("%s (%s): %s (%ds)", role_text, inv.name[0] ? inv.name : "-", phase_text, inv.seconds);
            } else {
                ImGui::Text("%s (%s): %s", role_text, inv.name[0] ? inv.name : "-", phase_text);
            }
        }
        if (!lobby.in_team && lobby.signed_in) {
            const bool searching_or_in = inv_active &&
                (inv.phase == BBCOOP_INVASION_SEARCHING || inv.phase == BBCOOP_INVASION_APPROACHING ||
                 inv.phase == BBCOOP_INVASION_ACTIVE);
            if (!searching_or_in) {
                if (ImGui::Button(L(lang, "Invade World", "Invadir Mundo", "Вторгнуться"))) {
                    bbcoop_invade(1);
                }
            } else {
                if (ImGui::Button(L(lang, "Leave Invasion", "Sair da Invasão", "Покинуть вторжение"))) {
                    bbcoop_invade(0);
                }
            }
        }
    }

    int vote_want = 0, vote_watching = 0;
    if (bbcoop_cutscene_vote(&vote_want, &vote_watching) && vote_watching > 0) {
        ImGui::Separator();
        ImGui::Text("%s: %d/%d",
                    L(lang, "Cutscene Skip Vote", "Voto para Pular Cutscene", "Пропуск сцены"),
                    vote_want, vote_watching);
    }

    ImGui::End();
}

} // namespace BbOverlay::detail
