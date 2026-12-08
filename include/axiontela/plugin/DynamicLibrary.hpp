#pragma once
// 동적 라이브러리 로딩 (Plugin 모듈). Windows LoadLibraryW · POSIX dlopen 의 얇은 RAII 포장.
//
//   auto lib = axiontela::DynamicLibrary::open(dir / axiontela::DynamicLibrary::fileName("myplugin"));
//   if (!lib) { log::error("plugin", "{}", lib.error().describe()); return; }
//   auto add = lib->function<int(int, int)>("my_add");      // Result<int(*)(int, int)>
//   if (add) { int r = (*add)(1, 2); }
//   // lib 이 사라지면 언로드된다 — 그 뒤 함수 포인터 · 라이브러리 안의 객체를 쓰면 안 된다.
//
// 오류: 파일 없음 · 로드 실패 → NotFound / SystemError (메시지에 운영체제 설명), 심볼 없음 → NotFound.
// 스레드 안전: open/close 는 운영체제가 직렬화한다. 객체 하나를 여러 스레드가 동시에 move/close 하지 않는다.
// 주의: 라이브러리는 같은 컴파일러 · CRT 로 빌드해야 C++ 타입을 주고받을 수 있다 — 경계는 extern "C" 를 권한다.

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

#include <axiontela/base/Error.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

class DynamicLibrary {
public:
    DynamicLibrary() noexcept = default;
    DynamicLibrary(const DynamicLibrary&) = delete;
    DynamicLibrary& operator=(const DynamicLibrary&) = delete;
    DynamicLibrary(DynamicLibrary&& o) noexcept
        : m_handle(std::exchange(o.m_handle, nullptr)), m_path(std::move(o.m_path)) {}
    DynamicLibrary& operator=(DynamicLibrary&& o) noexcept {
        if (this != &o) {
            close();
            m_handle = std::exchange(o.m_handle, nullptr);
            m_path = std::move(o.m_path);
        }
        return *this;
    }
    ~DynamicLibrary() { close(); }

    [[nodiscard]] static Result<DynamicLibrary> open(const std::filesystem::path& path);

    // 플랫폼 파일 이름: "name.dll" · "libname.so" · "libname.dylib"
    [[nodiscard]] static std::string fileName(std::string_view baseName);

    [[nodiscard]] Result<void*> symbol(const char* name) const;

    template <class Signature>
    [[nodiscard]] Result<Signature*> function(const char* name) const {
        auto s = symbol(name);
        if (!s) {
            return std::unexpected(s.error());
        }
        return reinterpret_cast<Signature*>(*s); // 함수 포인터 ↔ void* 변환은 POSIX · Windows 가 보장
    }

    void close() noexcept;
    [[nodiscard]] bool isOpen() const noexcept { return m_handle != nullptr; }
    [[nodiscard]] const std::filesystem::path& path() const noexcept { return m_path; }

private:
    void* m_handle = nullptr;
    std::filesystem::path m_path;
};

} // namespace axiontela
