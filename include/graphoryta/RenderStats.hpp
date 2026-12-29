#pragma once
// Graphoryta v0.4.0: 프레임 렌더링 통계 및 예산 검증 유틸리티 (헤더 전용, 무의존).

#include <cstdint>
#include <string>
#include <sstream>

namespace graphoryta {

/// 단일 프레임의 렌더링 작업 통계.
struct RenderFrameStats {
    std::uint32_t drawCalls = 0;
    std::uint32_t dispatchCalls = 0;
    std::uint32_t renderPasses = 0;
    std::uint32_t pipelineBinds = 0;
    std::uint64_t triangles = 0;
    std::uint64_t instances = 0;
    std::uint64_t uploadedBytes = 0;
};

/// 프레임 렌더링 예산 상한 (0이면 무제한).
struct RenderBudget {
    std::uint32_t maxDrawCalls = 0;
    std::uint64_t maxTriangles = 0;
    std::uint64_t maxUploadedBytes = 0;
};

/// 프레임 단위 드로우콜·삼각형·업로드 통계를 누적하고 예산 초과 여부를 검사하는 추적기.
class RenderStatsTracker {
public:
    void reset() noexcept { m_stats = {}; }

    void recordDraw(std::uint64_t triangleCount, std::uint64_t instanceCount = 1) noexcept {
        ++m_stats.drawCalls;
        m_stats.triangles += triangleCount * (instanceCount == 0 ? 1 : instanceCount);
        m_stats.instances += instanceCount;
    }

    void recordDispatch() noexcept { ++m_stats.dispatchCalls; }
    void recordRenderPass() noexcept { ++m_stats.renderPasses; }
    void recordPipelineBind() noexcept { ++m_stats.pipelineBinds; }
    void recordUpload(std::uint64_t bytes) noexcept { m_stats.uploadedBytes += bytes; }

    [[nodiscard]] const RenderFrameStats& stats() const noexcept { return m_stats; }

    /// 주어진 예산(0 항목은 무시)을 모두 만족하면 true.
    [[nodiscard]] bool withinBudget(const RenderBudget& budget) const noexcept {
        if (budget.maxDrawCalls > 0 && m_stats.drawCalls > budget.maxDrawCalls) return false;
        if (budget.maxTriangles > 0 && m_stats.triangles > budget.maxTriangles) return false;
        if (budget.maxUploadedBytes > 0 && m_stats.uploadedBytes > budget.maxUploadedBytes) return false;
        return true;
    }

    /// 한 줄 요약 문자열을 생성한다.
    [[nodiscard]] std::string formatSummary() const {
        std::ostringstream oss;
        oss << "draws=" << m_stats.drawCalls
            << " dispatches=" << m_stats.dispatchCalls
            << " passes=" << m_stats.renderPasses
            << " binds=" << m_stats.pipelineBinds
            << " tris=" << m_stats.triangles
            << " upload=" << m_stats.uploadedBytes << "B";
        return oss.str();
    }

private:
    RenderFrameStats m_stats{};
};

} // namespace graphoryta
