// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace Extra::Ui {

// Item trading between party members (every overlay frame). `window` shows the trade window;
// offers to this player and trade notices show as text without it.
void DrawCoopTrade(float scale, bool window);

} // namespace Extra::Ui
