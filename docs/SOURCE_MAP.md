# Source map

모듈 하나 = `include/axiontela/<module>/` (공개) + `src/<module>/` (구현) + `tests/unit/test_*.cpp`. 의존은 `cmake/AxiontelaModuleGraph.cmake`.
플랫폼별 구현 디렉터리 `src/<module>/{windows,posix,linux,macos}/` 는 CMake 가 해당 플랫폼에서만 컴파일한다 (아래 "플랫폼 분기" 열).

| 모듈 | 공개 API | 구현 | 테스트 | 의존 | 플랫폼 분기 |
|---|---|---|---|---|---|
| Base | `base/Types.hpp` `base/Error.hpp` `base/Handle.hpp` `base/Version.hpp` (생성: `cmake/Version.hpp.in`) | `src/base/Error.cpp` | `test_error` `test_handle` `test_version` | — | — |
| Diagnostics | `diagnostics/Assert.hpp` `diagnostics/Log.hpp` | `src/diagnostics/Assert.cpp` `Log.cpp` | `test_assert` `test_log` | Base | — |
| Utility | `utility/Fnv1a.hpp` `utility/Sha256.hpp` `utility/SemVer.hpp` `utility/Uuid.hpp` | `src/utility/Sha256.cpp` `SemVer.cpp` `Uuid.cpp` | `test_hash` `test_sha256` `test_semver` `test_uuid` | Base | — |
| Text | `text/Utf8.hpp` `text/Utf16.hpp` `text/TextPosition.hpp` | `src/text/TextPosition.cpp` | `test_utf8` `test_utf16` `test_text_position` | Base | `Utf16.hpp` 의 `toWide/fromWide` (`_WIN32`) |
| Time | `time/Stopwatch.hpp` `time/FramePacer.hpp` | (헤더 전용) | `test_time` `test_frame_pacer` | Base | — |
| Math | `math/Vec2.hpp` `math/Vec3.hpp` `math/Quat.hpp` `math/Mat4.hpp` `math/MathUtil.hpp` | `src/math/Mat4.cpp` (inverse · determinant) | `test_math` | Base | — |
| Random | `random/CounterRng.hpp` | (헤더 전용) | `test_random` | Base | — |
| Serialization | `serialization/ByteStream.hpp` `serialization/BitStream.hpp` | (헤더 전용) | `test_serialization` `test_bitstream` | Base | — |
| Collections | `collections/SmallVector.hpp` `collections/StaticVector.hpp` `collections/FixedString.hpp` `collections/RingBuffer.hpp` `collections/SparseSet.hpp` `collections/FlatMap.hpp` `collections/FlatSet.hpp` `collections/SlotMap.hpp` `collections/StableVector.hpp` `collections/DynamicBitSet.hpp` `collections/FreeList.hpp` `collections/IntrusiveList.hpp` | (헤더 전용) | `test_small_vector` `test_fixed_string` `test_ring_buffer` `test_sparse_set` `test_collections_v2` | Base, Diagnostics | — |
| IO | `io/FileIo.hpp` | `src/io/FileIo.cpp` | `test_file_io` | Base | — (std::filesystem) |
| Platform | `platform/PlatformInfo.hpp` `platform/AppPaths.hpp` `platform/Console.hpp` `platform/Process.hpp` | `src/platform/PlatformInfo.cpp` (공용) | `test_platform` | Base, Text | `src/platform/{windows,posix}/{Process,Console,AppPaths}.cpp` (macOS 차이는 posix 안의 `#if __APPLE__`) |
| Memory | `memory/Alignment.hpp` `memory/Arena.hpp` `memory/LinearAllocator.hpp` `memory/Pool.hpp` `memory/FreeListAllocator.hpp` `memory/SlabAllocator.hpp` `memory/PageAllocator.hpp` `memory/TrackingResource.hpp` | `src/memory/Memory.cpp` `FreeListAllocator.cpp` `SlabAllocator.cpp` | `test_memory` `test_memory_v2` | Base, Diagnostics | `src/memory/{windows,posix}/PageAllocator.cpp` |
| Threading | `threading/Thread.hpp` `threading/SpinLock.hpp` `threading/SpscQueue.hpp` `threading/ConcurrentQueue.hpp` | `src/threading/Thread.cpp` | `test_threading` `test_threading_v3` | Base, Text | `src/threading/windows/ThreadName.cpp` · `src/threading/posix/ThreadName.cpp` |
| Event | `event/Signal.hpp` `event/EventQueue.hpp` | (헤더 전용) | `test_event` | Base | — |
| Profiling | `profiling/Profiler.hpp` | `src/profiling/Profiler.cpp` | `test_profiling` | Base | — |
| Task | `task/JobSystem.hpp` `task/TaskScheduler.hpp` | `src/task/JobSystem.cpp` | `test_job_system` `test_task_v3` | Base, Diagnostics | — (std::thread) |
| System | `system/SystemInfo.hpp` | `src/system/CpuId.hpp` (x86 CPUID) | `test_system` | Base | `src/system/{windows,linux,macos}/SystemInfo.cpp` |
| Plugin | `plugin/DynamicLibrary.hpp` `plugin/Plugin.hpp` | `src/plugin/Plugin.cpp` | `test_plugin` + `tests/plugin/test_plugin_module.cpp` (MODULE 라이브러리) | Base | `src/plugin/{windows,posix}/DynamicLibrary.cpp` |

## 빌드 · 패키징

| 파일 | 역할 |
|---|---|
| `CMakeLists.txt` | 최상위: 옵션, 모듈 생성, `Axiontela::Core`, 테스트 · 예제 · 설치 |
| `cmake/AxiontelaModuleGraph.cmake` | **모듈 목록 · 의존 (단일 진실원)** |
| `cmake/AxiontelaModules.cmake` | `axiontela_add_module` — 타깃 · glob · PDB · include 경로 |
| `cmake/AxiontelaCompilerSettings.cmake` | C++23, CRT, 경고, 새니타이저 |
| `cmake/AxiontelaInstall.cmake` · `AxiontelaConfig.cmake.in` | install · export · Config/Version 파일 · 패키지 식별 정보 |
| `cmake/AxiontelaPlatformId.cmake` | 플랫폼 식별자 `<os>-<arch>-<compiler>` |
| `packaging/AxiontelaCPack.cmake` | CPack (ZIP/TGZ) — 보조 경로 |
| `packaging/consumer/AxiontelaDependency.cmake` | 소비자용: PACKAGE · SYSTEM · SOURCE 모드, 잠금 파일, 캐시 |
| `tools/package.cmake` | Debug+Release 패키지, manifest.json, checksums.sha256, 심볼 아카이브 |
| `tools/test_consumer.cmake` | 패키지 체크섬 검증 + 외부 소비자 빌드 · 실행 |
| `tools/check_module_deps.cmake` | include 방향 · 공개 헤더 OS 헤더 검사 |
| `tests/consumer/` | 설치 패키지만으로 빌드하는 외부 프로젝트 |
| `benchmarks/bench_main.cpp` | 마이크로 벤치 (`-DAXIONTELA_BUILD_BENCHMARKS=ON`) |
| `.github/workflows/ci.yml` | CI (빌드 · 테스트 · 새니타이저 · 정적 분석 · 패키지 · 릴리스) |
| `build.cmd` | Windows: vcvars64 를 열고 cmake/ctest 실행 |
| `docs/roadmap/VERSION_ROADMAP.md` | v0.1.0 → v1.0.0 버전별 개발 로드맵 및 상태 |
| `docs/performance/BENCHMARK_RESULTS.md` | Release 반복 측정 성능 벤치마크 기준선 |
