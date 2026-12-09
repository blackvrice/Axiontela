# Sandbox → Axiontela migration

상태: Sandbox 통합 브랜치 `feature/axiontela-integration` 에서 foundation 전달을 끝내고 검증한 뒤, Sandbox CI (windows-msvc · server-only) 통과를 확인하고 PR blackvrice/Sandbox#4 로 master 에 병합했다 (c888949). `SBX_USE_AXIONTELA` 는 기본 OFF — master 기본 빌드는 옛 구현을 쓴다.
Sandbox 저장소는 이 작업에서 읽기만 했다. 통합은 Sandbox 의 별도 브랜치 (`feature/axiontela-integration`) 에서 한다 — master 에 직접 넣지 않는다.

## 1. 이름 대응표

| Sandbox | Axiontela | 비고 |
|---|---|---|
| `#include "foundation/types/Types.hpp"` | `<axiontela/base/Types.hpp>` | |
| `"foundation/types/Error.hpp"` | `<axiontela/base/Error.hpp>` | `Expected<T>` 그대로 쓸 수 있다 (= `Result<T>`). `Error` 에 `systemCode` 필드 추가 (기본 0) |
| `"foundation/handle/Handle.hpp"` | `<axiontela/base/Handle.hpp>` | |
| `"foundation/assert/Assert.hpp"` · `SBX_ASSERT` · `SBX_VERIFY` · `SBX_ENABLE_ASSERTS` | `<axiontela/diagnostics/Assert.hpp>` · `AXIONTELA_ASSERT` · `AXIONTELA_VERIFY` · `AXIONTELA_ENABLE_ASSERTS` | |
| `"foundation/log/Log.hpp"` · `sbx::log` | `<axiontela/diagnostics/Log.hpp>` · `axiontela::log` | |
| `"foundation/hash/Fnv1a.hpp"` · `"foundation/hash/Sha256.hpp"` | `<axiontela/utility/Fnv1a.hpp>` · `<axiontela/utility/Sha256.hpp>` | ★ 비트 동일 |
| `"foundation/version/SemVer.hpp"` | `<axiontela/utility/SemVer.hpp>` | |
| `"foundation/container/SmallVector.hpp"` · `FixedString.hpp` | `<axiontela/collections/…>` | `ContentId` 는 Sandbox 쪽에 `using ContentId = axiontela::FixedString<48>;` 로 남긴다 |
| `"foundation/math/Vec2.hpp"` | `<axiontela/math/Vec2.hpp>` | |
| `"foundation/text/Utf8.hpp"` · `TextPosition.hpp` | `<axiontela/text/…>` | |
| `"foundation/io/FileIo.hpp"` · `sbx::io` | `<axiontela/io/FileIo.hpp>` · `axiontela::io` | |
| `"foundation/io/Console.hpp"` · `sbx::console::` | `<axiontela/platform/Console.hpp>` · `axiontela::platform::` | |
| `"foundation/io/AppPaths.hpp"` · `sbx::io::userConfigDir()` | `<axiontela/platform/AppPaths.hpp>` · `axiontela::platform::userConfigDir("sandbox", "SBX_CONFIG_DIR")` | 같은 결과 (폴백 `<temp>/sandbox-config` 포함) |
| `"foundation/job/JobSystem.hpp"` | `<axiontela/task/JobSystem.hpp>` | |
| `"core/random/CounterRng.hpp"` · `sbx::rnd::` | `<axiontela/random/CounterRng.hpp>` · `axiontela::random::` | ★ 비트 동일. `RandomService` 는 Sandbox 에 남는다 |
| `core/serialization/BinaryCodec.hpp` 의 `ecs::ByteWriter/ByteReader` | `<axiontela/serialization/ByteStream.hpp>` · `axiontela::ByteWriter/ByteReader` | 인코딩 동일. Visitor 는 Sandbox 에 남는다 |
| `"platform/process/Process.hpp"` · `sbx::proc::` | `<axiontela/platform/Process.hpp>` · `axiontela::process::` | |
| `SandboxFoundation` (타깃) | `Axiontela::Core` 또는 필요한 모듈 | |

남는 것 (Sandbox): `foundation/diag/{Scrub,Report}`, `foundation/audio/WavDecoder`, `core/random/RandomService`, ECS · 직렬화 visitor, `platform/crash` 등 — SANDBOX_ANALYSIS.md.

## 2. 연동 모드 (Sandbox CMake)

```cmake
set(SBX_AXIONTELA_MODE "PACKAGE" CACHE STRING "Axiontela dependency mode")
set_property(CACHE SBX_AXIONTELA_MODE PROPERTY STRINGS PACKAGE SYSTEM SOURCE)
set(SBX_AXIONTELA_SOURCE_DIR "${CMAKE_SOURCE_DIR}/../Axiontela" CACHE PATH "Axiontela checkout (SOURCE mode)")

include(cmake/AxiontelaDependency.cmake)          # packaging/consumer/AxiontelaDependency.cmake 사본
axiontela_dependency(
    MODE       ${SBX_AXIONTELA_MODE}
    LOCKFILE   ${CMAKE_SOURCE_DIR}/axiontela.lock.json
    SOURCE_DIR ${SBX_AXIONTELA_SOURCE_DIR})
```

세 모드 모두 Windows 에서 같은 소비자 프로젝트로 실행 검증했다 (DEPENDENCIES.md 3장).

## 3. 단계 (요구사항 12장 절차)

