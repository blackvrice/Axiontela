# Development log

## 2026-12-08 — Phase 0 분석 · Phase 1 Foundation · Phase 4 패키징 기반

**무엇을**
- Sandbox `master@a7f99b9` 를 `D:\source\Sandbox` 에 clone 해 읽기 전용으로 분석 → docs/analysis/SANDBOX_ANALYSIS.md.
- Foundation 범용 코드 · CounterRng · ByteWriter/Reader · Process 를 이전 (sed 로 이름 · include 만 바꿨다 — 알고리즘 무변경). Sandbox 의 해당 단위 테스트 13 개 파일도 같이 이전.
- 신규 API: Result · OS 오류 변환 · Version · PlatformInfo · Utf16 · Stopwatch. `userConfigDir` 일반화.
- CMake 모듈 시스템 (그래프 단일 진실원, 자동 의존, 모듈별 테스트 실행 파일), install/export, `tools/package.cmake`, `tools/test_consumer.cmake`, `packaging/consumer/AxiontelaDependency.cmake`, CI 워크플로, 문서 일체.

**왜**
- 요구사항: Sandbox 종속 없는 독립 SDK, 모듈별 사용, 바이너리 패키지, 결정론 유지.
- ECS · 시뮬 규칙 · 보고서 형식 · 오디오 디코더는 범용이 아니거나 범위 밖이라 남겼다 (분석 문서 2~3장).

