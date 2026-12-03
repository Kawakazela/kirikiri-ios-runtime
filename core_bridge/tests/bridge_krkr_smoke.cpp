#include "krkr_runtime_api.h"

#include <cstdio>
#include <fstream>
#include <string>

namespace {

void on_log(const char *message, void *) {
    std::printf("log %s\n", message ? message : "");
    std::fflush(stdout);
}

}  // namespace

std::string json_escape(const std::string &text) {
    std::string out;
    for (const char ch : text) {
        if (ch == '\\' || ch == '"') {
            out.push_back('\\');
        }
        out.push_back(ch);
    }
    return out;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: bridge_krkr_smoke <entry_dir> <save_dir>\n");
        return 2;
    }
    const std::string entry = argv[1];
    const std::string save = argv[2];
    const bool patches = argc >= 4 && std::string(argv[3]) == "patches";
    const std::string profile = save + (patches ? "/bridge-smoke-patches.json" : "/bridge-smoke-profile.json");
    {
        std::ofstream output(profile, std::ios::binary | std::ios::trunc);
        output << "{\n"
               << "  \"engine_mode\": \"krkrsdl2\",\n"
               << "  \"entry_dir\": \"" << json_escape(entry) << "\",\n"
               << "  \"save_dir\": \"" << json_escape(save) << "\",\n"
               << "  \"display\": {\"orientation\": \"landscape\", \"content_scale\": 1.0, \"fullscreen\": false, \"scale_mode\": \"aspect_fit\"},\n"
               << "  \"patches\": {\"enabled\": " << (patches ? "true" : "false") << ", \"order\": ["
               << "{\"name\": \"patch.xp3\", \"enabled\": true},"
               << "{\"name\": \"patch.tjs\", \"enabled\": true},"
               << "{\"name\": \"xp3filter.tjs\", \"enabled\": false}]},\n"
               << "  \"fonts\": {\"fallback\": [\"Ume Gothic\"], \"encoding_hint\": \"utf8\"},\n"
               << "  \"plugins\": {\"strategy\": \"native_then_stub\", \"policy\": {}},\n"
               << "  \"touch_mapping\": []\n"
               << "}\n";
    }
    krkr_set_log_callback(on_log, nullptr);
    if (krkr_init_with_profile(profile.c_str()) != 0) {
        std::fprintf(stderr, "init failed\n");
        return 1;
    }
    if (krkr_start() != 0) {
        std::fprintf(stderr, "start failed\n");
        return 1;
    }
    for (int i = 0; i < 3; ++i) {
        if (krkr_step_frame(0.016) != 0) {
            std::fprintf(stderr, "step failed\n");
            krkr_stop();
            return 1;
        }
    }
    if (krkr_send_action(KRKR_ACTION_ADVANCE) != 0 || krkr_resize_viewport(1280, 720, 1.0f) != 0) {
        std::fprintf(stderr, "input failed\n");
        krkr_stop();
        return 1;
    }
    if (krkr_stop() != 0) {
        std::fprintf(stderr, "stop failed\n");
        return 1;
    }
    std::printf("bridge_krkr_smoke ok\n");
    return 0;
}
