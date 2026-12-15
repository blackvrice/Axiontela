# Axiontela Core SDK — 버전별 개발 로드맵 (v0.1.0 → v1.0.0)

> 마지막 갱신: 2026-12-15  
> 표기: ✅ 완료 (검증 근거 있음) · 🟡 부분 구현 / 진행 중 · ⬜ 미착수 · [계획] 설계 단계

Axiontela는 특정 게임 엔진이나 애플리케이션에 종속되지 않는 최하위 범용 C++23 Foundation SDK이다.  
고수준 기능(직렬화 포맷 `Serivexa`, 네트워크 `Nexoryta`, ECS `Cytoryta`, 물리 `Dynamoryta`, 에셋 `Thesoryta`, 오디오 `Sonoryta`, 스크립트 `Semantoryta`, 내비게이션 `Navoryta`, AI `Cognoryta`, 렌더링 `GraphicsSDK`, UI `GraphicsUI`)은 상위 SDK가 담당하며, Axiontela는 순환 의존 없는 공용 기반 계층만 제공한다.

---

## 1. v0.1.0 기준 구현 상태 요약

| 구분 | 항목 |
|---|---|
| **구현 및 검증 완료** | 18개 모듈 (`Base`, `Diagnostics`, `Utility`, `Text`, `Time`, `Math`, `Random`, `Serialization`, `Collections`, `IO`, `Platform`, `Memory`, `Threading`, `Event`, `Profiling`, `Task`, `System`, `Plugin`), CMake 모듈 그래프/의존 검사, inline ABI 네임스페이스(`abi_v0_1`), 정적/동적 라이브러리 빌드, 바이너리 패키지(`tools/package.cmake`, manifest, SHA-256, 심볼 분리), 소비자 의존 도구(`PACKAGE`/`SYSTEM`/`SOURCE`), GitHub Actions CI (Windows MSVC, Linux GCC/Clang, macOS Apple Clang, ASan/UBSan, TSan, clang-tidy, shared) |
| **부분 구현 / 보강 필요** | 동적 라이브러리 바이너리 패키지, 벤치마크 반복 측정 기준선(중앙값/통계), Windows ARM64 / Linux ARM64 / macOS x64 실기·CI 빌드 검증, Sandbox `CounterRng`·`ByteStream`·`Process` 전달 |
| **문서 불일치 (v0.1.1 수정 대상)** | `README.md`의 12모듈 표 및 "계획된 모듈" 문구, `docs/API.md`의 구식 플랫폼 검증/동적 라이브러리 문구 |
| **다른 SDK 책임** | 고수준 객체 직렬화/압축(`Serivexa`), 네트워크(`Nexoryta`), ECS(`Cytoryta`), 물리(`Dynamoryta`), 에셋(`Thesoryta`), 오디오(`Sonoryta`), 스크립트(`Semantoryta`), 경로 탐색(`Navoryta`), AI(`Cognoryta`), GPU 렌더링/프로파일링(`GraphicsSDK`), GUI(`GraphicsUI`) |

---

## 2. 버전별 개발 계획

### v0.1.1 — Foundation Stabilization (✅ 완료 — 2026-12-15)
> Patch 버전 — ABI(`abi_v0_1`) 및 API 완전 호환 유지. 신규 대규모 기능 추가 없음.

- [x] 18개 기존 모듈 정밀 검토 (오류·경계 조건, 메모리 누수, 정수 오버플로, UB, 멀티스레드 경쟁 상태)
- [x] 발견된 버그 및 경계 조건 결함 수정
- [x] `README.md`, `docs/API.md` 등 공개 API 문서와 실제 구현 일치화
- [x] 기존 단위 테스트 보강 (경계 조건, 오버플로, 동시성/경쟁 조건, 오류 경로)
- [x] 성능 벤치마크 반복 측정 및 기준선 확립 (`docs/performance/BENCHMARK_RESULTS.md`)
- [x] Debug / Release / ASan / Shared 빌드 및 `ctest` 전체 통과 (Windows MSVC 로컬 19/19)
- [x] 바이너리 패키지 생성, SHA-256 체크섬 검증, 소비자 프로젝트 재검증
- [x] `CHANGELOG.md`, `DEVELOPMENT_LOG.md`, `SOURCE_MAP.md` 갱신

