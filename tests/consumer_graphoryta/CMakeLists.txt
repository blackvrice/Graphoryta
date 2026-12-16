cmake_minimum_required(VERSION 3.25)
project(GraphorytaConsumer LANGUAGES CXX)

find_package(Graphoryta CONFIG REQUIRED)
find_package(GraphicsSDK CONFIG REQUIRED)

# 1. Pure Graphoryta consumer (canonical namespace & header, legacy namespace disabled)
add_executable(graphoryta_consumer main.cpp)
target_link_libraries(graphoryta_consumer PRIVATE Graphoryta::Core)
target_compile_definitions(graphoryta_consumer PRIVATE GRAPHORYTA_DISABLE_LEGACY_GFX_NAMESPACE)
target_compile_features(graphoryta_consumer PRIVATE cxx_std_23)

# 2. Dual-link consumer: links BOTH Graphoryta::Core and GraphicsSDK::Core
# Verifies zero duplicate archive linking and exact namespace alias equivalence.
add_executable(graphoryta_dual_link_consumer dual_link.cpp)
target_link_libraries(graphoryta_dual_link_consumer PRIVATE Graphoryta::Core GraphicsSDK::Core)
target_compile_features(graphoryta_dual_link_consumer PRIVATE cxx_std_23)
