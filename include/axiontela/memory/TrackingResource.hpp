#pragma once
// 할당 추적 · 태깅 · 예산 메모리 자원 (Memory 모듈).
// std::pmr::memory_resource 를 감싸 바이트 · 횟수 · 최대치 · 태그별 통계 · 메모리 예산을 관리한다.
//
//   axiontela::TrackingResource tracking;
//   {
//       axiontela::ScopedAllocationTag tag("mesh");
//       std::pmr::vector<float> verts(&tracking);
//       verts.resize(1024);
//   }
//   auto all = tracking.stats();
//   auto mesh = tracking.tagStats("mesh");
//
//   axiontela::BudgetResource budget(1024 * 1024, &tracking); // 1 MiB 상한
//
// 스레드 안전:
// - TrackingResource · BudgetResource 의 통계는 스레드 안전(atomic / 내부 mutex).
// - ScopedAllocationTag 는 thread_local 스택을 사용해 스레드 간 간섭이 없다.

#include <atomic>
#include <memory_resource>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct AllocationStats {
    usize bytesInUse = 0;
    usize peakBytes = 0;
    u64 allocations = 0;
    u64 deallocations = 0;
};

struct TagAllocationStats {
    std::string tag;
    AllocationStats stats;
};

// 현재 스레드의 할당 태그를 스코프 동안 설정한다 (중첩 가능).
// TrackingResource::do_allocate 호출 시점의 활성 태그가 해당 할당에 기록된다.
class ScopedAllocationTag {
public:
    explicit ScopedAllocationTag(std::string_view tag) noexcept;
    ScopedAllocationTag(const ScopedAllocationTag&) = delete;
    ScopedAllocationTag& operator=(const ScopedAllocationTag&) = delete;
    ~ScopedAllocationTag();

    [[nodiscard]] static std::string_view current() noexcept;

private:
    const char* m_previous = nullptr;
    usize m_previousLen = 0;
};

class TrackingResource final : public std::pmr::memory_resource {
public:
    explicit TrackingResource(std::pmr::memory_resource* upstream = std::pmr::get_default_resource()) noexcept
        : m_upstream(upstream) {}

    [[nodiscard]] AllocationStats stats() const noexcept;
    [[nodiscard]] AllocationStats tagStats(std::string_view tag) const;
    [[nodiscard]] std::vector<TagAllocationStats> allTagStats() const;
    void resetPeak() noexcept;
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

    mutable std::mutex m_tagMutex;
    std::unordered_map<std::string, AllocationStats> m_tagTotals;
    std::unordered_map<void*, std::string> m_pointerTags;
};

// 지정한 바이트 예산을 초과하는 할당을 거부(std::bad_alloc)하는 메모리 자원 래퍼.
class BudgetResource final : public std::pmr::memory_resource {
public:
    explicit BudgetResource(usize budgetBytes,
                            std::pmr::memory_resource* upstream = std::pmr::get_default_resource()) noexcept
        : m_upstream(upstream), m_budgetBytes(budgetBytes) {}

    [[nodiscard]] usize budgetBytes() const noexcept { return m_budgetBytes.load(std::memory_order_relaxed); }
    void setBudgetBytes(usize budgetBytes) noexcept { m_budgetBytes.store(budgetBytes, std::memory_order_relaxed); }
    [[nodiscard]] usize bytesInUse() const noexcept { return m_inUse.load(std::memory_order_relaxed); }
    [[nodiscard]] usize peakBytes() const noexcept { return m_peak.load(std::memory_order_relaxed); }
    [[nodiscard]] usize remainingBudget() const noexcept {
        const usize limit = budgetBytes();
        const usize used = bytesInUse();
        return used < limit ? (limit - used) : 0;
    }
    [[nodiscard]] u64 rejectedCount() const noexcept { return m_rejected.load(std::memory_order_relaxed); }
    [[nodiscard]] std::pmr::memory_resource* upstream() const noexcept { return m_upstream; }

private:
    void* do_allocate(usize bytes, usize alignment) override;
    void do_deallocate(void* p, usize bytes, usize alignment) override;
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override { return this == &other; }

    std::pmr::memory_resource* m_upstream;
    std::atomic<usize> m_budgetBytes{0};
    std::atomic<usize> m_inUse{0};
    std::atomic<usize> m_peak{0};
    std::atomic<u64> m_rejected{0};
};

} // namespace axiontela
