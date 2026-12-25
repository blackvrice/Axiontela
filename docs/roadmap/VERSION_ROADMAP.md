# Axiontela Core SDK — 버전별 개발 로드맵 (v0.1.0 → v1.0.0)

> 마지막 갱신: 2026-12-25  
> 표기: ✅ 완료 (검증 근거 있음) · 🟡 부분 구현 / 진행 중 · ⬜ 미착수 · ↪️ 전문 형제 SDK 위임 (Thin Core 정책) · [계획] 설계 단계

Axiontela는 특정 게임 엔진이나 애플리케이션에 종속되지 않는 최하위 범용 C++23 Foundation SDK이다.  
25개 SDK 생태계 확장에 따라 **"Thin Core + Composable SDKs"** 원칙을 적용한다:
- **Axiontela 책임**: 공용 기본 타입, `Result`/`Error`, 메모리 할당자/컨테이너, 최소 기본 IO/Math/Text/Time/Random, Event, 경량 Profiling Hook, Plugin, Work-Stealing `JobSystem`.
- **전문 형제 SDK 위임 (중복 구현 금지)**:
  - OS 플랫폼·파일 감시·프로세스·하드웨어/전원 → **`Platformoryta`**
  - 고급 수학·선형대수·기하·통계 → **`Mathoryta`**
  - SIMD 런타임 디스패치·GPU Compute → **`Computoryta`**
  - 무의존 `IExecutor` 스케줄링 → **`Taskoryta`** (브리지 어댑터로 단일 스레드풀 공유)
  - 성능 수집·집계·분석·HTML/Chrome Trace 리포트 → **`Profiloryta`**
  - 압축·아카이브·임베디드 DB·이미지·스프라이트·타일맵 → **`Compressoryta` · `Archivoryta` · `Datoryta` · `Imagoryta` · `Spriteryta` · `Tiloryta`**
- **도메인 상위 SDK**: 직렬화(`Serivexa`), 네트워크(`Nexoryta`), ECS(`Cytoryta`), 물리(`Dynamoryta`), 에셋(`Thesoryta`), 오디오(`Sonoryta`), 입력(`Afferoryta`), 애니메이션(`Kinetoryta`), 스크립트(`Semantoryta`), 내비게이션(`Navoryta`), AI(`Cognoryta`), 렌더링(`Graphoryta`), UI(`Interforyta`).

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

### v0.3.1 — Cross-platform Threading & PIC Stabilization (✅ 완료 — 2026-12-25)
> Patch 버전 — ABI(`abi_v0_3`) 완전 호환 유지.
- [x] macOS 호출 스레드 단위 우선순위 설정 수정 (`src/threading/posix/ThreadName.cpp`)
- [x] Linux 정적 라이브러리 PIC(`CMAKE_POSITION_INDEPENDENT_CODE`) 빌드 지원 및 공유 라이브러리 소비자 테스트 추가
- [x] `JobGroup::wait()` / `TaskGraph::run()` 종료 직후 레이스 컨디션 수정 (TSan 검증)
- [x] Windows x64 MSVC Debug/Release 19/19 통과 및 바이너리 패키지(`Axiontela-0.3.1-windows-x64-msvc.zip`) 생성

### v0.4.0 — Minimal IO, Text & Utility Hardening (⬜ 미착수 · Thin Core 재조정)
- **IO (최소 기반)**: Buffered/Memory Stream, 대용량 파일 안정성, 원자적 교체 보강
- **↪️ Platformoryta 위임**: File/Directory Watcher, Memory Mapped File, 파일 잠금, 고급 Process/Pipe/IPC, 표준 경로 16종, 전원·하드웨어 정보
- **Utility / Text / Time / Random**: `CRC32/CRC32C`, UTF-8/16/32 검증·파싱 보강, `Deadline`/`Timeout`, OS Secure Random 분리 (동결 항목 `Fnv1a`·`CounterRng`·`ByteStream` 보존)

### v0.5.0 — Math Core, Diagnostics Hook & Plugin (⬜ 미착수 · Thin Core 재조정)
- **Math (기본형)**: `Vec2/3/4`, `Mat3/4`, `Quat`, `AABB` 정밀도·편의 보강
- **↪️ Mathoryta / Computoryta 위임**: 고급 선형대수·분해·통계(`Mathoryta`), SIMD 런타임 디스패치·GPU Compute(`Computoryta`)
- **Diagnostics / Event / Profiling**: 경량 구조화 로그 Sink, Deferred Event, Profiling Hook 인터페이스 유지 (**↪️ 고급 수집·분석·HTML 리포트는 `Profiloryta` 위임**)
- **Task 상호운용**: `Taskoryta::IExecutor` 브리지 어댑터 제공으로 단일 워커 스레드풀 공유 표준화
- **Plugin**: `DynamicLibrary`/Registry/Dependency/API 버전 검사 보강

### v0.6.0 — Packaging, C ABI & Cross-platform Stabilization (⬜ 미착수)
- **Packaging**: `SameMinorVersion` (`0.x` ABI 태그 일치) 패키지 호환 정책 정착 (패치 업그레이드 시 `EXACT` 제약 해소), SPDX SBOM · 체크섬 · 멀티플랫폼 아티팩트
- **C ABI**: Opaque Handle · Error Code · Alloc/Free · ABI Version Query (`axiontela_c`)
- **Cross-platform**: Windows x64/ARM64, Linux x64/ARM64, macOS ARM64/x64 CI 매트릭스 완성

### v0.9.0 ~ v1.0.0 — API/ABI Freeze & Stable Release (⬜ 미착수)
- 공개 API/네이밍/Deprecated 최종 정리, Header Self-containment, Fuzz/Stress/Sanitizer(ASan/UBSan/TSan) 100% 통과, 25-SDK 통합 및 `Sandbox` 제품 연동 검증 후 SemVer 엄격 적용

---

## 3. 동결 요소 보호 규칙

다음 항목은 Sandbox 및 하위 호환성을 위해 임의로 변경하지 않는다:
- `utility/Fnv1a.hpp` 해시 출력
- `random/CounterRng.hpp` 수열 출력
- `serialization/ByteStream.hpp` LEB128/zigzag/LE/IEEE 인코딩
- `base/Error.hpp` 기존 `ErrorCode` 열거형 값
- `tests/unit/test_{hash,random,serialization}.cpp` 동결 단언
