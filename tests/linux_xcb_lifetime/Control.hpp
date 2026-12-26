#pragma once
#include <cstdint>
namespace lifetimeprobe {
enum Operation : unsigned { Arm=1, Release=2, Blocked=3, Cleanup=4, FailFence=10, FailSubmit=11, FailSecondView=12, IdleEntered=20, PresentEntered=21 };
struct Snapshot {
    std::uint64_t views{}, destroyedViews{}, semaphores{}, destroyedSemaphores{}, fences{}, destroyedFences{};
    std::uint64_t submits{}, gates{}, blocked{}, released{}, cleaned{}, idleBoundaries{}, presentBoundaries{}, faults{}, orderErrors{};
    std::uint64_t idleFences{};  // Live fences whose last queue submission completed.
};
// The backend keeps at most 32 completed submission fences for reuse until device retirement
// (recycleFence in Vulkan.cpp). Any other live fence is a leak or still pending.
constexpr std::uint64_t maxIdleFences = 32;
inline bool fencesReclaimed(const Snapshot& s) {
    return s.fences == s.destroyedFences + s.idleFences && s.idleFences <= maxIdleFences;
}
using Control=int(*)(unsigned);
using Query=int(*)(Snapshot*,unsigned);
}
