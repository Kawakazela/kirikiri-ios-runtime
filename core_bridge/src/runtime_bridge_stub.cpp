#include "krkr_runtime_api.h"
#include "bridge_internal.h"

#include <cctype>
#include <cstdio>
#include <string>

namespace {

enum State { Uninit, Ready, Running, Paused, Stopped };

State g_state = Uninit;
KrkrLogCallback g_log = nullptr;
void *g_userdata = nullptr;
std::string g_log_path;
KrkrParsedProfile g_profile;

void emit(const std::string &line) {
    if (g_log) {
        g_log(line.c_str(), g_userdata);
    }
    if (g_log_path.empty()) {
        return;
    }
    FILE *file = std::fopen(g_log_path.c_str(), "ab");
    if (!file) {
        return;
    }
    std::fwrite(line.data(), 1, line.size(), file);
    std::fputc('\n', file);
    std::fclose(file);
}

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

std::string read_file(const char *path, std::string *error) {
    FILE *file = std::fopen(path, "rb");
    if (!file) {
        *error = "profile not found";
        return {};
    }
    std::string data;
    char buffer[4096];
    size_t count = 0;
    while ((count = std::fread(buffer, 1, sizeof buffer, file)) > 0) {
        data.append(buffer, count);
    }
    std::fclose(file);
    return data;
}

std::string log_path_for(const char *profile) {
    const std::string path(profile);
    const auto slash = path.find_last_of("/\\");
    if (slash == std::string::npos) {
        return "krkr_console.log";
    }
    return path.substr(0, slash + 1) + "krkr_console.log";
}

const char *action_name(KrkrInputAction action) {
    switch (action) {
    case KRKR_ACTION_ADVANCE:
        return "advance";
    case KRKR_ACTION_MENU:
        return "menu";
    case KRKR_ACTION_FAST_FORWARD_TOGGLE:
        return "fast_forward_toggle";
    case KRKR_ACTION_AUTO_MODE:
        return "auto_mode";
    case KRKR_ACTION_BACKLOG:
        return "backlog";
    case KRKR_ACTION_CANCEL:
        return "cancel";
    case KRKR_ACTION_UP:
        return "up";
    case KRKR_ACTION_DOWN:
        return "down";
    case KRKR_ACTION_LEFT:
        return "left";
    case KRKR_ACTION_RIGHT:
        return "right";
    }
    return nullptr;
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

void krkr_set_log_callback(KrkrLogCallback callback, void *userdata) {
    g_log = callback;
    g_userdata = userdata;
}

int krkr_init_with_profile(const char *profile_json_path) {
    if (!profile_json_path || !profile_json_path[0]) {
        emit("error missing profile path");
        return -1;
    }
    if (g_state == Running) {
        emit("error already running");
        return -1;
    }
    std::string error;
    const std::string json = read_file(profile_json_path, &error);
    if (!error.empty()) {
        emit("error " + error);
        return -1;
    }
    KrkrParsedProfile parsed;
    if (!krkr_parse_profile(json, &parsed)) {
        emit("error " + parsed.error);
        return -1;
    }
    g_profile = parsed;
    g_log_path = log_path_for(profile_json_path);
    FILE *truncated = std::fopen(g_log_path.c_str(), "wb");
    if (truncated) {
        std::fclose(truncated);
    }
    g_state = Ready;
    const std::string line =
        "init entry_dir=" + g_profile.entry_dir + " save_dir=" + g_profile.save_dir +
        " patches_enabled=" + (g_profile.patches_enabled ? "1" : "0") +
        " encoding_hint=" + g_profile.encoding_hint + " scale_mode=" + g_profile.scale_mode +
        " plugin_strategy=" + g_profile.plugin_strategy + " patch_plan=" + krkr_vfs_describe(g_profile) +
        " font=" + krkr_font_describe(g_profile.encoding_hint) +
        " plugins=" + krkr_plugin_describe(g_profile.plugin_strategy);
    emit(line);
    return 0;
}

int krkr_start(void) {
    if (g_state != Ready && g_state != Stopped) {
        emit("error start rejected");
        return -1;
    }
    g_state = Running;
    emit("state running");
    return 0;
}

int krkr_step_frame(double delta_sec) {
    if (g_state != Running || delta_sec < 0) {
        emit("error step rejected");
        return -1;
    }
    char line[64];
    std::snprintf(line, sizeof line, "step delta=%.6f", delta_sec);
    emit(line);
    return 0;
}

int krkr_pause(void) {
    if (g_state != Running) {
        emit("error pause rejected");
        return -1;
    }
    g_state = Paused;
    emit("state paused");
    return 0;
}

int krkr_resume(void) {
    if (g_state != Paused) {
        emit("error resume rejected");
        return -1;
    }
    g_state = Running;
    emit("state running");
    return 0;
}

int krkr_stop(void) {
    if (g_state == Uninit) {
        emit("error stop rejected");
        return -1;
    }
    g_state = Stopped;
    emit("state stopped");
    return 0;
}

int krkr_resize_viewport(int width, int height, float scale) {
    if (g_state == Uninit || width <= 0 || height <= 0 || scale <= 0) {
        emit("error resize rejected");
        return -1;
    }
    char line[96];
    std::snprintf(line, sizeof line, "viewport width=%d height=%d scale=%.3f", width, height, static_cast<double>(scale));
    emit(line);
    return 0;
}

int krkr_send_action(KrkrInputAction action) {
    const char *name = action_name(action);
    if (g_state == Uninit || !name) {
        emit("error action rejected");
        return -1;
    }
    std::string line = "action ";
    line += name;
    emit(line);
    return 0;
}
