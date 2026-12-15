#pragma once
// 타입별 이벤트 디스패처 + 지연 큐 (Event 모듈).
//
//   axiontela::EventQueue events;
//   auto c = events.subscribe<WindowResized>([](const WindowResized& e) { ... });   // ScopedConnection
//   events.publish(WindowResized{800, 600});   // 즉시 전달 (같은 스레드)
//   events.enqueue(WindowResized{1024, 768});  // 아무 스레드에서나 — 큐에 쌓는다
//   events.dispatchQueued();                   // 소유 스레드가 프레임마다 — 쌓인 순서대로 전달
//
// 스레드 안전: enqueue 만 여러 스레드에서 호출 가능 (내부 mutex). subscribe · publish · dispatchQueued 는 소유 스레드 하나.
// 이벤트 타입은 복사 또는 이동 가능해야 한다 (enqueue 는 값을 보관한다).

#include <functional>
#include <memory>
#include <mutex>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

#include <axiontela/event/Signal.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

class EventQueue {
public:
    template <class E>
    [[nodiscard]] ScopedConnection subscribe(std::function<void(const std::remove_cvref_t<E>&)> handler) {
        using EventT = std::remove_cvref_t<E>;
        return signalFor<EventT>().connect(std::move(handler));
    }

    template <class E>
    void publish(const E& event) {
        using EventT = std::remove_cvref_t<E>;
        if (auto* s = findSignal<EventT>()) {
            s->emit(event);
        }
    }

    template <class E>
    void enqueue(E event) {
        using EventT = std::remove_cvref_t<E>;
        auto boxed = std::make_shared<EventT>(std::move(event));
        std::lock_guard lock(m_mutex);
        m_pending.push_back([this, boxed] { publish<EventT>(*boxed); });
    }

    // 지금까지 쌓인 것만 전달한다 (전달 중 enqueue 된 것은 다음 호출에서). 전달한 개수
    usize dispatchQueued() {
        std::vector<std::function<void()>> batch;
        {
            std::lock_guard lock(m_mutex);
            batch.swap(m_pending);
        }
        for (auto& fn : batch) {
            fn();
        }
        return batch.size();
    }

    [[nodiscard]] usize pendingCount() const {
        std::lock_guard lock(m_mutex);
        return m_pending.size();
    }

private:
    struct SignalBase {
        virtual ~SignalBase() = default;
    };
    template <class E>
    struct TypedSignal final : SignalBase {
        Signal<const E&> signal;
    };

    template <class E>
    Signal<const E&>& signalFor() {
        auto& slot = m_signals[std::type_index(typeid(E))];
        if (!slot) {
            slot = std::make_unique<TypedSignal<E>>();
        }
        return static_cast<TypedSignal<E>&>(*slot).signal;
    }
    template <class E>
    Signal<const E&>* findSignal() {
        auto it = m_signals.find(std::type_index(typeid(E)));
        return it == m_signals.end() ? nullptr : &static_cast<TypedSignal<E>&>(*it->second).signal;
    }

    std::unordered_map<std::type_index, std::unique_ptr<SignalBase>> m_signals;
    mutable std::mutex m_mutex;
    std::vector<std::function<void()>> m_pending;
};

} // namespace axiontela