**검증 (Windows 11, MSVC 19.44.35228, CMake 3.31.6, Ninja Multi-Config)**
- `windows-msvc` Debug · Release: 빌드 경고 0 (`/W4 /WX`), ctest 13/13 통과 (모듈 12 + ModuleDependencies).
- `windows-msvc-asan` Debug: ctest 13/13 통과, 예제 실행 정상.
- 모듈 부분 빌드: Task 만 켜면 Base · Diagnostics 가 자동으로 켜지고 빌드 · 테스트 통과.
- 패키지 `Axiontela-0.1.0-windows-x64-msvc` (Debug+Release, 14 libs, manifest, 48 파일 체크섬) + 심볼 아카이브 (PDB 14).
- `tools/test_consumer.cmake`: 체크섬 확인, 소스 미포함 확인, 외부 소비자 Debug · Release 빌드 · 실행 통과.
- 소비자 도구: PACKAGE (file:// 잠금 파일 · 캐시 · SHA-256) · SYSTEM · SOURCE 세 모드 모두 같은 소비자 빌드 · 실행 통과.

**검증하지 못한 것**
- Linux · macOS 빌드 · 실행 (이 기계에 GCC/Clang 없음). CI 워크플로는 원격에서 아직 돌지 않았다.
- 추출 전후 성능 비교 (기준 벤치 없음).
- Sandbox 통합 (Phase 5) 전체.

**남은 일** → docs/roadmap/ROADMAP.md, docs/MIGRATION.md 3장.

### 벤치마크 첫 측정 (`benchmarks/`, Release, 같은 기계, 2026-12-08)

이번 측정은 Axiontela 자체의 기준선일 뿐이다. Sandbox 원본과 같은 조건에서 비교한 결과는 아직 없다.
두 번 실행 사이에 최대 약 2배 차이가 났다 (전원 · 클럭 · 백그라운드 부하로 추정 — 고정 환경이 아니다). 그래서 범위로 적는다.

| 항목 | ns/op (실행 1 – 실행 2) |
|---|---|
| fnv1a64 (64 B) | 27.8 – 62.7 |
| sha256 (64 B) | 318 – 510 |
| CounterRng::nextU64 | 1.05 – 1.30 |
| ByteWriter varU + reader | 3.4 – 8.6 |
| SmallVector<int,8> push ×8 | 3.5 – 4.4 |
| utf16::fromUtf8 (64 B) | 75 – 171 |
| log::debug (레벨 꺼짐) | 2.0 – 3.4 |
| JobSystem submit+wait (Worker 4) | 172 – 302 |

다음 일: 반복 측정 · 중앙값 · CPU 고정 실행 방법을 정한 뒤 같은 벤치를 Sandbox `sbx::` 코드로 빌드해 비교한다.

## 2026-12-08 — Phase 2 모듈 (Collections · Math 확장, Memory · Threading · Event · Profiling)

**무엇을**
- Collections: `RingBuffer<T,N>` (고정 용량 FIFO · 덮어쓰기), `SparseSet<T>` (u32 키, 연속 값 배열).
- Math: `Vec3` · `Vec4` · `Quat` · `Mat4` (column-major, `inverse` → `std::optional`) · `MathUtil`. `src/math/Mat4.cpp` 때문에 Math 가 STATIC 이 되었다.
- Memory: `Arena` (블록 체인 · mark/rewind), `Pool` · `ObjectPool` (프리 리스트), `TrackingResource` (`std::pmr` 통계). 실패는 nullptr.
- Threading: 스레드 이름 (Windows `SetThreadDescription`, POSIX `pthread_setname_np`) — 첫 플랫폼 분리 구현 (`src/threading/{windows,posix}/`). `SpinLock`, `SpscQueue`.
- Event: `Signal` (emit 중 connect 는 다음 emit 부터 — 실행 중인 `std::function` 이 vector 재할당으로 옮겨지는 미정의 동작을 피하려고 대기 목록에 둔다), `EventQueue` (타입별, 스레드 안전 enqueue).
- Profiling: 스레드별 버퍼 + Chrome Trace JSON. 기본 꺼짐.

**왜**: ROADMAP Phase 2 의 ⬜ 항목. 표준에 있는 것 (`std::pmr` · `std::thread` · `std::mutex`) 은 다시 만들지 않고 그 위에 얹었다.

**검증**: Windows MSVC 19.44 Debug · Release 에서 ctest 17/17 (ModuleDependencies 포함). MSVC C4324 (캐시 라인 정렬 채움) 는 `SpscQueue` 안에서만 끈다.
Linux · macOS 는 CI 결과를 보고 ROADMAP 플랫폼 표에 적는다 — 아직 검증 전.

**남은 일**: [계획] Threading affinity, Mat3, Phase 3 (System · Plugin · BitStream · UUID · Timer).

## 2026-12-09 — Phase 3 (System · Plugin · BitStream · UUID · Timer/FramePacer)

**무엇을**
- System 모듈: CPU (CPUID · 운영체제 토폴로지) · 물리 메모리 · 프로세스 RSS. `src/system/{windows,linux,macos}/`.
- Plugin 모듈: `DynamicLibrary` (LoadLibraryExW / dlopen RAII), C 설명자 `axiontela_plugin_descriptor` + ABI · API 버전 검사 (`loadPlugin`).
  테스트용 MODULE 라이브러리 `tests/plugin/test_plugin_module.cpp` 를 빌드해 실제로 불러온다.
- Utility `Uuid` (v4 · 파싱 · 결정론 `fromRandomBits`), Serialization `BitWriter/BitReader` (새 형식 — ByteStream 동결과 무관), Time `FramePacer` · `FixedTimestep` · `Timer`.
- CI: `--no-install-recommends` 로 빠진 `libclang-rt-19-dev` 를 sanitizer 잡에 명시.

**검증**: Windows MSVC Debug · Release ctest 19/19. `cpuInfo` 가 실제 CPU (i7-14700K, 28 논리 / 20 물리, 64 B 라인) 를 읽는 것 확인.
CI (fcb30ef): linux-clang 빌드 · 테스트 통과 — Phase 2 모듈의 첫 Linux 실행 검증. linux-gcc · macOS 는 결과 대기.

**남은 일**: Linux · macOS 의 System · Plugin 실행 결과 확인. Axiontela 자체 동적 라이브러리 빌드 [계획].

## 2026-12-09 — Phase 4 (ABI 태그 · 플랫폼 분리 · 동적 라이브러리)

**무엇을**
- ABI: `Version.hpp` 에 `AXIONTELA_ABI_NAMESPACE` (= `abi_v0_1`). 모든 헤더 · 소스의 `namespace axiontela… {` 를
  `namespace axiontela::inline AXIONTELA_ABI_NAMESPACE… {` 로 기계적으로 바꿨다 (C++20 nested inline namespace). 사용자 코드는 그대로 `axiontela::`.
  Version.hpp 를 직접 · 간접으로 include 하지 않던 헤더 4 개 (Assert · Log · AppPaths · Console) 에 include 추가.
  동결 코드는 이름공간만 바뀌고 동작 · 인코딩은 그대로 — 동결 단언 테스트 통과.
- Platform: `Process` · `Console` · `AppPaths` 의 `_WIN32` 분기를 awk 로 풀어 `src/platform/{windows,posix}/` 로 나눴다 (코드 변경 없음, `__APPLE__` 분기는 posix 안에 남김).
- 동적 라이브러리: `BUILD_SHARED_LIBS=ON` 허용. Windows 는 `CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS`, 실행 파일 · DLL 을 `bin/` 에 모은다. CI `shared` 잡 (Linux GCC) 추가.
- CI: clang-tidy 가 Linux 에서 windows/macos 소스를 건너뛰게 했다.

**검증**: Windows MSVC 정적 Debug 19/19, 동적 (`build/windows-msvc-shared`) Debug 19/19 — 모듈 DLL 13 개 생성.
Linux · macOS 는 이번 커밋의 CI 로 확인한다 (플랫폼 분리 · ABI 이름공간이 POSIX 에서 컴파일되는지).

**남은 일**: GitHub Release (첫 태그 — 사용자 확인 뒤), 동적 바이너리 패키지 [계획].

## 2026-12-09 — Phase 5 시작 (Sandbox 통합 브랜치)

**무엇을**: Sandbox 저장소에 worktree `../Sandbox-axiontela` + 브랜치 `feature/axiontela-integration` (master 에서). master 체크아웃은 건드리지 않았다.
foundation 범용 헤더 17 개를 `#if SBX_USE_AXIONTELA` 로 감싸 Axiontela 로 전달 (이름별 using 선언 — `using namespace` 는 충돌 위험).
원래 구현은 `#else` 에 그대로 두고 옵션 기본값은 OFF. 커밋 0ae1cf9 (로컬, push 안 함).

**검증**: 헤더 API 를 기계적으로 비교 (이름공간 · 매크로 정규화 뒤 diff) — 다른 곳은 Error (kLastErrorCode) · FixedString (ContentId) · Console/AppPaths (이름공간 · userConfigDir 인자) 뿐이었고 전달 헤더에서 맞췄다.
ON 에서 SandboxFoundation · SandboxCore · SandboxNetwork 빌드 통과 (전방 선언 1 곳 수정).

**막힌 것**: Sandbox 전체 빌드는 약 9 GB 가 필요한데 D: 가 가득 찼다 (테스트 실행 중 "No space left on device" → 기준선 결과 무효). 내가 만든 빌드 폴더를 지워 공간을 되돌렸다.
전체 SandboxTests · 결정론 리플레이 비교는 공간을 확보한 뒤 (또는 다른 드라이브에 빌드 폴더를 두고) 다시 한다.

## 2026-12-09 — Phase 5 검증 (Sandbox 전체 테스트, E: 드라이브)

Sandbox 통합 브랜치를 `E:\axiontela-verify\sandbox-{off,on}` 에 Windows MSVC Debug 로 두 번 빌드했다 (D: 공간 부족).
- OFF (master 와 같은 코드) · ON (Axiontela 링크) 모두 CTest 139/140, 테스트별 결과가 같다. 결정론 골든 · 리플레이 (`det_*`) 통과. 컴파일 경고 수 같음.
- 공통 실패 `project_doctor`: 이 PC 의 패키지 캐시가 앱 LocalCache 로 리디렉션되어 `sbx install` 의 '..' 경로 검사에 걸린다 — 환경 문제, 변경과 무관.
- Sandbox 쪽 기록: 그 브랜치의 DEVELOPMENT_LOG (커밋 e1ab520). push 는 하지 않았다.

## 2026-12-09 — v0.1.0 릴리스 (draft) · Sandbox 를 바이너리 패키지로

- 태그 `v0.1.0` (f477dc1) → CI 전 잡 통과 (macOS 포함) → draft release: windows-x64-msvc (.zip + symbols) · linux-x64-gnu · macos-arm64-appleclang (.tar.gz), 각 `.sha256`. 받은 뒤 체크섬 일치 확인.
- Sandbox 통합 브랜치: 잠금 파일에 v0.1.0 URL · SHA-256, `SBX_AXIONTELA_MODE` 기본 PACKAGE (1157d83, push).
- 검증: ON + PACKAGE 로 Sandbox 전체 빌드 · CTest — OFF 기준선과 테스트별 결과 같음, 패키지 lib 링크 확인. draft 라 https 대신 아카이브를 캐시에 미리 넣었다.
- 문서: DEPENDENCIES 의 잠금 파일 예시 플랫폼 키를 실제 값 `linux-x64-gnu` 로 고쳤다 (GCC 의 CMAKE_CXX_COMPILER_ID = GNU).
- 남은 일: 릴리스 공개 (사용자), 공개 뒤 https 다운로드 검증.

## 2026-12-09 — v0.1.0 공개 · https 다운로드 검증

- 릴리스 v0.1.0 공개 (draft → published). 공개 직후 asset URL 이 잠깐 404 였다가 200 (CDN 반영 지연).
- Sandbox 통합 브랜치를 빈 캐시 (`AXIONTELA_CACHE_DIR=E:/axiontela-verify/cache-https`) 로 구성: https 다운로드 → SHA-256 확인 → 압축 풀기 → `find_package(Axiontela 0.1.0 EXACT)`.
- 받은 패키지의 lib 로 Sandbox 전체 빌드, CTest 139/140 — OFF 기준선과 테스트별 결과 같음 (실패 1 은 환경 문제 `project_doctor`).
- 남은 일: Linux · macOS 에서 PACKAGE 모드 소비 (Sandbox CI 에 ON 잡), ON 기본값 결정.

## 2026-12-09 — Sandbox master 병합

- PR blackvrice/Sandbox#4 (`feature/axiontela-integration` → master): Sandbox CI windows-msvc (Debug · RelWithDebInfo 빌드 · 테스트) · server-only 통과 (Linux · macOS 잡은 Sandbox 정책상 꺼져 있다) → merge commit c888949.
- `SBX_USE_AXIONTELA` 기본 OFF 이므로 master 의 기본 빌드 동작은 바뀌지 않는다. ON 으로 쓰면 v0.1.0 바이너리 패키지를 받아 쓴다.

## 2026-12-15 — v0.1.1 Foundation Stabilization

**무엇을**
- v0.1.0 → v1.0.0 통합 버전 로드맵 작성 (`docs/roadmap/VERSION_ROADMAP.md`), 브랜치 `dev/v0.1.1` 생성.
- 18개 기존 모듈 전수 감사 및 ABI(`abi_v0_1`) · 동결 요소 호환을 유지하며 경계 조건 · 정수 오버플로 · UB · 메모리/핸들 누수 · 경쟁 상태 버그 일괄 수정 (`CHANGELOG.md` 참조).
- 14개 단위 테스트 파일에 회귀 테스트 케이스 보강.
- `README.md`, `docs/API.md`의 구식 설명을 실제 18개 모듈 · CI 검증 현황 · 동적 라이브러리 지원에 맞게 일치화.
- Release 벤치마크 5회 반복 측정 기준선 확립 (`docs/performance/BENCHMARK_RESULTS.md`).

**검증 (Windows 11 x64, MSVC 19.44.35228, Ninja Multi-Config)**
- `windows-msvc` Debug · Release: 빌드 경고 0 (`/W4 /WX`), ctest 19/19 통과 (ModuleDependencies 포함).
- `windows-msvc-asan` Debug: 빌드 경고 0, ctest 19/19 통과.
- `BUILD_SHARED_LIBS=ON` (`build/windows-msvc-shared`) Debug: 빌드 경고 0, ctest 19/19 통과.
- 바이너리 패키지 `Axiontela-0.1.1-windows-x64-msvc.zip` (7.29 MiB, 26 libs) + 심볼 아카이브 (4.62 MiB) 생성, 82개 파일 체크섬 검증 및 `tools/test_consumer.cmake` 외부 소비자 Debug · Release 빌드 · 실행 통과.

**검증하지 못한 것**
- Linux (GCC/Clang, ASan+UBSan, TSan) · macOS (Apple Clang) 실기/CI 실행 (원격 push 전이므로 CI 미실행).

**남은 일**
- v0.1.1 커밋 검토 및 사용자 승인 후 push / 릴리스 준비.
- 다음 버전: **v0.2.0 — Memory & Collections** (`docs/roadmap/VERSION_ROADMAP.md`).

## 2026-12-15 — v0.2.0 Memory & Collections

**무엇을**
- 브랜치 `dev/v0.2.0` (`dev/v0.1.1` 기반), 프로젝트 버전 `0.2.0` (`abi_v0_2`).
- Memory 확장: `Alignment` 확장(`alignDown`/`alignOffset`/`alignedAlloc`/`alignedFree`), `LinearAllocator` · `StackAllocator` · `ScratchAllocator` · `threadScratchArena()`, `FreeListAllocator`(분할·병합·단편화 측정), `SlabAllocator` + `SlabResource`(16B~2048B 8클래스, 플랫폼 일관 64B 정렬), `PageAllocator`(Windows `VirtualAlloc` · POSIX `mmap`), `ArenaResource`, `Pool` 통계, `ScopedAllocationTag` 태깅 및 `BudgetResource` 예산 제한.
- Collections 확장: `StaticVector`, `FlatMap`, `FlatSet`, `SlotMap`(`Handle<Tag>` 연동), `StableVector`, `DynamicBitSet`, `FreeList`, `IntrusiveList`, `FixedString` 개선, `SparseSet::shrinkToFit`.
- 단위 테스트 `test_memory_v2.cpp` · `test_collections_v2.cpp` 추가 및 벤치마크 3종(`SlabAllocator`, `FlatMap`, `SlotMap`) 추가.

**검증 (Windows 11 x64, MSVC 19.44.35228, Ninja Multi-Config)**
- `windows-msvc` Debug · Release: 빌드 경고 0 (`/W4 /WX`), ctest 19/19 통과 (ModuleDependencies 포함).
- `windows-msvc-asan` Debug: 빌드 경고 0, ctest 19/19 통과.
- `BUILD_SHARED_LIBS=ON` Debug: 빌드 경고 0, ctest 19/19 통과.
- 벤치마크 5회 반복 측정 (`docs/performance/BENCHMARK_RESULTS.md`): 기존 항목 회귀 없음, `SlabAllocator 64B` 6.69 ns/op, `FlatMap(64)` 6.80 ns/op, `SlotMap` 14.69 ns/op.
- 바이너리 패키지 `Axiontela-0.2.0-windows-x64-msvc.zip` (7.85 MiB, 26 libs) + 심볼 아카이브 (5.06 MiB) 생성, 94개 파일 체크섬 검증 및 `tools/test_consumer.cmake` 외부 소비자 Debug · Release 빌드 · 실행 통과.

**검증하지 못한 것**
- Linux (GCC/Clang, ASan+UBSan, TSan) · macOS (Apple Clang) 실기/CI 실행 (`src/memory/posix/PageAllocator.cpp` 포함, 원격 push 전).

**남은 일**
- 다음 버전: **v0.3.0 — Threading & Task System** (`docs/roadmap/VERSION_ROADMAP.md`).

## 2026-12-15 — v0.3.0 Threading & Task System

**무엇을**
- 브랜치 `dev/v0.3.0` (`dev/v0.2.0` 기반), 프로젝트 버전 `0.3.0` (`abi_v0_3`).
- Threading 확장: CPU Affinity(`SetThreadAffinityMask`/`pthread_setaffinity_np`, macOS `Unsupported`), Thread Priority, `currentThreadId()`, `SpinLock` 하이브리드 백오프(`atomic::wait`), `AtomicEvent`, `MpscQueue` · `MpmcQueue` · `BoundedQueue`.
- Task 확장: `JobSystem` Work Stealing + `TaskPriority` + `ExecutionMode::Deterministic` + `shutdown()` + 중첩 `JobGroup::wait()` work-helping(테스트에서 스레드 풀 기아 데드락을 검출·해결), `parallelReduce`/`parallelTransform`, `TaskHandle<T>`/Continuation/Timeout/Cancellation, `TaskGraph` DAG.
- 단위/동시성 테스트 `test_threading_v3.cpp` · `test_task_v3.cpp` 및 `MpmcQueue` 벤치마크 추가.

**검증 (Windows 11 x64, MSVC 19.44.35228, Ninja Multi-Config)**
- `windows-msvc` Debug · Release: 빌드 경고 0 (`/W4 /WX`), ctest 19/19 통과 (ModuleDependencies 포함).
- `windows-msvc-asan` Debug: 빌드 경고 0, ctest 19/19 통과.
- `BUILD_SHARED_LIBS=ON` Debug: 빌드 경고 0, ctest 19/19 통과.
- 벤치마크 5회 반복 측정 (`docs/performance/BENCHMARK_RESULTS.md`): `MpmcQueue<u64> tryPush+tryPop` 12.71 ns/op.
- 바이너리 패키지 `Axiontela-0.3.0-windows-x64-msvc.zip` (7.95 MiB, 26 libs) + 심볼 아카이브 (5.33 MiB) 생성, 체크섬 검증 및 `tools/test_consumer.cmake` 외부 소비자 Debug · Release 빌드 · 실행 통과.

**검증하지 못한 것**
- Linux (GCC/Clang, ASan+UBSan, TSan) · macOS (Apple Clang) 실기/CI 실행 (`src/threading/posix/ThreadName.cpp` 확장 포함, 원격 push 전).

**남은 일**
- 다음 버전: **v0.4.0 — IO & Platform** (`docs/roadmap/VERSION_ROADMAP.md`).

## 2026-12-24 — PIC 기본 빌드 · macOS 스레드 우선순위 수정

**무엇을 · 왜**
- 정적 라이브러리를 기본으로 PIC 로 빌드한다. 공개된 Linux 0.1.0 패키지는 PIC 가 아니라 Computoryta · Semantoryta 의 공유 라이브러리에 링크할 수 없었다.
- macOS `setCurrentThreadPriority` 가 `setpriority(PRIO_PROCESS, 0)` 으로 프로세스 전체를 바꾸던 것을 `pthread_setschedparam` 으로 바꿨다 (호출한 스레드만).
- CI 의 TSan 이 찾은 기존 경합 수정: 워커 안의 중첩 `JobGroup::wait()` 와 `TaskGraph::run()` 이 마지막 작업이 뮤텍스를 놓기 전에 돌아와, 호출자가 파괴한 객체를 건드릴 수 있었다.
- 테스트: 스레드 하나의 우선순위를 낮춰도 나머지가 그대로인지 (POSIX), 소비자의 공유 라이브러리에 패키지를 링크하는지 (`tests/consumer/shared.cpp`).

**검증 (Windows 11 x64, MSVC 19.44)**
- `windows-msvc` Debug · Release ctest 19/19, 패키지 + `tools/test_consumer.cmake` 통과. 바뀐 POSIX 코드는 로컬에서 돌릴 수 없어 CI (Linux · macOS) 로 확인한다.

**남은 일**
- 0.3.1 로 릴리스한다 (2026-12-25, 태그 CI 가 Windows · Linux · macOS 패키지를 만든다). 의존 SDK 의 잠금 파일 갱신은 각 저장소에서.
