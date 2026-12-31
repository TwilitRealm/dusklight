#include "assets.hpp"

#include "dusk/settings.h"

namespace dusk::tphd {
bool is_enabled() {
    auto& path = getSettings().backend.tphdContentPath.getValue();
    if (path.empty()) {
        return false;
    }
    return true;
}
}  // namespace dusk::tphd