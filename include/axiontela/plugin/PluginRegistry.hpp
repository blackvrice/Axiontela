#pragma once
// 플러그인 메타데이터 레지스트리 및 의존성 위상 정렬기 (Plugin 모듈, v0.5.0).
// 다수 플러그인의 API 버전 호환성, 누락 의존성, 순환 의존성을 로드 전에 검증하고 로드 순서를 계산한다.

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

/// 플러그인 등록 정보.
struct PluginMeta {
    std::string name;
    std::string version;
    u32 apiVersion = 1;
    std::vector<std::string> dependencies;
};

/// 플러그인 의존성 그래프 관리 및 위상 정렬 로더 계획기.
class PluginRegistry {
public:
    explicit PluginRegistry(u32 hostApiVersion = 1) noexcept : m_hostApiVersion(hostApiVersion) {}

    [[nodiscard]] u32 hostApiVersion() const noexcept { return m_hostApiVersion; }

    /// 플러그인 메타데이터를 등록한다 (중복 이름 또는 API 버전 불일치 시 오류).
    [[nodiscard]] Result<void> registerPlugin(PluginMeta meta) {
        if (meta.name.empty()) {
            return std::unexpected(Error{ErrorCode::InvalidArgument, "PluginRegistry: empty plugin name"});
        }
        if (meta.apiVersion != m_hostApiVersion) {
            return std::unexpected(Error{ErrorCode::VersionMismatch, "PluginRegistry: API version mismatch"});
        }
        if (m_index.contains(meta.name)) {
            return std::unexpected(Error{ErrorCode::AlreadyExists, "PluginRegistry: duplicate plugin name"});
        }
        m_index.emplace(meta.name, m_plugins.size());
        m_plugins.push_back(std::move(meta));
        return {};
    }

    [[nodiscard]] const PluginMeta* find(std::string_view name) const {
        auto it = m_index.find(std::string(name));
        return it == m_index.end() ? nullptr : &m_plugins[it->second];
    }

    /// 의존성이 먼저 오도록 위상 정렬된 로드 순서를 계산한다.
    /// 누락된 의존성이 있으면 NotFound, 순환 의존성이 있으면 InvalidArgument를 반환한다.
    [[nodiscard]] Result<std::vector<std::string>> resolveLoadOrder() const {
        enum class Visit : u8 { Unvisited = 0, Visiting, Visited };
        std::vector<Visit> state(m_plugins.size(), Visit::Unvisited);
        std::vector<std::string> order;
        order.reserve(m_plugins.size());

        auto dfs = [&](auto&& self, usize idx) -> Result<void> {
            if (state[idx] == Visit::Visited) return {};
            if (state[idx] == Visit::Visiting) {
                return std::unexpected(Error{ErrorCode::InvalidArgument, "PluginRegistry: dependency cycle detected"});
            }
            state[idx] = Visit::Visiting;
            for (const auto& dep : m_plugins[idx].dependencies) {
                auto it = m_index.find(dep);
                if (it == m_index.end()) {
                    return std::unexpected(Error{ErrorCode::NotFound, "PluginRegistry: missing dependency"});
                }
                auto r = self(self, it->second);
                if (!r) return r;
            }
            state[idx] = Visit::Visited;
            order.push_back(m_plugins[idx].name);
            return {};
        };

        for (usize i = 0; i < m_plugins.size(); ++i) {
            if (state[i] == Visit::Unvisited) {
                auto r = dfs(dfs, i);
                if (!r) return std::unexpected(r.error());
            }
        }
        return order;
    }

    [[nodiscard]] usize size() const noexcept { return m_plugins.size(); }
    void clear() noexcept {
        m_plugins.clear();
        m_index.clear();
    }

private:
    u32 m_hostApiVersion = 1;
    std::vector<PluginMeta> m_plugins;
    std::unordered_map<std::string, usize> m_index;
};

} // namespace axiontela
