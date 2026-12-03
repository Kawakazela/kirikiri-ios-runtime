#ifndef KRKR_BRIDGE_INTERNAL_H
#define KRKR_BRIDGE_INTERNAL_H

#include <string>
#include <vector>

struct KrkrPatchItem {
    std::string name;
    bool enabled;
};

struct KrkrParsedProfile {
    std::string entry_dir;
    std::string save_dir;
    bool patches_enabled;
    std::vector<KrkrPatchItem> order;
    std::string encoding_hint;
    std::string scale_mode;
    std::string plugin_strategy;
    std::string error;
};

bool krkr_parse_profile(const std::string &json, KrkrParsedProfile *out);
std::string krkr_vfs_describe(const KrkrParsedProfile &profile);
std::string krkr_font_describe(const std::string &encoding_hint);
std::string krkr_plugin_describe(const std::string &strategy);

#endif
