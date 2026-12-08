# AGENTS.md — Axiontela 작업 지침

AI 코딩 에이전트와 사람이 이 저장소에서 따르는 규칙. **전체 문서를 다 읽지 않는다** — 아래 표에서 작업에 필요한 것만.

## 1. 프로젝트

독립 C++23 크로스 플랫폼 기반 SDK. Sandbox 의 범용 기반 코드를 추출했지만 **Sandbox 전용 라이브러리가 아니다**.
네임스페이스 `axiontela` (파일 안에서는 `namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {` 로 연다 — ABI 태그), 패키지 `Axiontela`, 타깃 `Axiontela::<Module>` · `Axiontela::Core`, include `<axiontela/<module>/File.hpp>`.
최하위 라이브러리다: 다른 자체 SDK (GraphicsSDK · GraphicsUI · Sandbox) 를 include · 링크하지 않는다.

## 2. 작업 전에 읽을 것 (필요한 것만)

| 작업 | 읽을 문서 |
|---|---|
| 어떤 파일이 어디 있나 | [docs/SOURCE_MAP.md](docs/SOURCE_MAP.md) — 먼저 이것 |
| 모듈 하나의 API 사용 · 수정 | [docs/API.md](docs/API.md) 의 해당 모듈 절 |
| 새 모듈 · 모듈 간 의존 변경 | [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) 2~3장, `cmake/AxiontelaModuleGraph.cmake` |
| 코드 작성 | [docs/CODING_STANDARDS.md](docs/CODING_STANDARDS.md) |
| 패키징 · 설치 · 버전 | [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) |
| Sandbox 이전 · 통합 | [docs/MIGRATION.md](docs/MIGRATION.md), [docs/analysis/SANDBOX_ANALYSIS.md](docs/analysis/SANDBOX_ANALYSIS.md) |
| 남은 일 · 상태 | [docs/roadmap/ROADMAP.md](docs/roadmap/ROADMAP.md), [DEVELOPMENT_LOG.md](DEVELOPMENT_LOG.md) |

## 3. 탐색에서 제외할 경로

`build/` `out/` `.vs/` `.idea/` `cmake-build-*/` (생성물 · 패키지 · SDK 캐시), `tests/third_party/` (doctest — 36만 바이트, 읽지 않는다).
모듈 하나를 고칠 때는 `include/axiontela/<module>/`, `src/<module>/`, `tests/unit/test_<topic>.cpp` 만 보면 된다.

## 4. 모듈 책임 (요약 — 상세는 API.md)

| 모듈 | 책임 | 의존 |
|---|---|---|
| Base | 정수 별칭 · Error/Result · Handle · 버전 | — |
| Diagnostics | Assert · Log | Base |
| Utility | FNV-1a · SHA-256 (무결성) · SemVer · UUID | Base |
| Text | UTF-8 · UTF-16 · 텍스트 위치 | Base |
| Time | Stopwatch · FramePacer · FixedTimestep · Timer | Base |
| Math | Vec2 · Vec3 · Vec4 · Quat · Mat4 | Base |
| Random | 결정론 카운터 난수 | Base |
| Serialization | ByteWriter · ByteReader (LEB128 · LE) · BitWriter · BitReader | Base |
| Collections | SmallVector · FixedString · RingBuffer · SparseSet | Base, Diagnostics |
| IO | 파일 읽기 · 원자적 쓰기 · 디렉터리 교체 | Base |
| Platform | 플랫폼 정보 · 환경 변수 · 실행 파일/설정 경로 · 콘솔 · 프로세스 | Base, Text |
| Memory | Arena · Pool · ObjectPool · TrackingResource (pmr) | Base, Diagnostics |
| Threading | 스레드 이름 · SpinLock · SpscQueue | Base, Text |
| Event | Signal/Connection · EventQueue | Base |
| Profiling | CPU 구간 측정 · Chrome Trace | Base |
| Task | JobSystem · parallelFor | Base, Diagnostics |
| System | CPU · 메모리 · 프로세스 메모리 정보 | Base |
| Plugin | DynamicLibrary · 플러그인 설명자 · loadPlugin | Base |