### v0.2.0 — Memory & Collections (✅ 완료 — 2026-12-15)
- **Memory**: `Alignment` 확장(`alignDown`/`alignOffset`/`alignedAlloc`/`alignedFree`), `ArenaResource`(`std::pmr`), `LinearAllocator`/`StackAllocator`/`ScratchAllocator`/`threadScratchArena()`, `Pool`/`ObjectPool` 통계 보강, `FreeListAllocator`(분할·병합·단편화 측정), `SlabAllocator`/`SlabResource`, `PageAllocator`(Windows `VirtualAlloc` · POSIX `mmap`), `ScopedAllocationTag` 태깅 통계, `BudgetResource` 예산 강제
- **Collections**: `StaticVector`, `FlatMap`, `FlatSet`, `SlotMap`(`Handle<Tag>` 세대 핸들 연동), `StableVector`, `DynamicBitSet`, `FreeList`, `IntrusiveList`, `FixedString` 개선(`append`/`clear`/`startsWith`/`endsWith`/`c_str`/`<=>`/`std::hash`), `SparseSet::shrinkToFit`
- 복사/이동/수명/정렬/할당 실패/예외 안전성 검증 완료 (Windows MSVC Debug/Release/ASan/Shared 19/19, 패키지 · 소비자 검증 통과)

### v0.3.0 — Threading & Task System (✅ 완료 — 2026-12-15)
- **Threading**: CPU Affinity(`setCurrentThreadAffinity`), Thread Priority(`setCurrentThreadPriority`), `currentThreadId()`, `SpinLock` 하이브리드 백오프(`cpuRelax`/`yield`/`atomic::wait`), `AtomicEvent`, `SpscQueue` 개선, `MpscQueue`(lock-free), `MpmcQueue`(Vyukov lock-free 링), `BoundedQueue`(블로킹·타임아웃·`close()`)
- **Task**: `JobSystem` Work Stealing + `TaskPriority` + `ExecutionMode::Deterministic` + `shutdown()` 우아한 종료 + 워커 중첩 `JobGroup::wait()` work-helping, `parallelReduce` · `parallelTransform`, `TaskHandle<T>` / `scheduleTask` / `.then()` Continuation / `waitFor` 타임아웃, `CancellationSource`/`CancellationToken`, `TaskGraph` DAG(순환 검출 · 병렬/결정론 실행)
- Windows MSVC Debug/Release/ASan/Shared 19/19, 패키지 · 소비자 검증 완료 (코루틴 연동은 상위 비동기 요구에 따라 v0.13 전 검토)

### v0.4.0 — IO & Platform (⬜ 미착수)
- **IO**: File Reader/Writer, Buffered/Binary/Text/Memory Stream, Memory Mapped File, File/Directory Watcher, Directory Enumeration, Temporary File/Directory, Atomic File Replacement 개선, 대용량 파일, 비동기 파일 작업, 접근 권한/오류 처리
- **Platform**: Process Management/Execution/Environment/StdIO 개선, Shared Memory, Named Pipe, IPC 기반, Environment Variables, Application Paths, OS Error Mapping, Platform Capabilities

### v0.5.0 — Math & SIMD (⬜ 미착수)
- **Math**: Vec2/3/4 개선, 정수 벡터 확장, Mat2/Mat3/Mat4, Quaternion, Transform, Scalar/Angle/Interpolation/Numerical/Float Comparison, AABB 및 기본 기하학
- **SIMD**: Scalar Fallback, SSE2/SSE4.1/AVX2/ARM NEON (AVX-512 검토), CPU Feature Detection, Runtime Dispatch, Vectorized Math/Memory, Scalar 대비 정확성·성능 비교, 결정론 모드 관리

### v0.6.0 — Utility, Text, Time & Random (⬜ 미착수)
- **Utility**: FNV-1a(동결), SHA-256 검토, CRC32/CRC32C, 비암호화 해시, UUID/SemVer 개선, Endian/Bit/Checked Arithmetic/Scope Guard/컴파일타임 유틸리티
- **Text**: UTF-8/UTF-16 검증, UTF-32 변환, Code Point 처리, Search/Split/Trim/Replace, Formatting 보조, String Builder, Text/Number Parsing
- **Time**: Monotonic Clock, High Resolution Timer, FramePacer/FixedTimestep 개선, Deadline/Timeout
- **Random**: CounterRng(동결), 범용 분포, Seed Management, Random Stream, Deterministic Random, OS Secure Random(분리)

