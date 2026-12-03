#include "bridge_internal.h"

std::string krkr_vfs_describe(const KrkrParsedProfile &profile) {
    /* TODO: mount entry_dir, then each enabled same-layer file in order.
     * patches_enabled false is safe mode: mount entry_dir only.
     * Do not search the read-only .app root. KAG3 still looks beside
     * System.exePath; that redirect is a later ExePath() patch. */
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
