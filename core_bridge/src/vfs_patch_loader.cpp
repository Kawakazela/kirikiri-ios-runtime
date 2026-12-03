#include "bridge_internal.h"

std::string krkr_vfs_describe(const KrkrParsedProfile &profile) {
    /* TODO: mount entry_dir, then each enabled same-layer file in order.
     * patches_enabled false is safe mode: mount entry_dir only.
     * Do not search the read-only .app root. KAG3 looks beside
     * System.exePath; 0003 makes that path <entry_dir>/krkrsdl2. */
    if (!profile.patches_enabled) {
        return "none";
    }
    std::string plan;
    for (const auto &item : profile.order) {
        if (!item.enabled) {
            continue;
        }
        if (!plan.empty()) {
            plan += ",";
        }
        plan += item.name;
    }
    return plan.empty() ? "none" : plan;
}
