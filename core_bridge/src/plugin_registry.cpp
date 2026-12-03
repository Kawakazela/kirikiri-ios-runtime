#include "bridge_internal.h"

std::string krkr_plugin_describe(const std::string &strategy) {
    /* TODO: native_then_stub walks plugins_native/impl then stubs.
     * strict fails a plugin with no native implementation.
     * iOS cannot dlopen .tpm; registration stays static. */
    if (strategy == "native_then_stub" || strategy == "strict") {
        return strategy;
    }
    return "rejected";
}
