#include "krkr_runtime_api.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace {

std::vector<std::string> g_lines;
int g_failures = 0;

void on_log(const char *message, void *) {
    g_lines.push_back(message ? message : "");
}

void expect(bool ok, const char *what) {
    std::printf("%s %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) {
        ++g_failures;
    }
}

bool contains(const std::string &text, const char *needle) {
    return text.find(needle) != std::string::npos;
}

bool lines_contain(const char *needle) {
    for (const auto &line : g_lines) {
        if (contains(line, needle)) {
            return true;
        }
    }
    return false;
}

std::string read_text(const char *path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

void write_text(const char *path, const char *text) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output << text;
}

const char *kSafe = R"({
  "engine_mode": "krkrsdl2",
  "entry_dir": "Games/demo",
  "save_dir": "Saves/demo",
  "display": {"orientation": "landscape", "content_scale": 1.0, "fullscreen": true, "scale_mode": "aspect_fit"},
  "patches": {
    "enabled": false,
    "order": [
      {"name": "patch.xp3", "enabled": true},
      {"name": "patch.tjs", "enabled": true},
      {"name": "xp3filter.tjs", "enabled": false}
    ]
  },
  "fonts": {"fallback": ["Ume Gothic"], "encoding_hint": "utf8"},
  "plugins": {"strategy": "native_then_stub", "policy": {}},
  "touch_mapping": []
})";

const char *kPatched = R"({
  "engine_mode": "krkrsdl2",
  "entry_dir": "Games/demo",
  "save_dir": "Saves/demo",
  "display": {"orientation": "landscape", "content_scale": 1.0, "fullscreen": true, "scale_mode": "integer"},
  "patches": {
    "enabled": true,
    "order": [
      {"name": "patch.xp3", "enabled": true},
      {"name": "patch.tjs", "enabled": true},
      {"name": "xp3filter.tjs", "enabled": false}
    ]
  },
  "fonts": {"fallback": ["Ume Gothic"], "encoding_hint": "gb18030"},
  "plugins": {"strategy": "strict", "policy": {}},
  "touch_mapping": []
})";

const char *kBad = R"({
  "engine_mode": "krkrsdl2",
  "entry_dir": "Games/demo",
  "save_dir": "Saves/demo",
  "display": {"orientation": "landscape", "content_scale": 1.0, "fullscreen": true, "scale_mode": "aspect_fit"},
  "patches": {"enabled": true, "order": []},
  "fonts": {"fallback": ["Ume Gothic"], "encoding_hint": "latin1"},
  "plugins": {"strategy": "native_then_stub", "policy": {}},
  "touch_mapping": []
})";

}  // namespace

extern "C" void smoke_on_log(const char *message, void *) {
    on_log(message, nullptr);
}

int main() {
    const char *profile = "bridge-smoke-profile.json";
    const char *log_path = "krkr_console.log";
    std::remove(profile);
    std::remove(log_path);
    krkr_set_log_callback(smoke_on_log, nullptr);

    expect(krkr_step_frame(0.5) == -1, "step before init fails");
    expect(krkr_init_with_profile("missing-profile.json") == -1, "missing profile fails");

    write_text(profile, kSafe);
    g_lines.clear();
    expect(krkr_init_with_profile(profile) == 0, "safe init");
    const std::string safe_log = read_text(log_path);
    expect(contains(safe_log, "patches_enabled=0"), "safe mode flag");
    expect(contains(safe_log, "patch_plan=none"), "safe mode ignores enabled order entries");
    expect(!contains(safe_log, "patch.xp3"), "safe mode does not name patch.xp3");
    expect(contains(safe_log, "encoding_hint=utf8"), "encoding hint");
    expect(contains(safe_log, "scale_mode=aspect_fit"), "scale mode");
    expect(contains(safe_log, "plugin_strategy=native_then_stub"), "plugin strategy");
    expect(lines_contain("patch_plan=none"), "callback sees safe plan");

    expect(krkr_resize_viewport(800, 600, 2.0f) == 0, "resize");
    expect(krkr_send_action(KRKR_ACTION_ADVANCE) == 0, "advance");
    expect(krkr_start() == 0, "start");
    expect(krkr_step_frame(0.5) == 0, "step");
    expect(krkr_pause() == 0, "pause");
    expect(krkr_step_frame(0.5) == -1, "step while paused fails");
    expect(krkr_resume() == 0, "resume");
    expect(krkr_stop() == 0, "stop");
    expect(krkr_step_frame(0.5) == -1, "step after stop fails");
    expect(lines_contain("viewport width=800 height=600 scale=2.000"), "viewport log");
    expect(lines_contain("action advance"), "action log");
    expect(lines_contain("step delta=0.500000"), "step log");
    expect(lines_contain("state paused"), "pause log");

    write_text(profile, kPatched);
    g_lines.clear();
    expect(krkr_init_with_profile(profile) == 0, "patched init");
    const std::string patched_log = read_text(log_path);
    expect(contains(patched_log, "patches_enabled=1"), "patches enabled");
    expect(contains(patched_log, "patch_plan=patch.xp3,patch.tjs"), "patch order");
    expect(!contains(patched_log, "xp3filter.tjs"), "disabled patch stays out");
    expect(contains(patched_log, "encoding_hint=gb18030"), "gb18030 hint");
    expect(contains(patched_log, "plugin_strategy=strict"), "strict strategy");

    write_text(profile, kBad);
    expect(krkr_init_with_profile(profile) == -1, "bad encoding fails");

    std::remove(profile);
    std::remove(log_path);
    if (g_failures == 0) {
        std::printf("bridge_smoke_test ok\n");
        return 0;
    }
    std::printf("bridge_smoke_test failures=%d\n", g_failures);
    return 1;
}
