#pragma once
#include <string>

namespace rfui {

// The built-in LVGL fonts only cover ASCII. Replace curly quotes with plain
// ones and any other multi-byte character with '?' so labels never request
// a glyph the font doesn't have.
inline std::string sanitizeText(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size();) {
        unsigned char c = (unsigned char)in[i];
        if (c < 0x80) { out += (char)c; i++; continue; }
        if (c == 0xE2 && i + 2 < in.size() && (unsigned char)in[i + 1] == 0x80) {
            unsigned char t = (unsigned char)in[i + 2];
            if (t == 0x98 || t == 0x99) { out += '\''; i += 3; continue; }
            if (t == 0x9C || t == 0x9D) { out += '"'; i += 3; continue; }
        }
        size_t len = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC0) ? 2 : 1;
        out += '?';
        i += len;
    }
    return out;
}

} // namespace rfui
