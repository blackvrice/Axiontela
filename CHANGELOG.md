# Changelog

## [1.0.2] — 2026-12-30

Runtime Stability & Compatibility Patch — API 및 ABI(`abi_v1`, `AXIONTELA_ABI_TAG="1"`, `AXIONTELA_C_ABI_VERSION=1`, `SameMajorVersion`) 100% 유지.

### Fixed
- **IO / MemoryStream (`MemoryStream.hpp`)**:
  - `MemoryReader::seek()` / `MemoryWriter::seek()`의 signed integer overflow 및 `INT64_MIN` 부호 반전 UB를 `detail::checkedSeek()`로 제거. 잘못된 `SeekOrigin`은 `ErrorCode::InvalidArgument`로 거부하고 실패 시 기존 위치 보존.
  - `MemoryWriter::write()`의 `m_pos + src.size()` 오버플로, `max_size()` 초과, 할당 실패 처리 및 자기 내부 버퍼 입력 시 재할당 포인터 무효화·영역 중첩(`std::memmove`) 방어.
- **IO / BufferedStream (`BufferedStream.hpp`, `MemoryStream.hpp`)**:
  - `BufferedReader::readLine()` 및 `refill()`에서 빈 `SourceFn` 호출 시 `std::bad_function_call` 예외 대신 `ErrorCode::InvalidArgument` 반환.
  - `BufferedReader::readLine()`의 CRLF(`"\r\n"`) 처리 수정 — 개행 문자를 `maxBytes` 길이 계산에서 제외(`"abc\r\n"` + `maxBytes=3` 정상 통과, `bufferCapacity=1` 경계 분할 포함).
  - `SourceFn`이 버퍼 용량 초과 길이를 반환하거나 예외를 던질 때 `ErrorCode::IoError`로 안전 변환.
  - `BufferedWriter::write()` / `flush()`의 빈 `SinkFn` 검사(`ErrorCode::InvalidArgument`), 오버플로 방지 비교, 콜백 예외 `Result` 변환 및 `flush()` 실패 시 버퍼 보존.
- **C11 ABI (`src/ffi/AxiontelaC.cpp`)**:
  - `axiontela_error_string()`에서 `int32_t` → `u16` 절단 전에 `0 <= code <= kLastErrorCode` 범위 검사 추가(`65537` 등 등록 범위 밖 코드는 `"Unknown"` 반환).
  - `axiontela_alloc()` / `axiontela_free()`의 비-2거듭제곱 alignment 방어 및 `axiontela_log_write()`의 범위 밖 로그 레벨 안전 무시.
- **CMake Packaging (`cmake/AxiontelaConfig.cmake.in`, `cmake/AxiontelaInstall.cmake`, `tools/package.cmake`)**:
  - `find_package(Axiontela 1.0 CONFIG REQUIRED COMPONENTS C)` 및 `OPTIONAL_COMPONENTS C` 정상 지원(`Axiontela_C_FOUND` 설정, `AXIONTELA_BUILD_C_SHARED=OFF` 시 올바른 오류/FALSE 반환).
  - `manifest.json`에 `cAbiIncluded`, `cAbiVersion`, 공유 라이브러리(`.dll`/`.so`/`.dylib`) 체크섬 반영.
- **Text (`TextUtil.hpp`)**:
  - `parseDouble()`에 엄격한 ASCII 십진 실수 문법 검증(`detail::isValidDecimalFloat`)을 선행 적용하여 `from_chars` 경로와 `strtod` fallback 경로 간 `+1.5`, `0x1p2`, `NaN`, `Infinity`, 로케일, 128자 초과 입력 동작을 100% 통일.
- **Time (`Deadline.hpp`) & Task (`JobSystem.cpp`)**:
  - `Deadline::fromNow(Duration::max()/min())` 및 `fromMilliseconds(INT64_MAX/MIN)`의 signed overflow UB를 포화 연산으로 제거.
  - `JobSystem::submit()`/`submitDetached()` 빈 작업 안전 무시 및 `runOneTask()` RAII `JobGroup::done()` 보장.

## [1.0.1] — 2026-12-30

Patch 버전 — API 와 ABI 태그 (`abi_v1`, `AXIONTELA_ABI_TAG="1"`) 는 1.0.0 과 100% 동일하다.

