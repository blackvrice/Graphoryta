#include <graphoryta/graphoryta.hpp>
#include <graphics/Graphics.hpp>

#include <iostream>
#include <type_traits>

static_assert(std::is_same_v<graphoryta::DeviceDesc, gfx::DeviceDesc>);
static_assert(std::is_same_v<graphoryta::ErrorCode, gfx::ErrorCode>);

int main() {
    if (graphoryta::version != gfx::version) return 1;
    if (graphoryta::buildFingerprint() != gfx::buildFingerprint()) return 1;
    std::cout << "PASS Graphoryta + GraphicsSDK dual-link consumer " << graphoryta::version << "\n";
    return 0;
}
