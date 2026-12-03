// SPDX-License-Identifier: GPL-2.0-or-later
/* Thin C dispatch wrappers for Yharnam Together (bbcoop.h / bbcoop_api.h).
 * Zero-cost no-ops when BB_BBSC != 1 or when The Hunter's Dream (thd) is active. */
#include "gpu/bbcoop.h"
#include "gpu/bbcoop_api.h"
#include <string.h>

static BbCoopApi g_coop_api;

void bbcoop_register_api(const BbCoopApi *api) {
    if (api) g_coop_api = *api;
    else memset(&g_coop_api, 0, sizeof(g_coop_api));
}

int bbcoop_is_active(void) {
    return g_coop_api.install != NULL;
}

void bbcoop_note_segment(uint64_t address, uint64_t size, unsigned flags) {
    if (g_coop_api.note_segment) g_coop_api.note_segment(address, size, flags);
}
void bbcoop_install(unsigned char *image, uint64_t eboot_size, void *code, uint64_t code_size,
                    const char *app0) {
    if (g_coop_api.install) g_coop_api.install(image, eboot_size, code, code_size, app0);
}
void bbcoop_crash_report(void *exception_pointers) {
    if (g_coop_api.crash_report) g_coop_api.crash_report(exception_pointers);
}
void bbcoop_window_closing(void) {
    if (g_coop_api.window_closing) g_coop_api.window_closing();
}
int bbcoop_autoplay_pad(uint32_t *buttons, uint8_t sticks[4]) {
    return g_coop_api.autoplay_pad ? g_coop_api.autoplay_pad(buttons, sticks) : 0;
}
void bbcoop_party_death_pad(uint32_t *buttons, uint8_t sticks[4], uint8_t *l2, uint8_t *r2) {
    if (g_coop_api.party_death_pad) g_coop_api.party_death_pad(buttons, sticks, l2, r2);
}
void bbcoop_free_camera_pad(uint32_t *buttons, uint8_t sticks[4], uint8_t *l2, uint8_t *r2) {
    if (g_coop_api.free_camera_pad) g_coop_api.free_camera_pad(buttons, sticks, l2, r2);
}
int bbcoop_camera_mouse(float dx, float dy) {
    return g_coop_api.camera_mouse ? g_coop_api.camera_mouse(dx, dy) : 0;
}
void bbcoop_map_from_pad(void) {
    if (g_coop_api.map_from_pad) g_coop_api.map_from_pad();
}
void bbcoop_ping_aim(void) {
    if (g_coop_api.ping_aim) g_coop_api.ping_aim();
}
void bbcoop_file_opened(const char *guest_path) {
    if (g_coop_api.file_opened) g_coop_api.file_opened(guest_path);
}
void bbcoop_trophy_unlocked(int32_t trophy_id) {
    if (g_coop_api.trophy_unlocked) g_coop_api.trophy_unlocked(trophy_id);
}
int bbcoop_sound_held(void) {
    return g_coop_api.sound_held ? g_coop_api.sound_held() : 0;
}
int bbcoop_cutscene_skip(void) {
    return g_coop_api.cutscene_skip ? g_coop_api.cutscene_skip() : 0;
}
int bbcoop_cutscene_vote_pad(int options) {
    return g_coop_api.cutscene_vote_pad ? g_coop_api.cutscene_vote_pad(options) : 0;
}
int bbcoop_cutscene_vote(int *want, int *watching) {
    return g_coop_api.cutscene_vote ? g_coop_api.cutscene_vote(want, watching) : 0;
}
int bbcoop_team_menu_back(void) {
    return g_coop_api.team_menu_back ? g_coop_api.team_menu_back() : 0;
}
void bbcoop_team_menu(int open) {
    if (g_coop_api.team_menu) g_coop_api.team_menu(open);
}
int bbcoop_lobby_view(bbcoop_lobby *lobby) {
    return g_coop_api.lobby_view ? g_coop_api.lobby_view(lobby) : 0;
}
void bbcoop_lobby_request(int action, const char *id) {
    if (g_coop_api.lobby_request) g_coop_api.lobby_request(action, id);
}
int bbcoop_sign_in_problem(char *server, size_t server_size, char *reason, size_t reason_size) {
    return g_coop_api.sign_in_problem ? g_coop_api.sign_in_problem(server, server_size, reason, reason_size) : 0;
}
int bbcoop_party_panel(bbcoop_panel *panel) {
    return g_coop_api.party_panel ? g_coop_api.party_panel(panel) : 0;
}
int bbcoop_team_travel_view(bbcoop_team_travel *travel) {
    return g_coop_api.team_travel_view ? g_coop_api.team_travel_view(travel) : 0;
}
void bbcoop_team_travel_answer(int yes) {
    if (g_coop_api.team_travel_answer) g_coop_api.team_travel_answer(yes);
}
void bbcoop_team_choose(int what) {
    if (g_coop_api.team_choose) g_coop_api.team_choose(what);
}
void bbcoop_duel_view(bbcoop_duel *duel) {
    if (g_coop_api.duel_view) g_coop_api.duel_view(duel);
    else if (duel) memset(duel, 0, sizeof(*duel));
}
void bbcoop_duel_propose(void) {
    if (g_coop_api.duel_propose) g_coop_api.duel_propose();
}
void bbcoop_duel_cancel(void) {
    if (g_coop_api.duel_cancel) g_coop_api.duel_cancel();
}
int bbcoop_duel_ask(uint32_t *id, char *name, size_t size) {
    return g_coop_api.duel_ask ? g_coop_api.duel_ask(id, name, size) : 0;
}
void bbcoop_duel_answer(uint32_t id, int accept) {
    if (g_coop_api.duel_answer) g_coop_api.duel_answer(id, accept);
}
int bbcoop_duel_notice(int *kind, int *team, char *name, size_t size) {
    return g_coop_api.duel_notice ? g_coop_api.duel_notice(kind, team, name, size) : 0;
}
void bbcoop_invade(int on) {
    if (g_coop_api.invade) g_coop_api.invade(on);
}
void bbcoop_team_allow_invaders(int allow) {
    if (g_coop_api.team_allow_invaders) g_coop_api.team_allow_invaders(allow);
}
int bbcoop_invasion_view(bbcoop_invasion *view) {
    return g_coop_api.invasion_view ? g_coop_api.invasion_view(view) : 0;
}
int bbcoop_compass_view(bbcoop_compass *compass) {
    return g_coop_api.compass_view ? g_coop_api.compass_view(compass) : 0;
}
int bbcoop_map_view(bbcoop_map *map, int open) {
    return g_coop_api.map_view ? g_coop_api.map_view(map, open) : 0;
}
int bbcoop_rot_view(bbcoop_rot *rot) {
    return g_coop_api.rot_view ? g_coop_api.rot_view(rot) : 0;
}
int bbcoop_pings_view(bbcoop_pings *pings) { // [extra]
    return g_coop_api.pings_view ? g_coop_api.pings_view(pings) : 0;
}
void bbcoop_ping_label(const char *name, int has_distance, float distance, const char *area,
                       char *out, size_t size) {
    if (size) out[0] = 0;
    if (g_coop_api.ping_label) g_coop_api.ping_label(name, has_distance, distance, area, out, size);
}
int bbcoop_map_screen(void) {
    return g_coop_api.map_screen ? g_coop_api.map_screen() : 0;
}
void bbcoop_map_menu(int open) {
    if (g_coop_api.map_menu) g_coop_api.map_menu(open);
}
void bbcoop_map_travel(int32_t warp_point) {
    if (g_coop_api.map_travel) g_coop_api.map_travel(warp_point);
} // [extra]
/* [extra] trading */
void bbcoop_trade_set_ui_tick(void (*tick)(void)) {
    if (g_coop_api.trade_set_ui_tick) g_coop_api.trade_set_ui_tick(tick);
}
int bbcoop_trade_partner_count(void) {
    return g_coop_api.trade_partner_count ? g_coop_api.trade_partner_count() : 0;
}
int bbcoop_trade_partner(int index, char *member, size_t member_size, char *name, size_t name_size) {
    return g_coop_api.trade_partner ? g_coop_api.trade_partner(index, member, member_size, name, name_size) : 0;
}
uint32_t bbcoop_trade_held(uint32_t kind, uint32_t id) {
    return g_coop_api.trade_held ? g_coop_api.trade_held(kind, id) : 0;
}
int bbcoop_trade_tradeable(uint32_t kind, uint32_t id) {
    return g_coop_api.trade_tradeable ? g_coop_api.trade_tradeable(kind, id) : 0;
}
int bbcoop_trade_items(uint32_t *ids, int max) {
    return g_coop_api.trade_items ? g_coop_api.trade_items(ids, max) : 0;
}
int bbcoop_trade_offer_to(const char *member, uint32_t kind, uint32_t id, uint32_t count, uint32_t handle) {
    return g_coop_api.trade_offer_to ? g_coop_api.trade_offer_to(member, kind, id, count, handle) : 0;
}
int bbcoop_trade_ask(uint64_t *id, char *text, size_t size) {
    return g_coop_api.trade_ask ? g_coop_api.trade_ask(id, text, size) : 0;
}
int bbcoop_trade_answer(uint64_t id, int accept) {
    return g_coop_api.trade_answer ? g_coop_api.trade_answer(id, accept) : 0;
}
int bbcoop_trade_notice(char *text, size_t size) {
    return g_coop_api.trade_notice ? g_coop_api.trade_notice(text, size) : 0;
}
/* [extra] */
/* [extra] teams' duels */
int bbcoop_duel_candidates(bbcoop_duel_candidate *out, int max) {
    return g_coop_api.duel_candidates ? g_coop_api.duel_candidates(out, max) : 0;
}
void bbcoop_duel_propose_teams(const bbcoop_duel_candidate *hunters, const int *teams, int count) {
    if (g_coop_api.duel_propose_teams) g_coop_api.duel_propose_teams(hunters, teams, count);
}
int bbcoop_duel_ask_teams(uint32_t id, int *mine, char names[3][256]) {
    return g_coop_api.duel_ask_teams ? g_coop_api.duel_ask_teams(id, mine, names) : 0;
}
/* [extra] */