### Fixed
- **Consumer Test (`tests/consumer/CMakeLists.txt`)**: `find_package(Axiontela 0.3 ...)`를 `1.0`으로 갱신해 `SameMajorVersion` 호환성 검사 통과.
- **Cross-Platform Warnings (`-Werror=missing-field-initializers`)**: `SecureRandom.cpp`, `Utf32.hpp`, `BufferedStream.hpp`, `MemoryStream.hpp`, `PluginRegistry.hpp`의 2인자 `Error{...}` 초기화를 공식 `makeError(...)` 헬퍼로 통일해 GCC · Clang · AppleClang · `clang-tidy` 빌드 오류 해소.
- **macOS AppleClang (`TextUtil.hpp`)**: `libc++`에서 `std::from_chars(..., double)` 미지원 시 스택 버퍼 기반 `noexcept` `std::strtod` fallback 경로 추가.

## [1.0.0] — 2026-12-30

SemVer 1.x GA — ABI 네임스페이스 `abi_v1` (`AXIONTELA_ABI_TAG="1"`) 및 `SameMajorVersion` 호환성 동결.

### Added
- **IO / Time / Random / Text (v0.4.0)**: `BufferedReader`, `Deadline`, OS CSPRNG `SecureRandom`, 엄격한 RFC 3629 `Utf32`.
- **Math / Diagnostics / Plugin / Task (v0.5.0)**: `Aabb2`/`Aabb3`, `Mat3`, `RingBufferLogSink`, `PluginRegistry`, `IExecutorHook`/`JobSystemExecutorAdapter`.
- **C11 ABI & SBOM (v0.6.0)**: `include/axiontela/axiontela_c.h` (`Axiontela::C` / `axiontela_c`), SPDX 2.3 SBOM 자동 생성.
- **Header Self-Containment Gate (v0.9.0 RC)**: 모든 공개 헤더의 독립 컴파일 검증(`axiontela_header_check`).

## [0.3.1] — 2026-12-25

Patch 버전 — API 와 ABI 태그 (`abi_v0_3`) 는 0.3.0 과 같다.

### Fixed
- **Threading**: macOS 에서 `setCurrentThreadPriority` 가 호출한 스레드가 아니라 프로세스 전체의 nice 값을 바꾸던 문제. 이제 `pthread_setschedparam` 으로 그 스레드만 바꾼다.
- **Task**: 워커 안에서 중첩 `JobGroup::wait()` 가 마지막 `done()` 이 끝나기 전에 돌아와, 파괴된 그룹의 뮤텍스를 건드릴 수 있던 경합. `TaskGraph` 병렬 실행의 같은 경합도 고쳤다.
- **Build**: 정적 라이브러리를 기본으로 PIC 로 빌드한다. 이전 Linux 패키지는 소비자의 공유 라이브러리 (`.so`) 에 링크할 수 없었다. `-DCMAKE_POSITION_INDEPENDENT_CODE=OFF` 로 끌 수 있다.

## [0.3.0] — 2026-12-15

### Added
- **Threading**:
  - `threading/Thread.hpp`: `ThreadPriority`, `setCurrentThreadAffinity(u64)` (Windows · Linux 지원, macOS `Unsupported`), `setCurrentThreadPriority(ThreadPriority)`, `currentThreadId()`.
  - `threading/SpinLock.hpp`: `SpinLock` 3단계 백오프(`cpuRelax` → `yield` → C++20 `atomic::wait`) 및 `AtomicEvent` 추가.
  - `threading/SpscQueue.hpp`: `tryEmplace`, `fullApprox`.
  - `threading/ConcurrentQueue.hpp`: `MpscQueue<T>` (lock-free), `MpmcQueue<T>` (Vyukov bounded lock-free), `BoundedQueue<T>` (블로킹 · 타임아웃 · `close()`).