### v0.7.0 — Diagnostics, Event & Profiling (⬜ 미착수)
- **Diagnostics**: Structured Logging, Category/Level/Filtering, Async Logging, File/Console/Custom Sink, Log Rotation, Stack Trace, Crash Reporting 기반, Error Context, Source Location, Sensitive Data Redaction
- **Event**: Signal/ScopedConnection 개선, Event Dispatcher, Thread-safe Event Queue, Subscription 관리, Deferred Event, Lifetime 검증
- **Profiling**: CPU/Thread/Task/Memory Allocation Profiling, Performance Counter, Runtime Statistics, Chrome Trace Export, Session/Marker (비활성 Release 오버헤드 최소화)

### v0.8.0 — System & Plugin (⬜ 미착수)
- **System**: CPU Info/Feature/Topology/Cache/NUMA, Memory/Process Memory, Disk Info, System Uptime, Process/System CPU Usage, Power Info, Hardware Capability
- **Plugin**: DynamicLibrary/Descriptor 개선, Plugin Registry/Lifecycle/Dependency/Version Compatibility/Discovery/Load-Unload/Failure Recovery, API Versioning, C ABI Plugin Interface, 안전한 Hot Reload 기반

### v0.9.0 — Dependency & Binary Packaging (⬜ 미착수)
- Static/Shared/Debug/Release/Symbol 패키지, Manifest/Checksum/Signature 검토, Compiler/Arch/ABI/CRT 호환성 검사, Dependency Graph/Transitive Resolution/Conflict Detection, Lock File, Cache, Offline Install, Verification/Diagnostic Tool, CMake Integration 개선 (`PACKAGE`/`SYSTEM`/`SOURCE` 유지)

### v0.10.0 — C ABI & Native Interoperability (⬜ 미착수)
- C-compatible Public API, Opaque Handle, Error Code, Data Structure, Memory Ownership/Alloc/Free, Callback, UTF-8/Pointer+Length, ABI Version Query, Symbol Export Control, FFI Spec, Nova/C#/Rust/Python 바인딩 예제

### v0.11.0 — Cross-platform Expansion (⬜ 미착수)
- 필수: Windows x64/ARM64, Linux x64/ARM64, macOS ARM64 (MSVC, GCC, Clang, Apple Clang)
- 추가 검토: macOS x64, Android ARM64, iOS ARM64, WebAssembly, RISC-V 64

### v0.12.0 — Performance Optimization (⬜ 미착수)
- 할당/메모리/캐시 지역성/False Sharing/Lock Contention/복사/SIMD/분기/멀티코어 확장성/빌드 시간/헤더 의존/바이너리 크기/LTO/PGO 최적화 및 동일 조건 버전별 비교

### v0.13.0 — API & ABI Stabilization (⬜ 미착수)
- 전체 공개 API/네이밍/중복/Deprecated 정리, ABI 변경 분석, Header Self-containment, Fuzz/Stress/Long-running 테스트, 의존 SDK 및 Nova FFI 통합 검증, API Reference/Migration Guide 완성, RC 준비

### v1.0.0 — Stable Release (⬜ 미착수)
- 필수 모듈·플랫폼·테스트·Sanitizer·보안/안정성·API/ABI 정책·바이너리 패키지·문서·LTS·마이그레이션 완료 후 SemVer 엄격 적용

---

## 3. 동결 요소 보호 규칙

다음 항목은 Sandbox 및 하위 호환성을 위해 임의로 변경하지 않는다:
- `utility/Fnv1a.hpp` 해시 출력
- `random/CounterRng.hpp` 수열 출력
- `serialization/ByteStream.hpp` LEB128/zigzag/LE/IEEE 인코딩
- `base/Error.hpp` 기존 `ErrorCode` 열거형 값
- `tests/unit/test_{hash,random,serialization}.cpp` 동결 단언
