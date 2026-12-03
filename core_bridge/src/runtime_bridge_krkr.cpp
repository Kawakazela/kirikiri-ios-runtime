#include "krkr_runtime_api.h"
#include "bridge_internal.h"

#include "SDLApplication.h"
#include "CharacterSet.h"

#include <SDL.h>

#include <cstdio>
#include <string>
#include <vector>

#if defined(KRKR_HAS_IOS_HOST)
extern "C" int krkr_embed_sdl_view(void *host);
#endif

extern "C" {
void krkrsdl2_set_exepath(const tjs_char *path);
void krkrsdl2_set_datapath(const tjs_char *path);
void krkrsdl2_set_project_dir(const tjs_char *path);
void krkrsdl2_set_block_same_layer_patches(int block);
}

namespace {

enum State { Uninit, Ready, Running, Paused, Stopped };

State g_state = Uninit;
KrkrLogCallback g_log = nullptr;
void *g_userdata = nullptr;
std::string g_log_path;
KrkrParsedProfile g_profile;
tjs_string g_exepath;
tjs_string g_datapath;
tjs_string g_project;
std::vector<tjs_string> g_arg_store;
std::vector<tjs_char *> g_argv;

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

std::string join_path(const std::string &dir, const char *leaf) {
    if (dir.empty()) {
        return leaf;
    }
    const char tail = dir.back();
    if (tail == '/' || tail == '\\') {
        return dir + leaf;
    }
    const char sep = dir.find('\\') != std::string::npos ? '\\' : '/';
    return dir + sep + leaf;
}

std::string with_slash(const std::string &dir) {
    if (dir.empty()) {
        return dir;
    }
    const char tail = dir.back();
    if (tail == '/' || tail == '\\') {
        return dir;
    }
    const char sep = dir.find('\\') != std::string::npos ? '\\' : '/';
    return dir + sep;
}

bool to_wide(const std::string &utf8, tjs_string *out) {
    return TVPUtf8ToUtf16(*out, utf8);
}

void install_hooks() {
    const std::string exe = join_path(g_profile.entry_dir, "krkrsdl2");
    to_wide(exe, &g_exepath);
    to_wide(g_profile.save_dir, &g_datapath);
    to_wide(with_slash(g_profile.entry_dir), &g_project);
    krkrsdl2_set_exepath(g_exepath.c_str());
    krkrsdl2_set_datapath(g_datapath.c_str());
    krkrsdl2_set_project_dir(g_project.c_str());
    krkrsdl2_set_block_same_layer_patches(g_profile.patches_enabled ? 0 : 1);

    g_arg_store.clear();
    g_arg_store.emplace_back();
    g_arg_store.emplace_back();
    g_arg_store.emplace_back();
    to_wide("krkrsdl2", &g_arg_store[0]);
    to_wide("-datapath", &g_arg_store[1]);
    g_arg_store[2] = g_datapath;
    g_argv.clear();
    for (auto &arg : g_arg_store) {
        g_argv.push_back(arg.empty() ? nullptr : &arg[0]);
    }
    krkrsdl2_set_args(static_cast<int>(g_argv.size()), g_argv.data());
}

bool key_for(KrkrInputAction action, SDL_Keycode *key, SDL_Keymod *mod) {
    *mod = KMOD_NONE;
    switch (action) {
    case KRKR_ACTION_ADVANCE:
        *key = SDLK_RETURN;
        return true;
    case KRKR_ACTION_MENU:
        *key = SDLK_ESCAPE;
        return true;
    case KRKR_ACTION_FAST_FORWARD_TOGGLE:
        *key = SDLK_SPACE;
        *mod = KMOD_LCTRL;
        return true;
    case KRKR_ACTION_AUTO_MODE:
        *key = SDLK_a;
        return true;
    case KRKR_ACTION_BACKLOG:
        *key = SDLK_b;
        return true;
    case KRKR_ACTION_CANCEL:
        *key = SDLK_ESCAPE;
        return true;
    case KRKR_ACTION_UP:
        *key = SDLK_UP;
        return true;
    case KRKR_ACTION_DOWN:
        *key = SDLK_DOWN;
        return true;
    case KRKR_ACTION_LEFT:
        *key = SDLK_LEFT;
        return true;
    case KRKR_ACTION_RIGHT:
        *key = SDLK_RIGHT;
        return true;
    }
    return false;
}

void push_key(SDL_Keycode key, SDL_Keymod mod) {
    SDL_Event down{};
    down.type = SDL_KEYDOWN;
    down.key.state = SDL_PRESSED;
    down.key.keysym.sym = key;
    down.key.keysym.mod = mod;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_KEYUP;
    up.key.state = SDL_RELEASED;
    SDL_PushEvent(&up);
}

}  // namespace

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
    install_hooks();
    g_state = Ready;
    const std::string line =
        "init entry_dir=" + g_profile.entry_dir + " save_dir=" + g_profile.save_dir +
        " patches_enabled=" + (g_profile.patches_enabled ? "1" : "0") +
        " encoding_hint=" + g_profile.encoding_hint + " scale_mode=" + g_profile.scale_mode +
        " plugin_strategy=" + g_profile.plugin_strategy + " patch_plan=" + krkr_vfs_describe(g_profile) +
        " font=" + krkr_font_describe(g_profile.encoding_hint) +
        " plugins=" + krkr_plugin_describe(g_profile.plugin_strategy) +
        " backend=krkrsdl2";
    emit(line);
    return 0;
}

int krkr_start(void) {
    if (g_state != Ready && g_state != Stopped) {
        emit("error start rejected");
        return -1;
    }
    install_hooks();
    if (krkrsdl2_init_platform()) {
        emit("error engine init failed");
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
    if (!krkrsdl2_step_frame()) {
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
    if (g_state == Running || g_state == Paused) {
        krkrsdl2_cleanup();
    }
    g_state = Stopped;
    emit("state stopped");
    return 0;
}

int krkr_attach_host_view(void *ui_view) {
    if (!ui_view) {
        emit("error host view missing");
        return -1;
    }
#if defined(KRKR_HAS_IOS_HOST)
    if (g_state != Running && g_state != Paused) {
        return -1;
    }
    if (krkr_embed_sdl_view(ui_view) != 0) {
        return -1;
    }
    emit("host view attached");
    return 0;
#else
    emit("host view ignored");
    return 0;
#endif
}

int krkr_resize_viewport(int width, int height, float scale) {
    if (g_state == Uninit || width <= 0 || height <= 0 || scale <= 0) {
        emit("error resize rejected");
        return -1;
    }
    SDL_Window *window = SDL_GetKeyboardFocus();
    if (!window) {
        window = SDL_GetMouseFocus();
    }
    if (window) {
        SDL_SetWindowSize(window, width, height);
    }
    char line[96];
    std::snprintf(line, sizeof line, "viewport width=%d height=%d scale=%.3f", width, height, static_cast<double>(scale));
    emit(line);
    return 0;
}

int krkr_send_action(KrkrInputAction action) {
    const char *name = action_name(action);
    SDL_Keycode key = SDLK_UNKNOWN;
    SDL_Keymod mod = KMOD_NONE;
    if (g_state == Uninit || !name || !key_for(action, &key, &mod)) {
        emit("error action rejected");
        return -1;
    }
    if (g_state == Running) {
        push_key(key, mod);
    }
    std::string line = "action ";
    line += name;
    emit(line);
    return 0;
}
