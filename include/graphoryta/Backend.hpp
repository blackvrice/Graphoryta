#pragma once
#include "Types.hpp"
#include <string_view>
#include <vector>

#define GRAPHORYTA_VERSION_MAJOR 0
#define GRAPHORYTA_VERSION_MINOR 2
#define GRAPHORYTA_VERSION_PATCH 0
#define GRAPHORYTA_ABI_VERSION 2
#define GRAPHORYTA_API_FREEZE_STAGE "0.2.0-gpu-optimization"

// Legacy GraphicsSDK version macros.
#define GFX_VERSION_MAJOR GRAPHORYTA_VERSION_MAJOR
#define GFX_VERSION_MINOR GRAPHORYTA_VERSION_MINOR
#define GFX_VERSION_PATCH GRAPHORYTA_VERSION_PATCH
#define GFX_API_FREEZE_STAGE GRAPHORYTA_API_FREEZE_STAGE

namespace graphoryta {
[[nodiscard]] bool backendCompiled(Backend) noexcept;
[[nodiscard]] std::string_view buildFingerprint() noexcept;
// Fresh candidate metadata; device creation separately checks required feature support.
// D3D12: hardware in high-performance preference order, then WARP when available.
[[nodiscard]] Result<std::vector<AdapterInfo>> enumerateAdapters(Backend backend = Backend::D3D12);
inline constexpr std::string_view version = "0.2.0";
}
