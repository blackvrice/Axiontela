# Quick start

## 1. 바이너리 패키지 사용 (권장)

1. GitHub Releases 에서 플랫폼에 맞는 `Axiontela-<ver>-<os>-<arch>-<compiler>.zip|tar.gz` 와 `.sha256` 을 받는다.
2. 체크섬을 확인하고 압축을 푼다. 패키지 안의 `checksums.sha256` 은 파일별 체크섬이다.
3. CMake:

```cmake
find_package(Axiontela 0.1 CONFIG REQUIRED)            # CMAKE_PREFIX_PATH=<압축 푼 폴더>
add_executable(app main.cpp)
target_link_libraries(app PRIVATE Axiontela::IO Axiontela::Task)   # 필요한 모듈만 — 의존은 자동
# 또는 전체: target_link_libraries(app PRIVATE Axiontela::Core)
```

```cpp
#include <axiontela/io/FileIo.hpp>
#include <axiontela/diagnostics/Log.hpp>

int main() {
    auto text = axiontela::io::readFile("config.json");
    if (!text) {
        axiontela::log::error("app", "{}", text.error().describe());
        return 1;
    }
    axiontela::log::info("app", "read {} bytes", text->size());
}
```

요구 사항: C++23 컴파일러 (MSVC 19.40+ · GCC 14+ · Clang 19+ with libstdc++ 14 · Apple Clang 16+), CMake 3.28+.
패키지와 같은 컴파일러 계열 · CRT (`manifest.json` 의 `compiler` · `abi.msvcRuntime`) 를 쓴다.

## 2. 잠금 파일로 버전 고정 (PACKAGE 모드)

`packaging/consumer/AxiontelaDependency.cmake` 를 프로젝트에 복사하고 `axiontela.lock.json` 에 버전 · URL · SHA-256 을 적는다.

```cmake
include(cmake/AxiontelaDependency.cmake)
axiontela_dependency(MODE PACKAGE LOCKFILE ${CMAKE_SOURCE_DIR}/axiontela.lock.json COMPONENTS IO Task)
```

형식 · 캐시 · SYSTEM/SOURCE 모드: [DEPENDENCIES.md](DEPENDENCIES.md).

## 3. 소스에서 빌드

```powershell
.\build.cmd --preset windows-msvc
.\build.cmd --build --preset windows-msvc-release
.\build.cmd ctest --preset windows-msvc-release
```

```bash
cmake --preset linux-gcc && cmake --build --preset linux-gcc-release && ctest --preset linux-gcc-release
```

모듈 선택: `-DAXIONTELA_MODULE_PLATFORM=OFF` 처럼 끈다 (필요한 의존은 자동으로 켜진다).