- **Task**:
  - `task/JobSystem.hpp`: `TaskPriority`, `ExecutionMode::Deterministic`, `submitDetached`, `shutdown()`, `isShuttingDown()`, 워커별 로컬 큐 기반 Work Stealing 및 중첩 `JobGroup::wait()` work-helping(기아 데드락 방지).
  - `task/JobSystem.hpp`: `parallelReduce` (청크 순서 결정론 결합), `parallelTransform`.
  - `task/TaskScheduler.hpp`: `CancellationSource`/`CancellationToken`, `TaskHandle<T>` (`wait`, `waitFor`, `get`, `.then()` Continuation), `scheduleTask`, `TaskGraph` (DAG 의존성 그래프 · Kahn 순환 검출 · 병렬/결정론 실행).

### Changed
- **ABI**: Minor 버전 상승에 따라 ABI 태그가 `abi_v0_2` → `abi_v0_3` (`AXIONTELA_ABI_TAG = "0.3"`)로 갱신됨. 동결 요소 호환성 100% 유지.

## [0.2.0] — 2026-12-15

### Added
- **Memory**:
  - `memory/Alignment.hpp`: `alignDown`, `alignOffset`, `alignedAlloc`, `alignedFree`.
  - `memory/LinearAllocator.hpp`: `LinearAllocator`, `StackAllocator`, `ScratchAllocator`, `threadScratchArena()`.
  - `memory/FreeListAllocator.hpp`: 가변 크기 자유 목록 할당기(First-fit, 인접 빈 블록 병합, `FreeListStats` · `fragmentationRatio()`).
  - `memory/SlabAllocator.hpp`: 8개 크기 클래스(16B~2048B, 최대 64B 정렬) `SlabAllocator` 및 `std::pmr` 어댑터 `SlabResource`.
  - `memory/PageAllocator.hpp`: OS 페이지 단위 할당기 (`VirtualAlloc`/`VirtualFree`, `mmap`/`munmap`).
  - `memory/Arena.hpp`: `std::pmr` 어댑터 `ArenaResource`.
  - `memory/Pool.hpp`: `Pool::capacity()`, `usedBytes()`, `reservedBytes()`, `ObjectPool::capacity()`.
  - `memory/TrackingResource.hpp`: `ScopedAllocationTag`, `TrackingResource::tagStats()`/`allTagStats()`/`resetPeak()`, 예산 제한 래퍼 `BudgetResource`.
- **Collections**:
  - `collections/StaticVector.hpp`: 힙 할당 없는 고정 최대 용량 벡터 `StaticVector<T, N>`.
  - `collections/FlatMap.hpp` · `collections/FlatSet.hpp`: 정렬된 연속 배열 기반 `FlatMap<K, V>` · `FlatSet<K>`.
  - `collections/SlotMap.hpp`: `Handle<Tag>` 세대 핸들 기반 밀집 슬롯 맵 `SlotMap<T, Tag>`.
  - `collections/StableVector.hpp`: 포인터 · 참조 안정성이 보장되는 청크 기반 `StableVector<T, ChunkSize>`.
  - `collections/DynamicBitSet.hpp`: `u64` 워드 기반 `DynamicBitSet` (`popcount`, `findFirstSet`, `findFirstZero`, 비트 연산).
  - `collections/FreeList.hpp`: O(1) 정수 인덱스 재활용 `FreeList`.
  - `collections/IntrusiveList.hpp`: 힙 할당 없는 침습형 이중 연결 리스트 `IntrusiveList<T, Hook>`.
  - `collections/FixedString.hpp`: `append`, `clear`, `c_str`, `startsWith`, `endsWith`, `<=>`, `std::hash` 지원.
  - `collections/SparseSet.hpp`: `shrinkToFit()`.

### Changed
- **ABI**: Minor 버전 상승에 따라 ABI 태그가 `abi_v0_1` → `abi_v0_2` (`AXIONTELA_ABI_TAG = "0.2"`)로 갱신됨. 의존 SDK는 v0.2.0 패키지로 재빌드 필요. 동결 요소(FNV-1a · CounterRng · ByteStream 인코딩 · ErrorCode 기존 값)는 그대로 유지.

## [0.1.1] — 2026-12-15

