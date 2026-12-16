#include <graphoryta/graphoryta.hpp>

#include <iostream>
#include <string_view>

int main() {
    if (graphoryta::version != "0.2.0") return 1;
    if (graphoryta::buildFingerprint().size() != 64) return 1;

    graphoryta::BindingLayout layout{};
    layout.entries.push_back({
        graphoryta::BindingType::ConstantBuffer, 0, 1, 0, graphoryta::ShaderVisibility::All, true
    });
    if (!graphoryta::validateBindingLayout(layout)) return 1;

    if (graphoryta::backendCompiled(graphoryta::Backend::D3D12)) {
        auto dev = graphoryta::createDevice({graphoryta::Backend::D3D12, false, true});
        if (!dev) {
            std::cerr << "WARP createDevice failed: " << dev.error().message << "\n";
            return 1;
        }
        auto buf = (*dev)->createBuffer({1024, graphoryta::Memory::Device});
        if (!buf) return 1;
    }

    std::cout << "PASS Graphoryta pure consumer " << graphoryta::version
              << " fp=" << graphoryta::buildFingerprint().substr(0, 12) << "\n";
    return 0;
}
