# Changelog

## [0.1.0] — unreleased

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
