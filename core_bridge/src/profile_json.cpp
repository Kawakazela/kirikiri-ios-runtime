#include "bridge_internal.h"

#include <cctype>
#include <string>

namespace {

void skip_ws(const std::string &text, size_t *index) {
    while (*index < text.size() &&
           std::isspace(static_cast<unsigned char>(text[*index]))) {
        ++*index;
    }
}

bool parse_string(const std::string &text, size_t *index, std::string *out) {
    skip_ws(text, index);
    if (*index >= text.size() || text[*index] != '"') {
        return false;
    }
    ++*index;
    out->clear();
    while (*index < text.size() && text[*index] != '"') {
        if (text[*index] == '\\' && *index + 1 < text.size()) {
            const char next = text[*index + 1];
            out->push_back(next == 'n' ? '\n' : next == 't' ? '\t' : next);
            *index += 2;
            continue;
        }
        out->push_back(text[(*index)++]);
    }
    if (*index >= text.size() || text[*index] != '"') {
        return false;
    }
    ++*index;
    return true;
}

bool span_value(const std::string &text, size_t *index, std::string *raw) {
    skip_ws(text, index);
    if (*index >= text.size()) {
        return false;
    }
    const size_t start = *index;
    const char head = text[*index];
    if (head == '"') {
        std::string ignored;
        if (!parse_string(text, index, &ignored)) {
            return false;
        }
        *raw = text.substr(start, *index - start);
        return true;
    }
    if (head == '{' || head == '[') {
        const char open = head;
        const char close = head == '{' ? '}' : ']';
        int depth = 0;
        bool in_string = false;
        bool escaped = false;
        for (; *index < text.size(); ++*index) {
            const char ch = text[*index];
            if (in_string) {
                if (escaped) {
                    escaped = false;
                    continue;
                }
                if (ch == '\\') {
                    escaped = true;
                    continue;
                }
                if (ch == '"') {
                    in_string = false;
                }
                continue;
            }
            if (ch == '"') {
                in_string = true;
                continue;
            }
            if (ch == open) {
                ++depth;
            } else if (ch == close) {
                --depth;
                if (depth == 0) {
                    ++*index;
                    *raw = text.substr(start, *index - start);
                    return true;
                }
            }
        }
        return false;
    }
    if (text.compare(*index, 4, "true") == 0) {
        *index += 4;
        *raw = "true";
        return true;
    }
    if (text.compare(*index, 5, "false") == 0) {
        *index += 5;
        *raw = "false";
        return true;
    }
    if (text.compare(*index, 4, "null") == 0) {
        *index += 4;
        *raw = "null";
        return true;
    }
    if (head == '-' || std::isdigit(static_cast<unsigned char>(head))) {
        ++*index;
        while (*index < text.size()) {
            const unsigned char ch = static_cast<unsigned char>(text[*index]);
            if (!std::isdigit(ch) && ch != '.' && ch != '-' && ch != '+' && ch != 'e' && ch != 'E') {
                break;
            }
            ++*index;
        }
        *raw = text.substr(start, *index - start);
        return !raw->empty();
    }
    return false;
}

bool find_key_value(const std::string &object, const char *key, std::string *raw) {
    size_t index = 0;
    skip_ws(object, &index);
    if (index >= object.size() || object[index] != '{') {
        return false;
    }
    ++index;
    while (index < object.size()) {
        skip_ws(object, &index);
        if (index >= object.size()) {
            return false;
        }
        if (object[index] == '}') {
            return false;
        }
        std::string token;
        if (!parse_string(object, &index, &token)) {
            return false;
        }
        skip_ws(object, &index);
        if (index >= object.size() || object[index] != ':') {
            return false;
        }
        ++index;
        std::string value;
        if (!span_value(object, &index, &value)) {
            return false;
        }
        if (token == key) {
            *raw = value;
            return true;
        }
        skip_ws(object, &index);
        if (index < object.size() && object[index] == ',') {
            ++index;
        }
    }
    return false;
}

bool unquote(const std::string &raw, std::string *out) {
    size_t index = 0;
    return parse_string(raw, &index, out);
}

bool parse_bool(const std::string &raw, bool *out) {
    if (raw == "true") {
        *out = true;
        return true;
    }
    if (raw == "false") {
        *out = false;
        return true;
    }
    return false;
}

bool allowed_patch(const std::string &name) {
    return name == "patch.xp3" || name == "patch.tjs" || name == "xp3filter.tjs";
}

bool parse_order(const std::string &array, std::vector<KrkrPatchItem> *out) {
    size_t index = 0;
    skip_ws(array, &index);
    if (index >= array.size() || array[index] != '[') {
        return false;
    }
    ++index;
    out->clear();
    while (index < array.size()) {
        skip_ws(array, &index);
        if (index < array.size() && array[index] == ']') {
            return true;
        }
        std::string item;
        if (!span_value(array, &index, &item)) {
            return false;
        }
        std::string name_raw;
        std::string enabled_raw;
        KrkrPatchItem patch;
        if (!find_key_value(item, "name", &name_raw) || !unquote(name_raw, &patch.name) ||
            !allowed_patch(patch.name) || !find_key_value(item, "enabled", &enabled_raw) ||
            !parse_bool(enabled_raw, &patch.enabled)) {
            return false;
        }
        out->push_back(patch);
        skip_ws(array, &index);
        if (index < array.size() && array[index] == ',') {
            ++index;
        }
    }
    return false;
}

}  // namespace

bool krkr_parse_profile(const std::string &json, KrkrParsedProfile *out) {
    *out = KrkrParsedProfile();
    std::string raw;
    if (!find_key_value(json, "entry_dir", &raw) || !unquote(raw, &out->entry_dir) || out->entry_dir.empty()) {
        out->error = "missing entry_dir";
        return false;
    }
    if (!find_key_value(json, "save_dir", &raw) || !unquote(raw, &out->save_dir) || out->save_dir.empty()) {
        out->error = "missing save_dir";
        return false;
    }
    std::string patches;
    std::string enabled_raw;
    std::string order_raw;
    if (!find_key_value(json, "patches", &patches) || !find_key_value(patches, "enabled", &enabled_raw) ||
        !parse_bool(enabled_raw, &out->patches_enabled) || !find_key_value(patches, "order", &order_raw) ||
        !parse_order(order_raw, &out->order)) {
        out->error = "bad patches";
        return false;
    }
    std::string fonts;
    if (!find_key_value(json, "fonts", &fonts) || !find_key_value(fonts, "encoding_hint", &raw) ||
        !unquote(raw, &out->encoding_hint) || krkr_font_describe(out->encoding_hint) == "rejected") {
        out->error = "bad encoding_hint";
        return false;
    }
    std::string display;
    if (!find_key_value(json, "display", &display) || !find_key_value(display, "scale_mode", &raw) ||
        !unquote(raw, &out->scale_mode) ||
        (out->scale_mode != "aspect_fit" && out->scale_mode != "aspect_fill" && out->scale_mode != "integer")) {
        out->error = "bad scale_mode";
        return false;
    }
    std::string plugins;
    if (!find_key_value(json, "plugins", &plugins) || !find_key_value(plugins, "strategy", &raw) ||
        !unquote(raw, &out->plugin_strategy) || krkr_plugin_describe(out->plugin_strategy) == "rejected") {
        out->error = "bad plugin strategy";
        return false;
    }
    return true;
}
