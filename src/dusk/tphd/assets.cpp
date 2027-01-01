#include "assets.hpp"

#include "dusk/settings.h"

#include <filesystem>

namespace dusk::tphd {
bool is_enabled() {
    auto& path = getSettings().backend.tphdContentPath.getValue();
    if (path.empty()) {
        return false;
    }
    return true;
}

std::vector<AssetOverlay> get_asset_overlays() {
    auto& path = getSettings().backend.tphdContentPath.getValue();

    std::vector<AssetOverlay> files {};
    for (const auto& it : std::filesystem::recursive_directory_iterator{path}) {
        if (!it.is_regular_file()) {
            continue;
        }

        const auto assetPath = it.path().generic_string();
        if (assetPath.empty()) {
            continue;
        }

        auto relativePath = std::filesystem::relative(it.path(), path).generic_string();
        if (relativePath.empty()) {
            continue;
        }

        if (!relativePath.starts_with('/')) {
            relativePath.insert(0, "/");
        }

        // for testing. TODO: title screen crashing
        if (relativePath.contains("res/Stage/F_SP102")
            || relativePath.contains("res/Layout/main2D")
            || relativePath.contains("res/FieldMap/Field0")
        ) {
            continue;
        }

        const auto size = it.file_size();
        files.emplace_back(AssetOverlay{
            .discPath = std::move(relativePath),
            .assetPath = assetPath,
            .size = static_cast<size_t>(size),
        });
    }

    return files;
}
}  // namespace dusk::tphd