### Fixed
- **Utility**: `Uuid::parse`가 잘못된 위치의 하이픈을 건너뛰며 발생하던 경계 초과 읽기(OOB Read) 및 비정상 UUID 수락 버그 수정; `Uuid::generateV4` `random_device` 실패 시 폴백 시드 적용; `Sha256::update` 빈 입력 `memcpy(..., nullptr, 0)` UB 수정; `parseVersionRange("*")`가 `0.0.0-alpha`를 포함하도록 수정 및 최대값(`>=4294967295`) 불필요 오버플로 제거.
- **Text**: `utf8::decodeNext` 빈 문자열/끝 위치 OOB Read 방어; Windows `utf16::fromWide` `reinterpret_cast` 엄격 별칭(Strict Aliasing) 위반 제거.
- **Time**: `FixedTimestep` `step <= 0` 0 나누기(UB/SIGFPE) 및 누적기 오버플로 방어; `FramePacer` 음수 `target`/`spinThreshold` 클램프 및 단일 시각 기준 초기화.
- **Math**: `smoothstep` `edge0 == edge1` NaN 방어; `normalize(Vec3/Quat)` Inf/NaN 입력 방어; `Mat4::inverse` 비유한(NaN/Inf) 원소 검출.
- **Serialization**: `ByteReader::fixed32`/`fixed64` 잘린 버퍼 오류 시 0 반환 계약 준수(동결 인코딩 불변); `BitWriter` 소멸자 예외 차단 및 `BitWriter`/`BitReader` 오류 후 쓰기·정렬 무시.
- **Collections**: `SmallVector` 빈 버퍼 `std::launder` UB 제거·할당 크기 오버플로 검사·생성자/재할당 예외 안전성 수정; `FixedString::assign` 자기 버퍼 참조(aliasing) 파괴 수정 및 `from()` 넘침 단언 일치화; `RingBuffer` 빈 슬롯 `std::launder` UB 제거·`emplaceOverwrite` 자기 참조 UAF 방지·`Iterator::operator==` 소유자 비교 추가; `SparseSet` `emplace`/`erase` 예외 시 불변식 롤백.
- **IO**: `writeFileAtomic` rename 오류 코드가 임시 파일 삭제에 의해 덮어씌워지던 버그 수정; `replaceDirectory` 후행 경로 구분자 정규화 및 `exists` 오류 검사; 공개 IO 함수 예외 유출 차단.
- **Memory**: `Arena::allocateArray`/`allocate` 정수 오버플로 검사 및 OOM 시 블록 커서 보존; `Arena::rewind` 마커 범위 검증 강화; `ObjectPool::create` 생성자 예외 시 블록 반납; `Pool::grow` 청크 크기 오버플로 검사; `TrackingResource::do_deallocate` 카운터 감소 순서 조정.
- **Event**: `Signal::emit` 도중 `Signal` 파괴 시 UAF 방지(로컬 `shared_ptr` 유지), moved-from 및 빈 슬롯 방어, `emitDepth` RAII 가드; `EventQueue` CV/참조 한정 이벤트 타입 `static_cast` UB 수정.
- **Diagnostics**: `log::setSink` 이전 싱크 소멸을 락 밖으로 분리(재진입 데드락 방지); 정적 소멸 순서(SDOF) UAF 방지; `recentLinesForCrash` 락 미획득 시 데이터 레이스 제거.
- **Platform**: Windows `AssignProcessToJobObject` 실패 시 빈 Job 정리(`terminate()` 무력화 버그 수정); Windows/POSIX `runProcess` `maxOutputBytes` 초과 버그 수정; POSIX `read`/`waitpid` `EINTR` 재시도 및 파이프 `FD_CLOEXEC`; Windows `spawnDetached` 재시도 명령줄 버퍼 보존; Windows `environmentVariable` TOCTOU 재시도 루프; Windows `userConfigDir` UTF-16 환경 변수 읽기 적용; `utf8Arguments` `argc <= 0`/`argv == nullptr` 방어; `ChildProcess` 널 가드.
- **Threading**: Windows `currentThreadName` `LocalFree` RAII 가드 적용.
- **Profiling**: `record(nullptr, ...)` 널 역참조 크래시 방어; SIOF/SDOF 방지; 스레드 버퍼별 동기화 추가 및 `clear()` 시 종료된 스레드 버퍼 정리(메모리 누적 방지).
- **Task**: `parallelFor` `minPerChunk == 0` 0 나누기 및 정수 오버플로 수정, 예외 시 `group.wait()` RAII 가드; `JobSystem::submit` OOM 시 `m_pending` 누수(데드락) 방지; 생성자 스레드 생성 실패 시 정리.
- **System**: macOS `memoryInfo` `mach_host_self()` 포트 누수 수정; Windows `readTopology` 버퍼 경계 및 `Size == 0` 검사; Linux `/proc/cpuinfo` 블록 간 `physicalId` 초기화.
- **Plugin**: `DynamicLibrary::symbol(nullptr)` / 빈 이름 크래시 수정; Windows `open()` `/` 포함 절대 경로 정규화(`make_preferred()`); POSIX `open()` 빈 경로·`exists` 오류 처리 및 `dlerror()` 직렬화; `close()` 시 `m_path` 정리.

