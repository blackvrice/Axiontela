#include <axiontela/io/FileIo.hpp>

#include <chrono>
#include <exception>
#include <format>
#include <fstream>
#include <limits>
#include <system_error>
#include <thread>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::io {
namespace {

// target 끝의 후행 경로 구분자를 제거해 ".old" 가 자기 자신 내부 경로가 되지 않게 한다.
std::filesystem::path stripTrailingSeparators(const std::filesystem::path& path) {
    auto s = path.native();
    while (s.size() > 1 && (s.back() == std::filesystem::path::preferred_separator || s.back() == '/')) {
        // 루트 드라이브("C:\")는 보존한다
        if (s.size() == 3 && s[1] == ':') {
            break;
        }
        s.pop_back();
    }
    return std::filesystem::path(std::move(s));
}

} // namespace

std::error_code renameRetrying(const std::filesystem::path& from, const std::filesystem::path& to) {
    std::error_code ec;
    for (int attempt = 0;; ++attempt) {
        std::filesystem::rename(from, to, ec);
        // permission_denied = Windows ERROR_ACCESS_DENIED (MSVC STL 이 공유 위반도 이것으로) — 잠깐 잡힌 것이면 풀린다
        if (!ec || ec != std::errc::permission_denied || attempt >= 20) {
            return ec;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

std::string displayPath(const std::filesystem::path& path) {
    try {
        const std::u8string u = path.u8string();
        return std::string(u.begin(), u.end());
    } catch (...) {
        return path.string();
    }
}

Expected<std::string> readFile(const std::filesystem::path& path) {
    try {
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            return makeError(ErrorCode::IoError, "파일을 열 수 없다", displayPath(path));
        }
        std::string data;
        in.seekg(0, std::ios::end);
        const auto size = in.tellg();
        if (size < 0) {
            return makeError(ErrorCode::IoError, "파일 크기를 알 수 없다", displayPath(path));
        }
        const auto uSize = static_cast<unsigned long long>(size);
        if (uSize > std::numeric_limits<usize>::max()) {
            return makeError(ErrorCode::OutOfRange, "파일이 주소 공간보다 크다", displayPath(path));
        }
        data.resize(static_cast<usize>(uSize));
        in.seekg(0, std::ios::beg);
        if (!data.empty() && !in.read(data.data(), static_cast<std::streamsize>(data.size()))) {
            return makeError(ErrorCode::IoError, "읽기 실패", displayPath(path));
        }
        return data;
    } catch (const std::bad_alloc&) {
        return makeError(ErrorCode::OutOfMemory, "파일 읽기 버퍼 할당 실패", displayPath(path));
    } catch (const std::exception& e) {
        return makeError(ErrorCode::IoError, e.what(), displayPath(path));
    }
}

Expected<void> writeFileAtomic(const std::filesystem::path& path, std::string_view bytes) {
    try {
        std::filesystem::path tmp = path;
        tmp += ".tmp";
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            if (!out) {
                return makeError(ErrorCode::IoError, "쓰기용으로 열 수 없다", displayPath(tmp));
            }
            if (!bytes.empty()) {
                out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            }
            out.flush();
            if (!out) {
                out.close();
                std::error_code removeEc;
                std::filesystem::remove(tmp, removeEc); // 반쯤 쓴 임시 파일을 남기지 않는다 (옛 파일은 그대로)
                return makeError(ErrorCode::IoError, "쓰기 실패", displayPath(tmp));
            }
        }
        // POSIX·Windows(MSVC STL: MOVEFILE_REPLACE_EXISTING) 모두 기존 파일을 바꾼다
        const std::error_code ec = renameRetrying(tmp, path);
        if (ec) {
            std::error_code removeEc;
            std::filesystem::remove(tmp, removeEc);
            return makeError(ErrorCode::IoError, std::format("rename 실패: {}", ec.message()), displayPath(path));
        }
        return {};
    } catch (const std::bad_alloc&) {
        return makeError(ErrorCode::OutOfMemory, "메모리 부족", displayPath(path));
    } catch (const std::exception& e) {
        return makeError(ErrorCode::IoError, e.what(), displayPath(path));
    }
}

Expected<void> createDirectories(const std::filesystem::path& path) {
    try {
        std::error_code ec;
        std::filesystem::create_directories(path, ec);
        if (ec) {
            return makeError(ErrorCode::IoError, std::format("디렉터리 생성 실패: {}", ec.message()), displayPath(path));
        }
        return {};
    } catch (const std::exception& e) {
        return makeError(ErrorCode::IoError, e.what(), displayPath(path));
    }
}

Expected<void> replaceDirectory(const std::filesystem::path& staging, const std::filesystem::path& target) {
    try {
        const std::filesystem::path cleanTarget = stripTrailingSeparators(target);
        std::error_code ec;
        std::filesystem::path old = cleanTarget;
        old += ".old";
        std::filesystem::remove_all(old, ec); // 지난 실패의 잔재
        ec.clear();
        const bool hadTarget = std::filesystem::exists(cleanTarget, ec);
        if (ec) {
            return makeError(ErrorCode::IoError, std::format("대상 경로 확인 실패: {}", ec.message()),
                             displayPath(cleanTarget));
        }
        if (hadTarget) {
            ec = renameRetrying(cleanTarget, old);
            if (ec) {
                return makeError(ErrorCode::IoError, std::format("기존 폴더를 옮길 수 없다: {}", ec.message()),
                                 displayPath(cleanTarget));
            }
        }
        ec = renameRetrying(staging, cleanTarget);
        if (ec) {
            if (hadTarget) {
                return makeError(
                    ErrorCode::IoError,
                    std::format("새 폴더를 넣을 수 없다: {} (이전 내용은 {} 에 있다)", ec.message(), displayPath(old)),
                    displayPath(cleanTarget));
            }
            return makeError(ErrorCode::IoError, std::format("새 폴더를 넣을 수 없다: {}", ec.message()),
                             displayPath(cleanTarget));
        }
        if (hadTarget) {
            std::error_code removeEc;
            std::filesystem::remove_all(old, removeEc); // 실패해도 저장 자체는 성공이다
        }
        return {};
    } catch (const std::exception& e) {
        return makeError(ErrorCode::IoError, e.what(), displayPath(target));
    }
}

} // namespace axiontela::io
