#include <graphoryta/graphoryta.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace graphoryta;

namespace {
double msSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

void benchUploadRing(Device& dev) {
    auto ring = dev.createUploadRing({.capacity = 4 * 1024 * 1024, .alignment = 256, .segmentCount = 4, .queue = QueueType::Graphics});
    if (!ring) throw std::runtime_error("createUploadRing failed: " + ring.error().message);
    std::vector<std::byte> payload(64, std::byte{0x5A});

    constexpr int kIters = 8000;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kIters; ++i) {
        auto alloc = (*ring)->allocate(64, 256);
        if (!alloc) {
            // Reset pending allocations once a segment fills so we measure pure CPU bump overhead.
            if (!(*ring)->discardPending()) throw std::runtime_error("discardPending failed");
            alloc = (*ring)->allocate(64, 256);
            if (!alloc) throw std::runtime_error("allocate failed after discard: " + alloc.error().message);
        }
    }
    const double elapsed = msSince(t0);
    (void)(*ring)->discardPending();
    std::cout << "BENCH upload_ring_8000_allocs_ms=" << std::fixed << std::setprecision(3) << elapsed << "\n";
}

void benchPools(Device& dev) {
    auto rpool = dev.createReadbackPool({64 * 1024 * 1024, 64, QueueType::Graphics});
    if (!rpool) throw std::runtime_error("createReadbackPool failed");
    auto tpool = dev.createTransientResourcePool({64 * 1024 * 1024, 64, QueueType::Graphics});
    if (!tpool) throw std::runtime_error("createTransientResourcePool failed");

    // Pre-populate 48 idle buffers of various sizes to exercise lookup + duplicate recycle checks.
    std::vector<BufferPtr> rbSeed;
    std::vector<BufferPtr> trSeed;
    for (std::uint32_t i = 0; i < 48; ++i) {
        auto b1 = (*rpool)->acquire(256u * (1u + (i % 16u)));
        if (!b1) throw std::runtime_error("rpool seed acquire failed");
        rbSeed.push_back(std::move(*b1));

        auto b2 = (*tpool)->acquireBuffer({256u * (1u + (i % 16u)), Memory::Device, false});
        if (!b2) throw std::runtime_error("tpool seed acquire failed");
        trSeed.push_back(std::move(*b2));
    }
    for (auto& b : rbSeed) {
        if (!(*rpool)->recycle(std::move(b), Fence{})) throw std::runtime_error("rpool seed recycle failed");
    }
    for (auto& b : trSeed) {
        if (!(*tpool)->recycle(std::move(b), Fence{})) throw std::runtime_error("tpool seed recycle failed");
    }

    constexpr int kCycles = 2000;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kCycles; ++i) {
        const std::uint64_t sz = 256u * (1u + static_cast<std::uint64_t>(i % 16));
        auto b = (*rpool)->acquire(sz);
        if (!b) throw std::runtime_error("rpool cycle acquire failed");
        if (!(*rpool)->recycle(std::move(*b), Fence{})) throw std::runtime_error("rpool cycle recycle failed");
    }
    const double rpoolMs = msSince(t0);

    const auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < kCycles; ++i) {
        const std::uint64_t sz = 256u * (1u + static_cast<std::uint64_t>(i % 16));
        auto b = (*tpool)->acquireBuffer({sz, Memory::Device, false});
        if (!b) throw std::runtime_error("tpool cycle acquire failed");
        if (!(*tpool)->recycle(std::move(*b), Fence{})) throw std::runtime_error("tpool cycle recycle failed");
    }
    const double tpoolMs = msSince(t1);

    auto rStats = (*rpool)->statistics();
    auto tStats = (*tpool)->statistics();
    if (!rStats || !tStats) throw std::runtime_error("pool statistics failed");
    std::cout << "BENCH readback_pool_2000_cycles_ms=" << std::fixed << std::setprecision(3) << rpoolMs
              << " hits=" << rStats->hits << " misses=" << rStats->misses << "\n";
    std::cout << "BENCH transient_pool_2000_cycles_ms=" << std::fixed << std::setprecision(3) << tpoolMs
              << " hits=" << tStats->hits << " misses=" << tStats->misses << "\n";
}

