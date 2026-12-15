#pragma once
// 세대 핸들 기반 밀집 슬롯 맵 (Collections 모듈).
// base/Handle.hpp 의 Handle<Tag> 를 키로 사용하며, 값은 연속 배열에 보관해 캐시 친화적 순회와 O(1) 조회/삭제를 제공한다.
// 삭제된 슬롯이 재사용되면 generation 이 증가해 이전 핸들(dangling handle)을 안전하게 무효화한다.
//
//   struct MeshTag {};
//   axiontela::SlotMap<Mesh, MeshTag> meshes;
//   auto h = meshes.emplace("cube");
//   if (Mesh* m = meshes.find(h)) { ... }
//   meshes.erase(h); // 이후 meshes.find(h) == nullptr
//
// 스레드 안전: 없음 — 단일 스레드 쓰기, 변경 없는 동시 읽기 안전.

#include <limits>
#include <span>
#include <utility>
#include <vector>

#include <axiontela/base/Handle.hpp>
#include <axiontela/base/Types.hpp>
#include <axiontela/diagnostics/Assert.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

struct DefaultSlotTag {};

template <class T, class Tag = DefaultSlotTag>
class SlotMap {
public:
    using Key = Handle<Tag>;

    [[nodiscard]] usize size() const noexcept { return m_values.size(); }
    [[nodiscard]] bool empty() const noexcept { return m_values.empty(); }

    void reserve(usize count) {
        m_slots.reserve(count);
        m_values.reserve(count);
        m_eraseIndices.reserve(count);
    }

    template <class... Args>
    [[nodiscard]] Key emplace(Args&&... args) {
        u32 slotIndex = 0;
        bool reused = false;
        if (!m_freeSlots.empty()) {
            slotIndex = m_freeSlots.back();
            m_freeSlots.pop_back();
            reused = true;
        } else {
            AXIONTELA_ASSERT(m_slots.size() < static_cast<usize>(Key::kInvalidIndex), "SlotMap slot index overflow");
            slotIndex = static_cast<u32>(m_slots.size());
            m_slots.push_back(Slot{});
        }

        const u32 denseIndex = static_cast<u32>(m_values.size());
        try {
            m_eraseIndices.push_back(slotIndex);
            m_values.emplace_back(std::forward<Args>(args)...);
        } catch (...) {
            if (m_eraseIndices.size() > m_values.size()) {
                m_eraseIndices.pop_back();
            }
            if (reused) {
                m_freeSlots.push_back(slotIndex);
            } else {
                m_slots.pop_back();
            }
            throw;
        }

        Slot& slot = m_slots[slotIndex];
        slot.denseIndex = denseIndex;
        slot.occupied = true;
        return Key{slotIndex, slot.generation};
    }

    [[nodiscard]] Key insert(const T& value) { return emplace(value); }
    [[nodiscard]] Key insert(T&& value) { return emplace(std::move(value)); }

    [[nodiscard]] bool contains(Key key) const noexcept {
        if (!key.valid() || key.index >= m_slots.size()) {
            return false;
        }
        const Slot& slot = m_slots[key.index];
        return slot.occupied && slot.generation == key.generation;
    }

    [[nodiscard]] T* find(Key key) noexcept {
        return contains(key) ? &m_values[m_slots[key.index].denseIndex] : nullptr;
    }
    [[nodiscard]] const T* find(Key key) const noexcept {
        return contains(key) ? &m_values[m_slots[key.index].denseIndex] : nullptr;
    }

    bool erase(Key key) {
        if (!contains(key)) {
            return false;
        }
        const u32 slotIndex = key.index;
        const u32 denseIndex = m_slots[slotIndex].denseIndex;
        const u32 lastDense = static_cast<u32>(m_values.size() - 1);

        if (denseIndex != lastDense) {
            const u32 movedSlot = m_eraseIndices[lastDense];
            m_values[denseIndex] = std::move(m_values[lastDense]);
            m_eraseIndices[denseIndex] = movedSlot;
            m_slots[movedSlot].denseIndex = denseIndex;
        }

        m_values.pop_back();
        m_eraseIndices.pop_back();

        Slot& removed = m_slots[slotIndex];
        removed.occupied = false;
        ++removed.generation;
        m_freeSlots.push_back(slotIndex);
        return true;
    }

    void clear() noexcept {
        for (u32 slotIndex : m_eraseIndices) {
            m_slots[slotIndex].occupied = false;
            ++m_slots[slotIndex].generation;
            m_freeSlots.push_back(slotIndex);
        }
        m_values.clear();
        m_eraseIndices.clear();
    }

    [[nodiscard]] std::span<T> values() noexcept { return m_values; }
    [[nodiscard]] std::span<const T> values() const noexcept { return m_values; }

    auto begin() noexcept { return m_values.begin(); }
    auto end() noexcept { return m_values.end(); }
    auto begin() const noexcept { return m_values.begin(); }
    auto end() const noexcept { return m_values.end(); }

private:
    struct Slot {
        u32 denseIndex = 0;
        u32 generation = 1; // 0 은 기본 생성 Handle 과 구분하기 위해 1 부터 시작
        bool occupied = false;
    };

    std::vector<Slot> m_slots;
    std::vector<u32> m_freeSlots;
    std::vector<T> m_values;
    std::vector<u32> m_eraseIndices; // denseIndex → slotIndex
};

} // namespace axiontela