### Changed
- `README.md`와 `docs/API.md`의 모듈 목록 · 플랫폼 검증 현황 · 동적 라이브러리 지원 설명을 실제 구현과 일치화.
- 통합 버전 로드맵(`docs/roadmap/VERSION_ROADMAP.md`) 및 Release 5회 반복 벤치마크 기준선(`docs/performance/BENCHMARK_RESULTS.md`) 추가.
- ABI 태그(`abi_v0_1`) 및 동결 요소(FNV-1a · CounterRng · ByteStream 인코딩 · ErrorCode 기존 값) 100% 호환 유지.

## [0.1.0] — 2026-12-09

### Added
- 모듈 Base · Diagnostics · Utility · Text · Time · Math · Random · Serialization · Collections · IO · Platform · Memory · Threading · Event · Profiling · Task · System · Plugin.
- Phase 4: 모든 선언을 inline namespace `axiontela::abi_v0_1` 에 둔다 (모든 컴파일러에서 ABI 불일치 링크 오류). `BUILD_SHARED_LIBS=ON` 지원.
  Platform 구현을 `src/platform/{windows,posix}/` 로 분리 (동작 변화 없음).
- Phase 3 신규: System `cpuInfo` · `memoryInfo` · `processMemoryUsage`, Plugin `DynamicLibrary` · `PluginDescriptor` · `loadPlugin`, Utility `Uuid`, Serialization `BitWriter` · `BitReader`,
  Time `FramePacer` · `FixedTimestep` · `Timer`.
- Phase 2 신규: Collections `RingBuffer` · `SparseSet`, Math `Vec3` · `Vec4` · `Quat` · `Mat4` · `MathUtil`, Memory `Arena` · `Pool` · `ObjectPool` · `TrackingResource`,
  Threading 스레드 이름 · `SpinLock` · `SpscQueue`, Event `Signal` · `ScopedConnection` · `EventQueue`, Profiling `AXIONTELA_PROFILE_SCOPE` · Chrome Trace 내보내기.
- Sandbox `foundation/` 범용 코드, `core/random/CounterRng`, `core/serialization` 의 ByteWriter/Reader, `platform/process` 를 이전 (동작 · 인코딩 동일).
- 신규: `Result<T>`, `ErrorCode::{Timeout, Cancelled, OutOfMemory, SystemError}`, `Error::systemCode`, `errorCodeFrom` · `makeSystemError`,
  `Version.hpp`, `PlatformInfo` · `environmentVariable`, `Utf16`, `Stopwatch`, ByteStream `string` · `f32le/f64le`.
- 일반화: `userConfigDir(appName, overrideEnv)`.
- CMake 모듈 시스템 (모듈별 타깃 · 의존 자동 연결 · 의존 검사), install/export, 바이너리 패키지 + manifest + SHA-256,
  소비자 의존 도구 (PACKAGE/SYSTEM/SOURCE · 잠금 파일 · 캐시), GitHub Actions 워크플로.

### Changed (Sandbox 대비)
- 네임스페이스 `sbx` → `axiontela`, `sbx::rnd` → `axiontela::random`, `sbx::proc` → `axiontela::process`, `sbx::console` · AppPaths → `axiontela::platform`.
- 매크로 `SBX_ASSERT/VERIFY/ENABLE_ASSERTS` → `AXIONTELA_*`. `ContentId` 별칭 제거 (Sandbox 전용).
