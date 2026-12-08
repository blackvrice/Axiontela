#pragma once
// 할당 추적 메모리 자원 (Memory 모듈). std::pmr::memory_resource 를 감싸 바이트 · 횟수 · 최대치를 센다.
// 누수 검사와 모듈별 메모리 예산에 쓴다.
//
//   axiontela::TrackingResource tracking;                       // upstream = 기본 자원
//   std::pmr::vector<int> v(&tracking);
//   v.resize(1000);
//   auto s = tracking.stats();   // s.bytesInUse, s.peakBytes, s.allocations, s.deallocations
//
// 스레드 안전: 통계는 atomic — 여러 스레드가 같이 써도 된다 (upstream 이 스레드 안전하면).

#include <atomic>
#include <memory_resource>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct AllocationStats {
    usize bytesInUse = 0;
    usize peakBytes = 0;
    u64 allocations = 0;
    u64 deallocations = 0;
};

class TrackingResource final : public std::pmr::memory_resource {
public:
    explicit TrackingResource(std::pmr::memory_resource* upstream = std::pmr::get_default_resource()) noexcept
        : m_upstream(upstream) {}

    [[nodiscard]] AllocationStats stats() const noexcept;
    [[nodiscard]] std::pmr::memory_resource* upstream() const noexcept { return m_upstream; }

private:
    void* do_allocate(usize bytes, usize alignment) override;
    void do_deallocate(void* p, usize bytes, usize alignment) override;
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override { return this == &other; }

    std::pmr::memory_resource* m_upstream;
    std::atomic<usize> m_inUse{0};
    std::atomic<usize> m_peak{0};
    std::atomic<u64> m_allocations{0};
    std::atomic<u64> m_deallocations{0};
};

} // namespace axiontela
