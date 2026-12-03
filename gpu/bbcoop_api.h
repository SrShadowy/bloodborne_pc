/* SPDX-License-Identifier: GPL-2.0-or-later */
/* C dispatch table for Yharnam Together (gpu/bbnet20/yt): populated by libbbnet20.so only when
 * BB_BBSC=1 and BB_NET_BACKEND != thd. When NULL, all bbcoop_* calls in src/ are no-ops. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct bbcoop_lobby;
struct bbcoop_panel;
struct bbcoop_team_travel;
struct bbcoop_duel;
struct bbcoop_invasion;
struct bbcoop_compass;
struct bbcoop_map;
struct bbcoop_rot;
struct bbcoop_pings; // [extra]
struct bbcoop_duel_candidate; // [extra]

typedef struct BbCoopApi {
    void (*note_segment)(uint64_t address, uint64_t size, unsigned flags);
    void (*install)(unsigned char *image, uint64_t eboot_size, void *code, uint64_t code_size,
                    const char *app0);
    void (*crash_report)(void *exception_pointers);
    void (*window_closing)(void);
    int (*autoplay_pad)(uint32_t *buttons, uint8_t sticks[4]);
    void (*party_death_pad)(uint32_t *buttons, uint8_t sticks[4], uint8_t *l2, uint8_t *r2);
    void (*free_camera_pad)(uint32_t *buttons, uint8_t sticks[4], uint8_t *l2, uint8_t *r2);
    int (*camera_mouse)(float dx, float dy);
    void (*map_from_pad)(void);
    void (*ping_aim)(void);
    void (*file_opened)(const char *guest_path);
    void (*trophy_unlocked)(int32_t trophy_id);
    int (*sound_held)(void);
    int (*cutscene_skip)(void);
    int (*cutscene_vote_pad)(int options);
    int (*cutscene_vote)(int *want, int *watching);
    int (*team_menu_back)(void);
    void (*team_menu)(int open);
    int (*lobby_view)(struct bbcoop_lobby *lobby);
    void (*lobby_request)(int action, const char *id);
    int (*sign_in_problem)(char *server, size_t server_size, char *reason, size_t reason_size);
    int (*party_panel)(struct bbcoop_panel *panel);
    int (*team_travel_view)(struct bbcoop_team_travel *travel);
    void (*team_travel_answer)(int yes);
    void (*team_choose)(int what);
    void (*duel_view)(struct bbcoop_duel *duel);
    void (*duel_propose)(void);
    void (*duel_cancel)(void);
    int (*duel_ask)(uint32_t *id, char *name, size_t size);
    void (*duel_answer)(uint32_t id, int accept);
    int (*duel_notice)(int *kind, int *team, char *name, size_t size);
    void (*invade)(int on);
    void (*team_allow_invaders)(int allow);
    int (*invasion_view)(struct bbcoop_invasion *view);
    int (*compass_view)(struct bbcoop_compass *compass);
    int (*map_view)(struct bbcoop_map *map, int open);
    int (*rot_view)(struct bbcoop_rot *rot);
    int (*pings_view)(struct bbcoop_pings *pings); // [extra]
    void (*ping_label)(const char *name, int has_distance, float distance, const char *area,
                       char *out, size_t size);
    int (*map_screen)(void);
    void (*map_menu)(int open);
    void (*map_travel)(int32_t warp_point);
    void (*trade_set_ui_tick)(void (*tick)(void));
    int (*trade_partner_count)(void);
    int (*trade_partner)(int index, char *member, size_t member_size, char *name, size_t name_size);
    uint32_t (*trade_held)(uint32_t kind, uint32_t id);
    int (*trade_tradeable)(uint32_t kind, uint32_t id);
    int (*trade_items)(uint32_t *ids, int max);
    int (*trade_offer_to)(const char *member, uint32_t kind, uint32_t id, uint32_t count, uint32_t handle);
    int (*trade_ask)(uint64_t *id, char *text, size_t size);
    int (*trade_answer)(uint64_t id, int accept);
    int (*trade_notice)(char *text, size_t size); // [extra]
    int (*duel_candidates)(struct bbcoop_duel_candidate *out, int max); // [extra]
    void (*duel_propose_teams)(const struct bbcoop_duel_candidate *hunters, const int *teams,
                               int count);
    int (*duel_ask_teams)(uint32_t id, int *mine, char names[3][256]); // [extra]
} BbCoopApi;

void bbcoop_register_api(const BbCoopApi *api);
int bbcoop_is_active(void);

#ifdef __cplusplus
}
#endif
