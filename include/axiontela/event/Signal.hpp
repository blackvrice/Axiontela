#pragma once
// 시그널 · 슬롯 (Event 모듈). 콜백 목록에 연결하고 emit 으로 한꺼번에 부른다.
//
//   axiontela::Signal<int, std::string_view> changed;
//   axiontela::ScopedConnection c = changed.connect([](int id, std::string_view name) { ... });
//   changed.emit(7, "player");          // 연결 순서대로 호출
//   // c 가 사라지면 자동으로 끊긴다 (RAII). 끊지 않고 영원히 두려면 connect 결과를 버리지 말고 release()
//
// 규칙
// - emit 중에 connect/disconnect 해도 된다: 새 슬롯은 이번 emit 에서 부르지 않고, 끊긴 슬롯은 (아직 안 불렸으면) 부르지 않는다.
// - Signal 이 먼저 사라져도 Connection/ScopedConnection 은 안전하다 (끊기는 아무것도 하지 않는다).
// - 슬롯은 예외를 던지지 않는다.
// 스레드 안전: 없음 — 한 스레드에서 connect/emit 한다. 스레드 간 전달은 EventQueue 를 쓴다.
// 성능: emit 은 슬롯 수만큼 std::function 호출. 연결 · 해제는 O(1) 상각 (해제된 칸은 emit 밖에서 정리).

#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

namespace detail {
struct SignalState {
    virtual ~SignalState() = default;
    virtual void disconnect(u64 id) noexcept = 0;
};
} // namespace detail

// 연결 하나의 손잡이 (복사 가능, 소유하지 않음)
class Connection {
public:
    Connection() noexcept = default;
    Connection(std::weak_ptr<detail::SignalState> state, u64 id) noexcept : m_state(std::move(state)), m_id(id) {}

    void disconnect() noexcept {
        if (auto s = m_state.lock()) {
            s->disconnect(m_id);
        }
        m_state.reset();
    }
    [[nodiscard]] bool connected() const noexcept { return !m_state.expired() && m_id != 0; }

private:
    std::weak_ptr<detail::SignalState> m_state;
    u64 m_id = 0;
};

// 수명이 끝나면 끊는 연결
class ScopedConnection {
public:
    ScopedConnection() noexcept = default;
    ScopedConnection(Connection c) noexcept : m_connection(std::move(c)) {} // NOLINT: 암시적 변환 의도
    ScopedConnection(const ScopedConnection&) = delete;
    ScopedConnection& operator=(const ScopedConnection&) = delete;
    ScopedConnection(ScopedConnection&& o) noexcept : m_connection(std::exchange(o.m_connection, {})) {}
    ScopedConnection& operator=(ScopedConnection&& o) noexcept {
        if (this != &o) {
            m_connection.disconnect();
            m_connection = std::exchange(o.m_connection, {});
        }
        return *this;
    }
    ~ScopedConnection() { m_connection.disconnect(); }

    void disconnect() noexcept { m_connection.disconnect(); }
    // 자동 해제를 그만두고 연결을 돌려준다
    Connection release() noexcept { return std::exchange(m_connection, {}); }
    [[nodiscard]] bool connected() const noexcept { return m_connection.connected(); }

private:
    Connection m_connection;
};

template <class... Args>
class Signal {
public:
    using Slot = std::function<void(Args...)>;

    Signal() : m_state(std::make_shared<State>()) {}
    Signal(const Signal&) = delete;
    Signal& operator=(const Signal&) = delete;
    Signal(Signal&&) noexcept = default;
    Signal& operator=(Signal&&) noexcept = default;

    [[nodiscard]] Connection connect(Slot slot) {
        if (!slot) {
            return {};
        }
        if (!m_state) {
            m_state = std::make_shared<State>();
        }
        State& s = *m_state;
        const u64 id = ++s.nextId;
        // emit 중에는 slots 를 키우지 않는다 — 실행 중인 std::function 이 재할당으로 옮겨지면 미정의 동작
        (s.emitDepth > 0 ? s.pending : s.slots).push_back({id, std::move(slot)});
        return Connection(m_state, id);
    }

    void emit(Args... args) {
        // 슬롯 실행 중 이 Signal 이 파괴되어도 State 수명을 보장하기 위해 로컬 shared_ptr 을 잡는다.
        auto state = m_state;
        if (!state) {
            return;
        }
        State& s = *state;
        ++s.emitDepth;
        struct EmitGuard {
            State& st;
            ~EmitGuard() {
                --st.emitDepth;
                if (st.emitDepth == 0) {
                    st.settle();
                }
            }
        } guard{s};
        for (usize i = 0; i < s.slots.size(); ++i) { // emit 중 slots 크기는 바뀌지 않는다
            if (s.slots[i].id != 0) {
                s.slots[i].fn(args...);
            }
        }
    }

    void disconnectAll() noexcept {
        if (!m_state) {
            return;
        }
        for (auto& e : m_state->slots) {
            e.id = 0;
        }
        for (auto& e : m_state->pending) {
            e.id = 0;
        }
        m_state->dirty = true;
        if (m_state->emitDepth == 0) {
            m_state->settle();
        }
    }

    [[nodiscard]] usize slotCount() const noexcept {
        if (!m_state) {
            return 0;
        }
        usize n = 0;
        for (const auto& e : m_state->slots) {
            n += e.id != 0 ? 1u : 0u;
        }
        for (const auto& e : m_state->pending) {
            n += e.id != 0 ? 1u : 0u;
        }
        return n;
    }

private:
    struct Entry {
        u64 id;
        Slot fn;
    };
    struct State final : detail::SignalState {
        std::vector<Entry> slots;
        std::vector<Entry> pending; // emit 중 연결된 슬롯 — 가장 바깥 emit 이 끝나면 slots 로 옮긴다
        u64 nextId = 0;
        int emitDepth = 0;
        bool dirty = false;

        void disconnect(u64 id) noexcept override {
            for (auto* list : {&slots, &pending}) {
                for (auto& e : *list) {
                    if (e.id == id) {
                        e.id = 0;
                        dirty = true;
                    }
                }
            }
            if (emitDepth == 0) {
                settle();
            }
        }
        void settle() {
            if (dirty) {
                std::erase_if(slots, [](const Entry& e) { return e.id == 0; });
                std::erase_if(pending, [](const Entry& e) { return e.id == 0; });
                dirty = false;
            }
            for (auto& e : pending) {
                slots.push_back(std::move(e)); // 실패 (bad_alloc) 는 프로그램 종료 — 슬롯 목록은 작다
            }
            pending.clear();
        }
    };

    std::shared_ptr<State> m_state;
};

} // namespace axiontela