void benchPipelineAndVariantCaches(Device& dev) {
    constexpr const char* kVs = R"(
        float4 main(uint id : SV_VertexID) : SV_POSITION {
            float2 p[3] = { float2(-1, -1), float2(3, -1), float2(-1, 3) };
            return float4(p[id], 0, 1);
        }
    )";
    constexpr const char* kPs = R"(
        float4 main() : SV_TARGET { return float4(1, 0, 0, 1); }
    )";
    auto vs = compileHlsl(kVs, "main", ShaderStage::Vertex);
    auto ps = compileHlsl(kPs, "main", ShaderStage::Fragment);
    if (!vs || !ps) throw std::runtime_error("compileHlsl failed");

    // 16 distinct pipeline variants (differing in blend/rasterizer/stencil state)
    // Exceeds legacy 8-slot LRU cache, fits comfortably in v0.2.0 64-slot hash-indexed LRU.
    std::vector<GraphicsPipelineDesc> descs;
    descs.reserve(16);
    for (int i = 0; i < 16; ++i) {
        GraphicsPipelineDesc pd{*vs, *ps};
        pd.colorFormat = Format::RGBA8UNorm;
        pd.alphaBlend = (i & 1) != 0;
        pd.rasterizer.cullMode = (i & 2) ? CullMode::Back : CullMode::None;
        pd.rasterizer.frontFace = (i & 4) ? FrontFace::Clockwise : FrontFace::CounterClockwise;
        pd.rasterizer.depthBias = (i & 8) ? 1 : 0;
        descs.push_back(std::move(pd));
    }

    // Configure 64-slot hash-indexed LRU capacity (v0.2.0) to eliminate 8-slot thrashing.
    if (!dev.setGraphicsPipelineCacheCapacity(64)) {
        throw std::runtime_error("setGraphicsPipelineCacheCapacity(64) failed");
    }
    // Warmup
    for (const auto& d : descs) {
        auto r = dev.createCachedGraphicsPipeline(d);
        if (!r) throw std::runtime_error("warmup createCachedGraphicsPipeline failed: " + r.error().message);
    }

    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
    const auto t0 = std::chrono::steady_clock::now();
    for (int round = 0; round < 4; ++round) {
        for (const auto& d : descs) {
            auto r = dev.createCachedGraphicsPipeline(d);
            if (!r) throw std::runtime_error("createCachedGraphicsPipeline failed");
            if (r->hit) ++hits;
            else ++misses;
        }
    }
    const double psoMs = msSince(t0);
    std::cout << "BENCH device_pso_cache_64_lookups_ms=" << std::fixed << std::setprecision(3) << psoMs
              << " hits=" << hits << " misses=" << misses << "\n";

    // ShaderVariantCache: 128 variants, 10,000 lookups
    ShaderVariantCache variantCache;
    std::vector<ShaderVariantKey> keys;
    keys.reserve(128);
    for (int i = 0; i < 128; ++i) {
        ShaderVariantKey k{};
        k.name = "material_uber_" + std::to_string(i);
        k.defines = {{"USE_NORMAL_MAP", (i & 1) ? "1" : "0"}, {"LIGHT_COUNT", std::to_string(1 + (i % 8))}};
        k.sourceHash = ShaderVariantCache::hashSource(k.name);
        auto res = variantCache.getOrCompile(dev, k, descs[i % descs.size()]);
        if (!res) throw std::runtime_error("variantCache.getOrCompile failed");
        keys.push_back(std::move(k));
    }

    std::size_t foundCount = 0;
    const auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < 10000; ++i) {
        if (variantCache.find(keys[static_cast<std::size_t>(i) % keys.size()])) {
            ++foundCount;
        }
    }
    const double variantMs = msSince(t1);
    if (foundCount != 10000) throw std::runtime_error("variantCache.find missed expected entry");
    std::cout << "BENCH shader_variant_cache_10000_find_ms=" << std::fixed << std::setprecision(3) << variantMs
              << " variants=" << variantCache.size() << "\n";
}
} // namespace

int main() {
    try {
        // Use deterministic D3D12 WARP so CPU/pool/cache overhead is measured consistently without GPU throttling variance.
        auto dev = createDevice({Backend::D3D12, false, true});
        if (!dev) {
            std::cerr << "FAIL createDevice(WARP): " << dev.error().message << "\n";
            return 1;
        }
        std::cout << "VERSION=" << graphoryta::version << " ADAPTER=" << (*dev)->caps().adapterName << "\n";
        benchUploadRing(**dev);
        benchPools(**dev);
        benchPipelineAndVariantCaches(**dev);
        std::cout << "PASS Graphoryta optimization bench\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n";
        return 1;
    }
}