## 5. 필수 규칙

1. **의존 그래프**: 다른 모듈의 헤더를 include 하려면 먼저 `cmake/AxiontelaModuleGraph.cmake` 에 의존을 적는다. 순환 금지 (목록 순서 = 위상 순서). `ctest -R ModuleDependencies` 가 검사한다.
2. **공개 헤더** (`include/`) 에 운영체제 헤더 (`windows.h` `unistd.h` …) 를 넣지 않는다. 필요한 선언은 `src/` 에.
3. **오류**: 실패할 수 있는 공개 함수는 `Result<T>` 를 돌려준다. 예외를 밖으로 던지지 않는다. 운영체제 오류는 `makeSystemError` 로. 미지원은 `ErrorCode::Unsupported` — 성공처럼 처리하지 않는다.
4. **★ 동결 코드**: `utility/Fnv1a.hpp`, `random/CounterRng.hpp`, `serialization/ByteStream.hpp` 의 인코딩, `ErrorCode` 의 기존 값. 바꾸면 Sandbox 의 세이브 · 리플레이 · 골든 해시가 깨진다. 테스트의 동결 단언을 고치지 않는다.
5. 표준 라이브러리에 있는 것을 다시 만들지 않는다 (`std::filesystem::path`, `std::chrono`, `std::expected`, `std::thread`).
6. 공개 API 마다: 사용 예제 (헤더 머리말 또는 API.md), 오류 처리, **스레드 안전성** 을 적는다.
7. 플랫폼별 구현은 `src/<module>/{windows,posix,linux,macos}/` 에 두면 CMake 가 해당 플랫폼에서만 컴파일한다. 검증하지 않은 플랫폼을 "검증됨" 으로 적지 않는다 (ROADMAP 의 플랫폼 표).
8. 새 기능에는 단위 테스트. 모듈별 테스트 실행 파일은 그 모듈만 링크한다 (`tests/CMakeLists.txt` 의 표).

## 6. 수정 금지 · 주의 영역

- `tests/third_party/` — 서드파티 원본.
- `cmake/Version.hpp.in` 으로 생성되는 `Version.hpp` — 생성물.
- 동결 단언 (`tests/unit/test_hash.cpp` 상수, `test_random.cpp` "frozen output values", `test_serialization.cpp` "frozen …").
- Sandbox 저장소 (`../Sandbox`) — 이 저장소 작업 중에는 읽기 전용. 통합은 Sandbox 의 별도 브랜치에서 (MIGRATION.md).

## 7. 빌드 · 테스트

```powershell
# Windows (MSVC 개발 환경을 build.cmd 가 연다)
.\build.cmd --preset windows-msvc
.\build.cmd --build --preset windows-msvc-debug
.\build.cmd ctest --preset windows-msvc-debug
```

```bash
# Linux / macOS
cmake --preset linux-gcc            # 또는 linux-clang, macos-appleclang
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug
```

패키지 + 설치 검증: `cmake -DPRESET=windows-msvc -P tools/package.cmake` → `cmake -DPACKAGE_DIR=out/packages/Axiontela-<ver>-<platform> -P tools/test_consumer.cmake` (Windows 는 `build.cmd` 로 감싼다).
의존 검사만: `cmake -P tools/check_module_deps.cmake`.

## 8. 완료 조건

- Debug · Release 빌드 경고 0 (`AXIONTELA_WARNINGS_AS_ERRORS=ON` 이 프리셋 기본), `ctest` 전부 통과 (ModuleDependencies 포함).
- 공개 API 를 바꿨으면 패키지 + `tools/test_consumer.cmake` 통과, API.md · SOURCE_MAP.md 갱신.
- `DEVELOPMENT_LOG.md` 에 무엇을 · 왜 · 어떻게 검증했나 · 남은 일. 미완성은 `[계획]` 으로 표시 — 완료로 적지 않는다.
- 커밋 메시지: `<module|area>: <요약>`.
