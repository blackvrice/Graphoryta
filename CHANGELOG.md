# Changelog

All notable changes to **Graphoryta** (formerly **GraphicsSDK**) are documented in this file.

## [0.1.0] - 2026-12-16 — Foundation & Migration

### Changed
- Renamed GitHub repository from `blackvrice/GraphicsSDK` to `blackvrice/Graphoryta` preserving full commit history, branches, tags, releases, and settings.
- Migrated CMake project, library, target, and package from `GraphicsSDK` / `GraphicsSDKCore` / `GraphicsSDK::Core` to `Graphoryta` / `GraphorytaCore` / `Graphoryta::Core`.
- Migrated primary C++ namespace from `namespace gfx` to `namespace graphoryta` and primary public headers from `include/graphics/` to `include/graphoryta/` with canonical umbrella header `<graphoryta/graphoryta.hpp>`.
- Migrated CMake options and internal compile macros from `GFX_*` to `GRAPHORYTA_*` with explicit conflict detection when legacy and new options disagree.
- Updated Windows combined binary packager (`tools/windows_combined_package.py`) and CI (`build.yml`) for `Graphoryta` packages while preserving all historical verification replays.

### Added
- Single-point legacy compatibility layer: `namespace gfx = graphoryta;` in `include/graphoryta/Types.hpp` (opt-out via `GRAPHORYTA_DISABLE_LEGACY_GFX_NAMESPACE`), minimal forwarding headers in `include/graphics/*.hpp`, and `GraphicsSDKConfig.cmake` delegating to `Graphoryta::Core` without duplicate archive linking.
- `GRAPHORYTA_ABI_VERSION` macro and `cmake/GraphorytaDependency.cmake`.
- Compatibility and consumer regression tests (`tests/GraphorytaCompatTests.cpp`, `tests/consumer_graphoryta/`).
- Migration, ABI, Axiontela integration analysis, source map, and version roadmap docs (`docs/RENAMING_MIGRATION.md`, `docs/ABI_POLICY.md`, `docs/CORE_INTEGRATION.md`, `docs/SOURCE_MAP.md`, `docs/VERSION_ROADMAP.md`).

### Preserved
- Pipeline cache format and `GFXPC001` magic value, shader binary formats, Metal shader entry names, native interop contracts, historical benchmark reports, and `docs/ROADMAP_TASKS.json` task history.

## [0.0.1] - Historical Baseline (GraphicsSDK)
- Independent C++23 graphics SDK baseline with Windows D3D12, Windows/Linux Vulkan, and macOS Metal backends, Phase 1–3 Windows verification, Phase 8–12 Windows D3D12/Vulkan extensions, and 6-profile release candidates.
