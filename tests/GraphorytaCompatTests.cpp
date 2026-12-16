#include <graphoryta/graphoryta.hpp>
#include <graphics/Graphics.hpp>

#include <iostream>
#include <stdexcept>
#include <string_view>
#include <type_traits>

int main() {
    try {
        // 1. Canonical Graphoryta version/ABI macros and legacy GFX_* aliases.
        static_assert(GRAPHORYTA_VERSION_MAJOR == 0);
        static_assert(GRAPHORYTA_VERSION_MINOR == 3);
        static_assert(GRAPHORYTA_VERSION_PATCH == 1);
        static_assert(GRAPHORYTA_ABI_VERSION == 3);
        static_assert(GFX_VERSION_MAJOR == GRAPHORYTA_VERSION_MAJOR);
        static_assert(GFX_VERSION_MINOR == GRAPHORYTA_VERSION_MINOR);
        static_assert(GFX_VERSION_PATCH == GRAPHORYTA_VERSION_PATCH);

        if (graphoryta::version != "0.3.1") {
            throw std::runtime_error("graphoryta::version mismatch");
        }
        if (gfx::version != graphoryta::version) {
            throw std::runtime_error("legacy gfx::version mismatch");
        }
        if (std::string_view(GRAPHORYTA_API_FREEZE_STAGE) != std::string_view(GFX_API_FREEZE_STAGE)) {
            throw std::runtime_error("legacy GFX_API_FREEZE_STAGE mismatch");
        }

        // 2. Namespace identity: gfx must be an exact alias of graphoryta.
        static_assert(std::is_same_v<graphoryta::DeviceDesc, gfx::DeviceDesc>);
        static_assert(std::is_same_v<graphoryta::BufferDesc, gfx::BufferDesc>);
        static_assert(std::is_same_v<graphoryta::TextureDesc, gfx::TextureDesc>);
        static_assert(std::is_same_v<graphoryta::ErrorCode, gfx::ErrorCode>);
        static_assert(std::is_same_v<graphoryta::Result<int>, gfx::Result<int>>);
        static_assert(std::is_same_v<graphoryta::Backend, gfx::Backend>);

        // 3. Build fingerprint and backendCompiled parity across namespaces.
        if (graphoryta::buildFingerprint().size() != 64) {
            throw std::runtime_error("buildFingerprint must be 64 hex chars");
        }
        if (graphoryta::buildFingerprint() != gfx::buildFingerprint()) {
            throw std::runtime_error("buildFingerprint mismatch across namespaces");
        }
        for (auto backend : {graphoryta::Backend::D3D12, graphoryta::Backend::Vulkan, graphoryta::Backend::Metal}) {
            if (graphoryta::backendCompiled(backend) != gfx::backendCompiled(backend)) {
                throw std::runtime_error("backendCompiled mismatch across namespaces");
            }
        }

        // 4. Core validation functions work identically via graphoryta:: and gfx::.
        graphoryta::BindingLayout layout{};
        layout.entries.push_back({
            graphoryta::BindingType::ConstantBuffer, 0, 1, 0, graphoryta::ShaderVisibility::All, true
        });
        if (!graphoryta::validateBindingLayout(layout) || !gfx::validateBindingLayout(layout)) {
            throw std::runtime_error("validateBindingLayout failed");
        }

        std::cout << "PASS Graphoryta compatibility contracts (" << graphoryta::version << ")\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL Graphoryta compatibility contracts: " << e.what() << "\n";
        return 1;
    }
}
