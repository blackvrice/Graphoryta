# Changelog

All notable changes to **Graphoryta** (formerly **GraphicsSDK**) are documented in this file.

## [0.3.0] - 2026-12-16 — Parallel Graphics & RenderGraph

### Added
- `RenderGraph::executeParallel(Device&, std::uint32_t maxWorkers, TransientResourcePool*)` with Wave-based dependency/resource-disjoint batch scheduling, `CommandPool::bindRecordingThread()` multi-threaded recording, automatic sequential fallback for single-batch graphs, and `RGExecuteStats` timing/worker metrics.
- `RGCompileStats::compileMilliseconds` compile-time measurement.
- `tests/GraphorytaParallelRenderGraphTests.cpp` verifying single-batch fallback, 4-batch cross-queue chain serialization, and 4-batch disjoint fan-out parallel recording across D3D12, D3D12 Validation, WARP, and Vulkan.
- `docs/THREADING.md` and `docs/performance/BENCHMARK_RESULTS.md`.

### Improved
- `RenderGraph::compile()` sorts per-pass `declaredResources` so `PassResourceResolver::lookup()` uses `std::ranges::binary_search` instead of linear scans.

## [0.2.0] - 2026-12-16 — GPU Resource & Shader Optimization

### Added
- `Device::setGraphicsPipelineCacheCapacity(std::size_t)` (1..256 entries, preserving default 8-entry legacy LRU contract).
- `tests/GraphorytaOptimizationBenchTests.cpp` before/after CPU overhead benchmark suite.

### Improved
- `UploadRing::allocate()`: active-segment fast-path avoiding per-allocation GPU fence polling (`6.501 ms` → `0.180 ms`, **36.1x** on 8,000 allocations).
- `ReadbackPool` and `TransientResourcePool`: `unordered_set` O(1) duplicate-recycle checks, skipped fence queries when `inFlight` is empty, and periodic `leased` sweeps (**2.21x** / **2.80x** faster on 2,000 cycles).
- `Device::createCachedGraphicsPipeline()`: 64-bit FNV-1a descriptor hash pre-filtering and configurable LRU capacity (**17.2x** faster, 0% → 100% hit rate on 16 variants).
- `ShaderVariantCache`: normalized key FNV-1a hash index + pre-sorted `defines` fast-path (**1.38x** faster on 10,000 lookups across 128 variants).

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
