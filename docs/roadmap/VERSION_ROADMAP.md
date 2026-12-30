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

### v0.4.0 — Minimal IO, Time, Text & Random Hardening (✅ 완료 — 2026-12-30)
- [x] **IO**: `BufferedReader` (`BufferedStream.hpp`) + `MemoryStream.hpp` 연동
- [x] **Time**: 단조 시계 기반 `Deadline` (`Deadline.hpp`)
- [x] **Random**: OS CSPRNG `SecureRandom` (`BCryptGenRandom` / `arc4random_buf` / `getrandom`, 동결 `CounterRng` 분리)
- [x] **Text**: 엄격한 RFC 3629 UTF-8 검증 및 `utf32::fromUtf8`/`toUtf8` (`Utf32.hpp`)

### v0.5.0 — Math Core, Diagnostics Sink, Plugin Registry & Task Bridge (✅ 완료 — 2026-12-30)
- [x] **Math**: `Aabb2`/`Aabb3` (`Aabb.hpp`), `Mat3` (`Mat3.hpp`) 기본형 완성 (**↪️ 고급 연산은 `Mathoryta`/`Computoryta` 위임**)
- [x] **Diagnostics**: 스레드 안전 `RingBufferLogSink` (`LogSink.hpp`)
- [x] **Plugin**: `PluginRegistry` 의존성 위상 정렬 및 순환/API 버전 검사 (`PluginRegistry.hpp`)
- [x] **Task**: `IExecutorHook` & `JobSystemExecutorAdapter` (`ExecutorBridge.hpp`)

### v0.6.0 — C11 ABI (`Axiontela::C`) & SPDX SBOM Packaging (✅ 완료 — 2026-12-30)
- [x] **C11 ABI**: `include/axiontela/axiontela_c.h` + `axiontela_c` 공유 라이브러리(`Axiontela::C`) + 순수 C11 테스트(`CAbi`)
- [x] **Packaging**: SPDX 2.3 SBOM (`sbom.spdx.json`) 자동 생성 추가

### v0.9.0 RC — API/ABI Freeze Audit & Full Matrix Verification (✅ 완료 — 2026-12-30)
- [x] 전 공개 헤더 자기 완결성(`axiontela_header_check`) 자동 컴파일 게이트 추가
- [x] Static Release / Static Debug / ASan(`RelWithDebInfo`) / Shared(`BUILD_SHARED_LIBS=ON`) 4종 매트릭스 20/20 PASS

### v1.0.0 GA — SemVer 1.x ABI Freeze & Stable Release (✅ 완료 — 2026-12-30)
- [x] `inline namespace abi_v1` + `SameMajorVersion` SemVer 1.x 바이너리 호환 정책 확정
- [x] 공식 바이너리 패키지(`Axiontela-1.0.0-windows-x64-msvc.zip` + `-symbols.zip` + `sbom.spdx.json` + `.sha256`) 생성 및 20/20 Debug/Release 검증 완료

---

## 3. 동결 요소 보호 규칙

다음 항목은 Sandbox 및 하위 호환성을 위해 임의로 변경하지 않는다:
- `utility/Fnv1a.hpp` 해시 출력
- `random/CounterRng.hpp` 수열 출력
- `serialization/ByteStream.hpp` LEB128/zigzag/LE/IEEE 인코딩
- `base/Error.hpp` 기존 `ErrorCode` 열거형 값
- `tests/unit/test_{hash,random,serialization}.cpp` 동결 단언
