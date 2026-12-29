// Graphoryta v0.4.0 단위 테스트: RenderStatsTracker 및 버전 검증
#include <graphoryta/Backend.hpp>
#include <graphoryta/RenderStats.hpp>
#include <iostream>

int main() {
    if (GRAPHORYTA_VERSION_MAJOR != 0 || GRAPHORYTA_VERSION_MINOR != 4 || GRAPHORYTA_VERSION_PATCH != 0) {
        std::cerr << "Version macro mismatch\n";
        return 1;
    }
    if (graphoryta::version != "0.4.0") {
        std::cerr << "Version string mismatch\n";
        return 1;
    }

    graphoryta::RenderStatsTracker tracker;
    tracker.recordRenderPass();
    tracker.recordPipelineBind();
    tracker.recordDraw(1200, 2); // 2400 triangles
    tracker.recordDispatch();
    tracker.recordUpload(4096);

    const auto& s = tracker.stats();
    if (s.drawCalls != 1 || s.triangles != 2400 || s.instances != 2 || s.dispatchCalls != 1 || s.uploadedBytes != 4096) {
        std::cerr << "Stats mismatch\n";
        return 1;
    }

    graphoryta::RenderBudget okBudget{10, 5000, 8192};
    graphoryta::RenderBudget tightBudget{10, 1000, 8192};
    if (!tracker.withinBudget(okBudget) || tracker.withinBudget(tightBudget)) {
        std::cerr << "Budget check failed\n";
        return 1;
    }

    if (tracker.formatSummary().find("tris=2400") == std::string::npos) {
        std::cerr << "Summary format mismatch\n";
        return 1;
    }

    std::cout << "PASS Graphoryta v0.4.0 RenderStats: " << tracker.formatSummary() << "\n";
    return 0;
}