| # | 단계 | 상태 |
|---|---|---|
| 1 | Sandbox 기능 · 테스트 기준선 확보 (Sandbox `ctest` 전체 + 골든 WorldHash 기록) | ✅ `SBX_USE_AXIONTELA=OFF` (= master 코드) Windows MSVC Debug: CTest 139/140 — `project_doctor` 는 이 PC 의 패키지 캐시 리디렉션 문제 (환경) |
| 2 | 범용 기능을 Axiontela 로 추출 | ✅ Foundation 범용 부분 + CounterRng + ByteStream + Process |
| 3 | Axiontela 독립 단위 테스트 | ✅ Sandbox 의 해당 테스트를 이전 + 신규 (Windows MSVC 통과) |
| 4 | 기존 Sandbox 와 동작 비교 | ✅ foundation 범위: OFF 와 ON 의 CTest 결과가 테스트별로 같다 (결정론 골든 · 리플레이 포함). CounterRng · ByteStream 은 동결 단언으로만 ⬜ |
| 5 | Sandbox 참조 코드 변경 | 🟡 foundation 범용 헤더 17 개 전달 완료 (기본 OFF, 원래 구현은 `#else`). CounterRng · ByteStream · Process 는 ⬜. 전략: Sandbox `foundation/*` 헤더를 **전달 헤더** 로 바꿔 (`#include <axiontela/…>` + `namespace sbx { using axiontela::…; }`) 호출부를 한 번에 바꾸지 않는다. 그 뒤 호출부를 점진적으로 옮긴다 |
| 6 | SDK 바이너리 패키지 연동 (PACKAGE 모드 기본) | ✅ Sandbox `axiontela.lock.json` = v0.1.0 (3 플랫폼), `SBX_AXIONTELA_MODE` 기본 PACKAGE (커밋 1157d83). ON + PACKAGE Windows MSVC Debug CTest = OFF 기준선. 공개 릴리스를 빈 캐시에서 https 로 받아 같은 결과 확인 |
| 7 | Sandbox 전체 테스트 | 🟡 ON 구성 Windows MSVC Debug 139/140 (OFF 와 같음). Release · CI · Linux ⬜ |
| 8 | 중복 구현 제거 (전달 헤더 · 옛 .cpp 삭제) | ⬜ 7 통과 뒤에만 |
| 9 | 성능 회귀 검사 (sbx_bench + Axiontela benchmarks) | ⬜ |
| 10 | 문서 · 의존 구조 갱신 (Sandbox 01-ARCHITECTURE · 17-SOURCE-MAP, check_includes) | ⬜ |

기존 구현을 먼저 지우지 않는다. 헤드리스 서버 (`SandboxServer`) 는 Axiontela 만 추가로 링크한다 — Axiontela 에는 GUI · GPU 의존이 없다.

## 4. 위험

| 위험 | 대응 |
|---|---|
| 결정론 (WorldHash) 변화 | 동결 코드를 바꾸지 않았다. 단계 1 에서 골든 해시를 기록하고 단계 7 에서 같은지 본다 |
| `ErrorCode` 추가 값이 Sandbox 와이어 범위 검사에 영향 | 기존 값은 그대로. Sandbox 가 `kLastErrorCode` 를 와이어 검사에 쓰면 새 값 4개도 받아들이게 된다 — Sandbox 쪽에서 자기 상한 상수를 두도록 단계 5 에서 확인 |
| `Error` 에 필드 추가 → 집합 초기화 `Error{c, m, ctx}` 에 `-Wmissing-field-initializers` 경고 가능 (GCC/Clang `-Wextra`) | 단계 5 에서 Sandbox 빌드 경고 확인, 필요하면 `makeError` 사용으로 바꾼다 |
| `/utf-8` 이 Axiontela 타깃에서 소비자로 전파 | Sandbox 는 이미 UTF-8 소스 — 영향 없음 예상 |
| GraphicsSDK · GraphicsUI 와 중복 | 이번 단계에서 바꾸지 않는다 (요구사항 13장) |

## 5. 통합 브랜치 현황 (feature/axiontela-integration)

| 항목 | 내용 |
|---|---|
| 스위치 | `-DSBX_USE_AXIONTELA=ON` (기본 OFF — 기본 빌드는 master 와 같은 코드). `SBX_AXIONTELA_MODE` 기본 PACKAGE (v0.1.0 잠금), SOURCE 는 `SBX_AXIONTELA_SOURCE_DIR` (기본 `../Axiontela`, 없으면 `../CoreSDK`) |
| 전달한 헤더 | types/{Types,Error} · assert/Assert · log/Log · hash/{Fnv1a,Sha256} · handle/Handle · version/SemVer · container/{SmallVector,FixedString} · math/Vec2 · text/{Utf8,TextPosition} · io/{FileIo,Console,AppPaths} · job/JobSystem |
| 빌드에서 뺀 .cpp (ON 일 때만, 파일은 남김) | Error · Assert · Log · Sha256 · SemVer · TextPosition · FileIo · Console · AppPaths · JobSystem |
| Sandbox 고유 값 유지 | `sbx::kLastErrorCode = RateLimited`, `sbx::io::userConfigDir()` (= `"sandbox"`, `SBX_CONFIG_DIR`), `sbx::ContentId` |
| 호출부 변경 | `core/simulation/System.hpp` — ON 일 때 JobSystem 전방 선언 대신 include (using 선언은 전방 선언할 수 없다) |
| 검증 | Windows MSVC Debug (빌드 폴더 E:): OFF · ON 모두 CTest 139/140, 테스트별 결과 동일, `det_*` 골든 · 리플레이 통과, 경고 수 동일 |
| 아직 | CounterRng · ByteStream · Process 전달, Sandbox CI 의 ON 잡 · Release · sbx_bench 비교 |
