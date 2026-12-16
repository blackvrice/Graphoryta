#include <graphoryta/graphoryta.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace graphoryta;

namespace {
template <class T>
T take(Result<T> r, const std::string& what) {
    if (!r) throw std::runtime_error(what + ": " + r.error().message);
    return std::move(*r);
}

void take(Result<void> r, const std::string& what) {
    if (!r) throw std::runtime_error(what + ": " + r.error().message);
}

void runBackend(Backend backend, bool validation, bool warp) {
    auto dev = createDevice({backend, validation, warp});
    if (!dev) {
        if (dev.error().code == ErrorCode::Unsupported) {
            std::cout << "SKIP unsupported backend\n";
            return;
        }
        throw std::runtime_error("createDevice failed: " + dev.error().message);
    }

    constexpr std::uint64_t kBytes = 4096;
    std::vector<std::byte> srcData(kBytes);
    for (std::size_t i = 0; i < kBytes; ++i) {
        srcData[i] = static_cast<std::byte>((i * 37u + 13u) & 0xFFu);
    }

    auto upload = take((*dev)->createBuffer({kBytes, Memory::Upload}), "create upload");
    take(upload->write(0, srcData), "write upload");
    auto readbackSeq = take((*dev)->createBuffer({kBytes, Memory::Readback}), "create readbackSeq");
    auto readbackPar = take((*dev)->createBuffer({kBytes, Memory::Readback}), "create readbackPar");

    auto pool = take((*dev)->createTransientResourcePool({16 * 1024 * 1024, 32, QueueType::Graphics}), "create pool");

    // 1. Single-batch small graph must automatically fall back to sequential (no thread spawn overhead).
    {
        RenderGraph smallGraph;
        auto hUp = take(smallGraph.importBuffer("up", upload), "import up");
        auto hRb = take(smallGraph.importBuffer("rb", readbackSeq), "import rb");
        take(smallGraph.addPass({
            "SingleCopy",
            QueueType::Graphics,
            true,
            {{hUp, ResourceState::CopySource}},
            {{hRb, ResourceState::CopyDestination}},
            {},
            [=](CommandList& cmd, const RenderGraphResources& res) -> Result<void> {
                auto u = res.buffer(hUp);
                auto r = res.buffer(hRb);
                if (!u || !r) return std::unexpected(Error{ErrorCode::InvalidState, "missing buffer"});
                return cmd.copyBuffer(*u, *r, kBytes);
            }
        }), "add single pass");
        auto cStats = take(smallGraph.compile(), "compile small");
        if (cStats.compileMilliseconds < 0.0 || cStats.queueBatches != 1u) {
            throw std::runtime_error("unexpected small graph compile stats");
        }
        auto eStats = take(smallGraph.executeParallel(**dev, 4u, pool.get()), "executeParallel small");
        if (eStats.parallelRecordingUsed || eStats.workerThreadsUsed != 1u) {
            throw std::runtime_error("small single-batch graph must auto-fallback to sequential");
        }
    }

    // 2. Dependent cross-queue chain (Copy -> Graphics -> Copy -> Graphics) verifying wave serialization & readback parity.
    auto buildChainGraph = [&](const BufferPtr& dstReadback) {
        RenderGraph rg;
        auto hUp = take(rg.importBuffer("upload", upload), "import upload");
        auto hT0 = take(rg.createBuffer("t0", {kBytes, Memory::Device}), "create t0");
        auto hT1 = take(rg.createBuffer("t1", {kBytes, Memory::Device}), "create t1");
        auto hT2 = take(rg.createBuffer("t2", {kBytes, Memory::Device}), "create t2");
        auto hRb = take(rg.importBuffer("readback", dstReadback), "import readback");

        auto copyPass = [&](std::string name, QueueType q, RGResourceHandle src, RGResourceHandle dst) {
            take(rg.addPass({
                std::move(name),
                q,
                false,
                {{src, ResourceState::CopySource}},
                {{dst, ResourceState::CopyDestination}},
                {},
                [=](CommandList& cmd, const RenderGraphResources& res) -> Result<void> {
                    auto s = res.buffer(src);
                    auto d = res.buffer(dst);
                    if (!s || !d) return std::unexpected(Error{ErrorCode::InvalidState, "missing buffer"});
                    return cmd.copyBuffer(*s, *d, kBytes);
                }
            }), "add chain pass");
        };

        copyPass("Batch0_Copy", QueueType::Copy, hUp, hT0);
        copyPass("Batch1_Graphics", QueueType::Graphics, hT0, hT1);
        copyPass("Batch2_Copy", QueueType::Copy, hT1, hT2);
        copyPass("Batch3_Graphics", QueueType::Graphics, hT2, hRb);
        return rg;
    };

    RenderGraph rgChain = buildChainGraph(readbackSeq);
    auto cChain = take(rgChain.compile(), "compile chain");
    if (cChain.queueBatches != 4u || cChain.crossQueueSyncs < 3u) {
        throw std::runtime_error("expected 4 alternating queue batches with cross-queue syncs");
    }
    (void)take(rgChain.executeParallel(**dev, 4u, pool.get()), "executeParallel chain");
    if (take(readbackSeq->read(0, kBytes), "read chain") != srcData) {
        throw std::runtime_error("chain GPU readback mismatch");
    }

    // 3. Disjoint 4-batch fan-out graph (4 independent upload->readback streams on alternating queues)
    // All 4 batches share no resources/dependencies -> scheduled in Wave 0 -> true multi-threaded recording.
    std::array<BufferPtr, 4> fanUploads;
    std::array<BufferPtr, 4> fanReadbacksSeq;
    std::array<BufferPtr, 4> fanReadbacksPar;
    std::array<std::vector<std::byte>, 4> fanExpected;
    for (std::size_t i = 0; i < 4; ++i) {
        fanExpected[i].resize(kBytes);
        for (std::size_t j = 0; j < kBytes; ++j) {
            fanExpected[i][j] = static_cast<std::byte>(((i + 1u) * 53u + j * 17u) & 0xFFu);
        }
        fanUploads[i] = take((*dev)->createBuffer({kBytes, Memory::Upload}), "create fan upload");
        take(fanUploads[i]->write(0, fanExpected[i]), "write fan upload");
        fanReadbacksSeq[i] = take((*dev)->createBuffer({kBytes, Memory::Readback}), "create fan rb seq");
        fanReadbacksPar[i] = take((*dev)->createBuffer({kBytes, Memory::Readback}), "create fan rb par");
    }

    auto buildFanOutGraph = [&](const std::array<BufferPtr, 4>& dsts) {
        RenderGraph rg;
        const std::array<QueueType, 4> queues = {
            QueueType::Copy, QueueType::Graphics, QueueType::Copy, QueueType::Graphics
        };
        for (std::size_t i = 0; i < 4; ++i) {
            auto hSrc = take(rg.importBuffer("fan_up_" + std::to_string(i), fanUploads[i]), "import fan up");
            auto hDst = take(rg.importBuffer("fan_rb_" + std::to_string(i), dsts[i]), "import fan rb");
            take(rg.addPass({
                "FanBatch_" + std::to_string(i),
                queues[i],
                true,
                {{hSrc, ResourceState::CopySource}},
                {{hDst, ResourceState::CopyDestination}},
                {},
                [=](CommandList& cmd, const RenderGraphResources& res) -> Result<void> {
                    auto s = res.buffer(hSrc);
                    auto d = res.buffer(hDst);
                    if (!s || !d) return std::unexpected(Error{ErrorCode::InvalidState, "missing fan buffer"});
                    return cmd.copyBuffer(*s, *d, kBytes);
                }
            }), "add fan pass");
        }
        return rg;
    };

    RenderGraph rgSeq = buildFanOutGraph(fanReadbacksSeq);
    auto cSeq = take(rgSeq.compile(), "compile fan seq");
    auto eSeq = take(rgSeq.executeParallel(**dev, 1u, pool.get()), "executeParallel fan workers=1");
    if (eSeq.parallelRecordingUsed || eSeq.workerThreadsUsed != 1u || eSeq.batchesRecorded != 4u) {
        throw std::runtime_error("unexpected sequential executeParallel stats");
    }

    RenderGraph rgPar = buildFanOutGraph(fanReadbacksPar);
    auto cPar = take(rgPar.compile(), "compile fan par");
    auto ePar = take(rgPar.executeParallel(**dev, 4u, pool.get()), "executeParallel fan workers=4");
    if (!ePar.parallelRecordingUsed || ePar.workerThreadsUsed < 2u || ePar.batchesRecorded != 4u) {
        throw std::runtime_error("expected parallel recording with >= 2 workers on disjoint 4-batch wave");
    }

    for (std::size_t i = 0; i < 4; ++i) {
        if (take(fanReadbacksSeq[i]->read(0, kBytes), "read fan seq") != fanExpected[i] ||
            take(fanReadbacksPar[i]->read(0, kBytes), "read fan par") != fanExpected[i]) {
            throw std::runtime_error("fan-out GPU readback mismatch at stream " + std::to_string(i));
        }
    }

    // Re-execute parallel graph a second time to verify CommandPool thread-affinity restoration & reuse.
    auto ePar2 = take(rgPar.executeParallel(**dev, 2u, pool.get()), "executeParallel repeat workers=2");
    if (!ePar2.parallelRecordingUsed || ePar2.workerThreadsUsed != 2u) {
        throw std::runtime_error("expected 2 workers on repeat parallel execution");
    }

    std::cout << "PASS parallel RenderGraph adapter=" << (*dev)->caps().adapterName
              << " compile_ms=" << std::fixed << std::setprecision(3) << cPar.compileMilliseconds
              << " seq_rec_ms=" << eSeq.recordingMilliseconds
              << " par4_rec_ms=" << ePar.recordingMilliseconds
              << " workers=" << ePar.workerThreadsUsed
              << " bytes_verified=" << (kBytes * 5u) << "\n";
}
} // namespace

int main(int argc, char** argv) {
    try {
        Backend backend = Backend::D3D12;
        bool validation = false;
        bool warp = false;
        for (int i = 1; i < argc; ++i) {
            const std::string_view arg = argv[i];
            if (arg == "--vulkan") backend = Backend::Vulkan;
            else if (arg == "--d3d12") backend = Backend::D3D12;
            else if (arg == "--validation") validation = true;
            else if (arg == "--warp") warp = true;
        }
        runBackend(backend, validation, warp);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n";
        return 1;
    }
}
