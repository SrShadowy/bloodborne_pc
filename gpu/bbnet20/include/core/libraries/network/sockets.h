#pragma once
#include "core/libraries/net/net.h"

namespace Libraries::Net {
inline int P2PCoopSendTo(const void*, u32, u32, u16) { return -1; }
inline int P2PCoopRecvFrom(void*, u32, u32*, u16*) { return -1; }
inline int P2PGamePacketsRecvFrom(void*, u32, u32*, u16*) { return -1; }
} // namespace Libraries::Net
