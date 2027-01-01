#ifndef DUSKLIGHT_TPHD_ASSETS_HPP
#define DUSKLIGHT_TPHD_ASSETS_HPP

#include "aurora/dvd.h"
#include <string>
#include <vector>

namespace dusk::tphd {
struct AssetOverlay {
    std::string discPath;
    std::string assetPath;
    size_t size = 0;
};

bool is_enabled();
std::vector<AssetOverlay> get_asset_overlays();
}

#endif  // DUSKLIGHT_TPHD_ASSETS_HPP