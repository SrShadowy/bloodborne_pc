// SPDX-License-Identifier: GPL-2.0-or-later
// BB_COOP_AUTO_OPEN_TEAM=1: while the title holds a save load, make an open team on the world the
// team screen already picked (the save's) and start it, without any press.
#pragma once

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "coop.pb.h"

namespace Extra::Coop {

// The next requests toward "leader of a started, open team". One step per lobby state, said again
// after 3 s when unanswered. A member of someone else's team is left to the usual ready flow.
inline std::vector<bbcoop::TeamRequest> AutoOpenTeam(const bbcoop::LobbyState& lobby,
                                                     const std::string& me, std::uint32_t slot,
                                                     std::int64_t now_ms) {
    static std::int64_t said_ms = -1'000'000;
    static int said_step = -1;
    const char* env = std::getenv("BB_COOP_AUTO_OPEN_TEAM");
    if (!env || env[0] != '1' || me.empty()) {
        return {};
    }
    int step = 0; // no team yet
    if (lobby.has_team()) {
        if (lobby.team().leader() != me || lobby.team().started()) {
            return {};
        }
        step = lobby.team().join() != bbcoop::Team::OPEN ? 1 : 2;
    }
    if (step == said_step && now_ms - said_ms < 3000) {
        return {};
    }
    said_step = step;
    said_ms = now_ms;
    std::vector<bbcoop::TeamRequest> requests(1);
    if (step == 0) {
        requests[0].set_action(bbcoop::TeamRequest::CREATE);
    } else if (step == 1) {
        requests[0].set_action(bbcoop::TeamRequest::OPEN);
        requests[0].set_join(bbcoop::Team::OPEN);
    } else {
        requests[0].set_action(bbcoop::TeamRequest::READY);
        requests[0].set_slot(slot);
        requests.emplace_back().set_action(bbcoop::TeamRequest::START);
    }
    return requests;
}

} // namespace Extra::Coop
