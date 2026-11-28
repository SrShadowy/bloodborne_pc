// SPDX-License-Identifier: GPL-2.0-or-later
// bbport: the IME text filter the game installs through sceImeDialogInit. shadPS4 calls it while
// typing and again when the dialog commits; Bloodborne uses it to turn keyboard input into its own
// glyph alphabet. The HLE's SDL text entry has no OSK, so we call it once on commit instead.
#include <cstdint>
#include <cstdio>
#include <cstring>

using ImeTextFilter = int32_t (__attribute__((sysv_abi)) *)(uint16_t *, uint32_t *,
                                                            const uint16_t *, uint32_t);

extern "C" void extra_ime_write(uint16_t *buffer, uint32_t max_length, void *filter_ptr,
                                const char *utf8) {
    auto filter = reinterpret_cast<ImeTextFilter>(filter_ptr);
    // The game's buffer holds max_length chars plus a terminator.
    uint16_t src[2049], out[2049];
    uint32_t n = 0;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(utf8); *p && n < 2048;) {
        uint32_t c;
        int extra;
        if (*p < 0x80) { c = *p; extra = 0; }
        else if ((*p & 0xE0) == 0xC0) { c = *p & 31; extra = 1; }
        else if ((*p & 0xF0) == 0xE0) { c = *p & 15; extra = 2; }
        else { c = *p & 7; extra = 3; }
        ++p;
        for (int k = 0; k < extra && (*p & 0xC0) == 0x80; ++k) c = (c << 6) | (*p++ & 63);
        if (c >= 0x10000) {
            if (n + 2 > 2048) break;
            c -= 0x10000;
            src[n++] = static_cast<uint16_t>(0xD800 + (c >> 10));
            src[n++] = static_cast<uint16_t>(0xDC00 + (c & 1023));
        } else {
            src[n++] = static_cast<uint16_t>(c);
        }
    }
    src[n] = 0;

    uint32_t out_len = 2048;
    if (!filter || filter(out, &out_len, src, n) != 0 || out_len > max_length) {
        // No filter (or it refused): copy the text verbatim, capped at the game's buffer.
        uint32_t m = 0;
        for (uint32_t i = 0; i < n && m < max_length;) {
            uint32_t c = src[i++];
            if (c >= 0xD800 && c < 0xDC00 && i < n && src[i] >= 0xDC00 && src[i] < 0xE000) {
                c = 0x10000 + ((c - 0xD800) << 10) + (src[i++] - 0xDC00);
            }
            if (c >= 0x10000) {
                if (m + 2 > max_length) break;
                c -= 0x10000;
                buffer[m++] = static_cast<uint16_t>(0xD800 + (c >> 10));
                buffer[m++] = static_cast<uint16_t>(0xDC00 + (c & 1023));
            } else {
                buffer[m++] = static_cast<uint16_t>(c);
            }
        }
        buffer[m] = 0;
        std::printf("Runtime: ImeDialog filter %s, verbatim %u chars\n",
                    !filter ? "absent" : "refused", m);
        return;
    }

    std::memcpy(buffer, out, out_len * sizeof(uint16_t));
    buffer[out_len] = 0;
    std::printf("Runtime: ImeDialog filter applied, %u chars\n", out_len);
}
