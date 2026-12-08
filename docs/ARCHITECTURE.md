# Architecture

## 1. 목표와 위치

Axiontela 는 여러 프로젝트 (게임 엔진 · GUI 프레임워크 · 도구 · 서버) 가 같이 쓰는 **최하위** C++23 라이브러리다.

```text
Sandbox ──┬── Graphics UI ──┬── Graphics SDK ── Axiontela   (향후 — 이번 단계에서 바꾸지 않는다)
          │                 └── Axiontela
          ├── Graphics SDK ──── Axiontela                   (향후)
          └── Axiontela                                     (Phase 5)
```

Axiontela 는 위의 어떤 SDK 도 모른다. 그래픽스 · GUI · 창/입력 · 오디오 · 네트워크 프로토콜 · ECS · 물리 · 스크립트 VM · 코덱 ·
DB · 암호 · AI 는 범위 밖이다 (향후 Network/Audio/ECS/Physics/Media/Security/Compute SDK).

## 2. 모듈

```text
Base ─┬─ Diagnostics ─┬─ Collections
      │               └─ Task
      ├─ Utility
      ├─ Text ───────── Platform
      ├─ Time
      ├─ Math
      ├─ Random
      ├─ Serialization
      └─ IO
```

- 그래프의 단일 진실원은 `cmake/AxiontelaModuleGraph.cmake`. 목록 순서가 위상 순서라 순환이 생길 수 없다
  (`axiontela_add_module` 이 앞선 모듈에만 의존하는지 확인한다).
- include 수준의 위반은 `tools/check_module_deps.cmake` (ctest `ModuleDependencies`, CI `lint`) 가 막는다.
- 모듈은 하나만 써도 된다: `Axiontela::IO` 는 `Axiontela::Base` 만 끌고 온다. 모듈을 끄면 (`-DAXIONTELA_MODULE_X=OFF`)
  켜진 모듈이 필요로 하는 의존은 자동으로 다시 켜진다.
- 계획된 모듈 (Memory · Threading · Event · Profiling · System · Plugin) 은 구현이 생길 때 그래프에 추가한다 — 빈 모듈을 만들지 않는다.

## 3. 공개 API 계약

| 항목 | 규칙 |
|---|---|
| 이름 | 네임스페이스 `axiontela` (+ 모듈 성격의 하위: `log` `io` `platform` `process` `random` `utf8` `utf16` `text`). 타입 PascalCase, 함수 · 필드 camelCase, 멤버 `m_` (GraphicsSDK 와 같은 규칙) |
| 헤더 | `<axiontela/<module>/File.hpp>`. 표준 타입만 노출. 운영체제 헤더 금지 |
| 오류 | `Result<T> = std::expected<T, Error>`. `Error{code, message, context, systemCode}`. 예외를 밖으로 던지지 않는다. 프로그래머 오류는 `AXIONTELA_ASSERT` |
| 미지원 | `ErrorCode::Unsupported` 로 명시. 조용한 성공 · 빈 결과 금지 |
| 소유권 | RAII. 소유 = 값 · `std::unique_ptr`. 비소유 참조 = 참조 · `std::span` · `std::string_view` (수명은 호출 동안) |
| 스레드 안전 | 헤더 머리말과 API.md 에 함수 · 타입별로 적는다 |
| 할당 | 핫 경로에서 불필요한 할당을 피한다 (SmallVector · FixedString · ByteWriter 가 호출자 버퍼에 쓴다) |

## 4. 결정론

Sandbox 의 결정론 시뮬레이션이 쓰는 코드는 **비트 단위로 같아야** 한다. 동결 대상과 그 단언:

| 코드 | 단언 |
|---|---|
| `utility/Fnv1a.hpp` | `tests/unit/test_hash.cpp` 상수 |
| `random/CounterRng.hpp` (splitMix64 · mixSeed · 변환 함수) | `tests/unit/test_random.cpp` "frozen output values" |
| `serialization/ByteStream.hpp` 인코딩 | `tests/unit/test_serialization.cpp` "frozen …" |
| `task/JobSystem.hpp` 계약 (Worker 수와 무관한 결과) | `tests/unit/test_job_system.cpp` |
| `ErrorCode` 기존 값 | 끝에만 추가 |

## 5. 플랫폼 구현

- 공통 인터페이스는 `include/` 에 하나. 구현은 `src/<module>/` (+ `windows/` `posix/` `linux/` `macos/` — 해당 플랫폼에서만 컴파일).
- 0.1 의 Platform 구현은 Sandbox 에서 옮긴 그대로 한 파일 안의 `#if` 분기다. 디렉터리 분리는 로드맵.
- Win32 는 `windows.h` 를 공개 헤더에 넣지 않는다. 일부 구현은 필요한 함수만 직접 선언한다 (Sandbox 방식 유지).
- 운영체제 오류: `std::error_code` → `errorCodeFrom` / `makeSystemError` (원래 번호는 `Error::systemCode`).

## 6. 라이브러리 형태 · ABI

- 기본 · 배포 패키지는 **정적 라이브러리**. `BUILD_SHARED_LIBS=ON` 이면 모듈마다 동적 라이브러리 (Windows 는 CMake `WINDOWS_EXPORT_ALL_SYMBOLS` — 공개 헤더에 export 매크로 없음, 그래서 공개 헤더에 내보낼 전역 데이터를 두지 않는다). 동적 바이너리 패키지는 [계획].
- Debug 접미사 `d` → 한 패키지에 Debug/Release 가 같이 들어간다.
- MSVC CRT 기본 `/MD` (`AXIONTELA_MSVC_STATIC_RUNTIME=ON` → `/MT`, 패키지 이름에 `-static-crt`).
- 버전 호환: 0.x 는 MAJOR.MINOR 가 같아야 한다 (`AxiontelaConfigVersion.cmake` = SameMinorVersion).
- 한 프로세스에 호환되지 않는 두 벌이 섞이는 것: MSVC 는 `#pragma detect_mismatch("axiontela_abi", "0.1")` 로 링크 오류.
  모든 선언은 inline namespace `axiontela::abi_v<MAJOR>_<MINOR>` 안에 있어 버전이 다른 빌드를 섞으면 모든 컴파일러에서 링크 오류가 난다. 소비자 쪽 `AxiontelaDependency.cmake` 는 이미 연결된 타깃이 있으면 다시 연결하지 않는다.
- 공개 헤더는 UTF-8 (한국어 주석). MSVC 소비자에게 `/utf-8` 을 INTERFACE 로 전파한다.
