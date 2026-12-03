#include "bridge_internal.h"

std::string krkr_font_describe(const std::string &encoding_hint) {
    /* TODO: map the hint onto the engine font charset. auto must not guess
     * from a sample checked into Git. fallback names stay in the profile. */
    if (encoding_hint == "auto" || encoding_hint == "utf8" ||
        encoding_hint == "gb18030" || encoding_hint == "shift_jis") {
        return encoding_hint;
    }
    return "rejected";
}
