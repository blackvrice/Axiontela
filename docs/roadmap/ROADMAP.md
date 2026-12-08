# Roadmap & status

표기: ✅ 완료 (검증 근거 있음) · 🟡 일부 · ⬜ 미착수 · [계획] 설계만.
마지막 갱신: 2026-12-09.

## Phase 0 — 기존 코드 분석

| 항목 | 상태 | 근거 |
|---|---|---|
| Sandbox 최신 소스 분석 · 범용 기능 목록 · 의존 분석 · 추출 대상 선정 | ✅ | docs/analysis/SANDBOX_ANALYSIS.md |
| 마이그레이션 계획 | ✅ | docs/MIGRATION.md |
| 성능 기준선 | ⬜ | Sandbox 에 Foundation 벤치가 없다 → Phase 2 에서 양쪽 동일 벤치 작성 |

## Phase 1 — Foundation

| 항목 | 상태 |
|---|---|
| 독립 프로젝트 · CMake 모듈 시스템 · 프리셋 | ✅ |
| Base (Types · Error/Result · OS 오류 변환 · Handle · Version) | ✅ |
| Utility (FNV-1a · SHA-256 · SemVer · UUID) | ✅ |
| Diagnostics (Assert · Log) | ✅ — Scrub/Report/Crash 는 보류 (분석 문서) |
| Time (Stopwatch · Timer · FramePacer · FixedTimestep) | ✅ |
| Text (UTF-8 · UTF-16 · TextPosition) | ✅ |
| IO (FileIo) | ✅ — 스트림 · 파일 감시 ⬜ |
| 기본 Platform (PlatformInfo · 환경 변수 · AppPaths · Console · Process) | ✅ — `src/platform/<os>/` 분리 ⬜ |

## Phase 2 — Performance foundation

| 항목 | 상태 |
|---|---|
| Collections: SmallVector · FixedString | ✅ (이전) |
| Collections: RingBuffer · SparseSet | ✅ (Windows 테스트) |
| Math: Vec2/Vec2i | ✅ (이전) |
| Math: Vec3/Vec4 · Mat4 · Quaternion · 보간 (slerp · lerp · smoothstep) | ✅ (Windows 테스트) — Mat3 ⬜ (필요 시) |
| Random: CounterRng | ✅ (이전, 동결) |
| Task: JobSystem · parallelFor | ✅ (이전) |
| Task: 의존 그래프 · 비동기 · work stealing | ⬜ (측정 뒤) |
| Memory (Arena · Pool · ObjectPool · TrackingResource — 할당자 인터페이스는 std::pmr) | ✅ (Windows 테스트) |
| Threading (스레드 이름 · SpinLock · SpscQueue) | ✅ Windows 테스트, POSIX 는 CI — affinity ⬜ |
| Event (Signal · EventQueue) | ✅ (Windows 테스트) |
| Profiling (CPU 구간 측정 · Chrome Trace 내보내기) | ✅ (Windows 테스트) — GPU · 메모리 프로파일 범위 밖 |
| benchmarks/ + Sandbox 대비 비교 | 🟡 Axiontela 벤치 8 개 작성 · 1차 측정 (DEVELOPMENT_LOG). Sandbox 대비 비교 ⬜ |

## Phase 3 — System foundation

| 항목 | 상태 |
|---|---|
| Serialization: ByteWriter/Reader | ✅ (이전, 동결) |
| Serialization: BitStream | ✅ (Windows 테스트) — 직렬화 visitor 인터페이스는 Sandbox 에 남는다 (MIGRATION.md) |
| System (CPU · 메모리 · 프로세스 메모리 정보) | ✅ Windows 테스트, Linux · macOS 는 CI |
| Plugin (DynamicLibrary · 설명자 · loadPlugin) | ✅ Windows 테스트, POSIX 는 CI |
| 플랫폼별 구현 확장 | ✅ Threading · System · Plugin · Platform (Process · Console · AppPaths) 은 `src/<module>/<os>/`. `PlatformInfo.cpp` 는 작은 `#if` 만 남아 공용 |

## Phase 4 — SDK packaging

| 항목 | 상태 | 근거 |
|---|---|---|
| CMake install · export · Config/Version · 컴포넌트 | ✅ | tests/consumer (Windows) |
| 바이너리 패키지 (Debug+Release, manifest, checksums, 심볼 분리) | ✅ | tools/package.cmake (Windows 실행) |
| 패키지 설치 후 외부 빌드 테스트 | ✅ | tools/test_consumer.cmake (Windows) |
| PACKAGE/SYSTEM/SOURCE 소비자 모드 · 잠금 파일 · 캐시 | ✅ | packaging/consumer (Windows, file:// URL) |
| GitHub Actions (빌드 · 테스트 · ASan/UBSan · TSan · clang-tidy · 패키지 · 릴리스) | 🟡 | github.com/blackvrice/Axiontela — Windows (MSVC · ASan) · lint · linux-clang · TSan 통과 (e0d20da). linux-gcc · ASan · macOS · 패키지 잡은 결과 대기 |
| GitHub Releases 배포 | ⬜ | 태그 `v*` → draft release (워크플로) |
| 동적 라이브러리 (`BUILD_SHARED_LIBS=ON`, Windows 는 WINDOWS_EXPORT_ALL_SYMBOLS) | 🟡 | 빌드 · 테스트: Windows MSVC Debug 19/19 (로컬), Linux GCC 는 CI `shared` 잡. 동적 바이너리 패키지 ⬜ |
| inline namespace ABI 태그 (`axiontela::abi_v0_1`, 모든 컴파일러) | ✅ | `cmake/Version.hpp.in`, `test_version` 의 static_assert. MSVC 는 detect_mismatch 도 유지 |

## Phase 5 — Sandbox migration

⬜ 전부 — docs/MIGRATION.md 3장.

## Phase 6 — Stabilization

⬜ API 안정화 · 문서 완성 · 플랫폼 검증 · 누수 검사 · 성능 회귀 · 1.0 준비.

## 플랫폼 상태 (구현 vs 실행 검증)

| 플랫폼 | 구현 | 빌드 | 테스트 실행 | 패키지 · 소비자 | 비고 |
|---|---|---|---|---|---|
| Windows x64 / MSVC 19.44 | ✅ | ✅ Debug · Release · ASan | ✅ 19/19 (Debug · Release, 로컬) · CI windows-msvc · windows-msvc-asan 통과 (Phase 2 커밋) | ✅ | 2026-12-08, 로컬 |
| Linux x64 / GCC 14 | ✅ (POSIX 경로) | ⬜ | ⬜ | ⬜ | CI 잡 작성됨, 미실행 |
| Linux x64 / Clang 19 | ✅ | ✅ CI | ✅ CI linux-clang · TSan (e0d20da) | — | ASan 결과 대기 |
| macOS arm64 / Apple Clang | ✅ (POSIX + `_NSGetExecutablePath`) | ⬜ | ⬜ | ⬜ | CI 잡 작성됨, 미실행 |
| Windows ARM64 · Linux ARM64 · macOS x64 | 🟡 (아키텍처 식별만) | ⬜ | ⬜ | ⬜ | 확장 지원 |

Linux · macOS 의 POSIX 코드는 Sandbox 에서 그대로 옮긴 것이다 (Sandbox CI 에서 과거 빌드됨 — 현재 Sandbox CI 는 Windows 만, ADR-0279). 이 저장소에서는 실행 검증 전이다.
