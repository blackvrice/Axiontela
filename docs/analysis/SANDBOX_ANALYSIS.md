# Phase 0 — Sandbox 소스 분석

분석 대상: `blackvrice/Sandbox` `master` @ `a7f99b9` (2026-12-08 clone, 읽기 전용 — Sandbox 저장소는 변경하지 않았다).
조사 방법: 실제 소스 · CMake · 테스트를 읽었다. 줄 수는 `wc -l` 측정값.

## 1. 분류 기준

| 기호 | 분류 |
|---|---|
| **G** | 범용 재사용 — Axiontela 로 이전 |
| **P** | 플랫폼 추상화 — Axiontela Platform 으로 이전 |
| **S** | Sandbox 전용 — Sandbox 에 남는다 |
| **F** | 향후 별도 SDK (Network · Audio · ECS · Media · Security …) |
| **STD** | 표준 라이브러리로 충분 — 재구현하지 않는다 |
| **X** | 중복 · 제거 후보 |

위험도: **낮음** = 순수 함수 · 헤더 전용 · 기존 테스트 있음, **중간** = 운영체제 API · 전역 상태, **높음** = 결정론 · 와이어 형식에 영향.

## 2. `foundation/` (SandboxFoundation, 33 파일 · 2,990 줄, 의존 없음)

| 파일 | 줄 | 분류 | Axiontela 위치 | 테스트 | 위험 | 비고 |
|---|---:|---|---|---|---|---|
| types/Types.hpp | 21 | G | base/Types.hpp | — | 낮음 | 그대로 |
| types/Error.hpp/.cpp | 98 | G | base/Error.hpp | test_error | 중간 | `Result<T>` 추가, `Expected<T>` 별칭 유지. 코드 4개 **끝에** 추가 (값 보존 — 와이어 호환) |
| handle/Handle.hpp | 42 | G | base/Handle.hpp | test_handle | 낮음 | 그대로 |
| assert/Assert.* | 95 | G | diagnostics/Assert.hpp | test_assert | 낮음 | 매크로 `SBX_*` → `AXIONTELA_*` |
| log/Log.* | 187 | G | diagnostics/Log.hpp | test_log | 낮음 | 그대로 (최근 줄 고리 포함) |
| diag/Scrub.* | 209 | S (→G 후보) | — | test_diag | 중간 | 민감정보 제거. 범용성 있으나 규칙이 Sandbox 보고서 형식에 맞춰져 있어 보류 |
| diag/Report.* | 226 | S | — | test_diag | 중간 | `sandbox` 폴더 이름 · report.json 형식이 Sandbox 전용 |
| hash/Fnv1a.hpp | 67 | G | utility/Fnv1a.hpp | test_hash | **높음** | ★ 동결 (stableId · 세이브 · WorldHash). 비트 동일 — 상수 단언 이전 |
| hash/Sha256.* | 191 | G | utility/Sha256.hpp | test_sha256 | 낮음 | 무결성 확인용 (암호 API 아님 — 4장 경계 참조) |
| container/SmallVector.hpp | 246 | G | collections/SmallVector.hpp | test_small_vector | 낮음 | 그대로 |
| container/FixedString.hpp | 61 | G | collections/FixedString.hpp | (신규) | 낮음 | `ContentId` 별칭은 Sandbox 전용 → 제거 (Sandbox 가 자기 쪽에 정의) |
| math/Vec2.hpp | 58 | G | math/Vec2.hpp | (신규) | 낮음 | Sandbox 의 유일한 수학 타입. Vec3/4 · 행렬 · 쿼터니언은 없다 → 로드맵 |
| io/FileIo.* | 145 | G | io/FileIo.hpp | test_file_io | 낮음 | 그대로 |
| io/Console.* | 67 | P | platform/Console.hpp | test_utf8 일부 | 낮음 | 네임스페이스 `console` → `platform` |
| io/AppPaths.* | 132 | P | platform/AppPaths.hpp | (신규) | 중간 | `"sandbox"` · `SBX_CONFIG_DIR` 하드코딩 → `userConfigDir(appName, overrideEnv)` 로 일반화 |
| job/JobSystem.* | 182 | G | task/JobSystem.hpp | test_job_system | **높음** | 결정론 계약 D5 (Worker 수와 무관한 결과) 유지 |
| version/SemVer.* | 407 | G | utility/SemVer.hpp | test_semver | 낮음 | 그대로 |
| text/Utf8.hpp | 106 | G | text/Utf8.hpp | test_utf8 | 낮음 | 그대로 |
| text/TextPosition.* | 275 | G | text/TextPosition.hpp | test_text_position | 낮음 | 그대로 |
| audio/WavDecoder.* | 175 | F (Audio SDK) | — | — | — | 오디오 코덱은 Axiontela 범위 밖 |

## 3. 그 밖의 디렉터리

| 영역 | 내용 | 분류 | 결정 |
|---|---|---|---|
| `core/random/CounterRng.hpp` | SplitMix64 카운터 난수, mixSeed | G (**높음**) | random/CounterRng.hpp 로 이전. 수식 동결 · 골든 단언 이전 (`splitMix64(0) == 0xe220a8397b1dcdaf`) |
| `core/random/RandomService.hpp` | 월드 시드 · Purpose enum | S | Sandbox 에 남는다 (시뮬레이션 규칙) |
| `core/serialization/BinaryCodec.hpp` | ByteWriter · ByteReader + ECS 리플렉션 visitor | G (바이트 층) / S (visitor) | ByteWriter/Reader 만 serialization/ByteStream.hpp 로 (인코딩 동결). visitor 는 ECS 리플렉션에 묶여 Sandbox 에 남는다 |
| `core/serialization/*Visitor, FieldCodec` | 리플렉션 기반 JSON · 해시 | S / F (ECS SDK) | 남는다 |
| `core/ecs/*` | Registry · ComponentPool · View | F (ECS SDK) | Axiontela 에 넣지 않는다 (요구사항 2장) |
| `core/persist, replay, content, package, project, scenarios, script, game, path, asset` | 월드 · 게임 규칙 · 콘텐츠 | S | 남는다 |
| `core/package/Lockfile, Resolve` | 게임 패키지 잠금 · 해결 | S | 형식이 게임 팩 전용. SDK 잠금 파일은 별도 설계 (DEPENDENCIES.md) |
| `platform/process/Process.*` | runProcess · spawnProcess · spawnDetached · processAlive | P | platform/Process.hpp 로 이전 (Win32 + POSIX 한 파일 — 분리는 로드맵) |
| `platform/crash/*` | 충돌 처리기 · 미니덤프 · 콜스택 | P (→ Diagnostics 후보) | 보류: Report 형식(S)에 묶여 있다. Phase 3 에서 처리기 · 스택 수집만 분리 검토 |
| `platform/common, windows, linux, macos` | 창 · 입력 · 게임패드 · 프레임 페이서 · 로캘 | 창/입력 = 범위 밖 (요구사항 4장). FramePacer · Locale = G 후보 | 창 · 입력은 남는다. FramePacer/Locale 은 로드맵 (Time · Platform) |
| `platform/audio/*` | WaveOut · ALSA · AudioQueue | F (Audio SDK) | 남는다 |
| `network/protocol/BitStream.*` | 비트 단위 직렬화 | G 후보 / F | Phase 3 Serialization 에서 검토 (현재 와이어 형식 전용 상한 포함) |
| `network/*` 나머지 | 전송 · 복제 · 세션 | F (Network SDK) | 남는다 |
| `appservices/*` | PlayerLibrary · ProgramCatalog · ServerRegistry | S | 남는다 |
| `external/` | doctest · enet · imgui · graphics-sdk · graphics-ui | — | Axiontela 는 doctest 만 (테스트 전용, 배포 제외) |
| `cmake/SbxBoundaries.cmake`, `tools/check_includes.py` | 경계 검사 | 참고 | Axiontela 는 `tools/check_module_deps.cmake` (Python 불필요) |
| `bench/` | ECS · 시뮬 · 네트워크 · 렌더 · GUI · 스크립트 벤치 | — | Foundation 전용 벤치가 없다 → 추출 전후 비교 기준선 없음 (로드맵 Phase 2) |

## 4. 요구 모듈 대비 현황

| 모듈 | Sandbox 에 구현 | Axiontela 0.1 | 비고 |
|---|---|---|---|
| Base | Types · Error · Handle | ✅ 이전 + Result · OS 오류 변환 · 버전 | |
| Memory | 없음 | ⬜ [계획] | Allocator · Pool · Arena · Tracking 전부 신규 |
| Collections | SmallVector · FixedString | ✅ 이전 | RingBuffer · SparseSet 신규 [계획] |
| Math | Vec2 · Vec2i | ✅ 이전 (Vec2 만) | Vec3/4 · Mat · Quat · 보간 신규 [계획] |
| Threading | (JobSystem 안의 std::thread) | ⬜ [계획] | 표준 `<thread>` `<mutex>` 로 충분한 부분은 재구현하지 않는다 |
| Task | JobSystem · parallelFor | ✅ 이전 | 스케줄러 · 의존 그래프 · 비동기 [계획] |
| Event | 없음 (core/simulation EventStream 은 시뮬 전용) | ⬜ [계획] | |
| IO | FileIo | ✅ 이전 | 스트림 · 파일 감시 [계획] |
| Platform | Console · AppPaths · Process | ✅ 이전 + PlatformInfo · 환경 변수 (신규) | |
| Diagnostics | Assert · Log (· Scrub · Report · crash) | ✅ Assert · Log | Scrub/Report/crash 는 위 표 참조 |
| Profiling | 없음 | ⬜ [계획] | |
| Time | 없음 (std::chrono 직접 사용) | ✅ Stopwatch (신규, 얇은 도구) | Timer · FramePacer [계획] |
| Text | Utf8 · TextPosition | ✅ 이전 + Utf16 (신규 — Process.cpp 의 widen 일반화) | |
| Serialization | ByteWriter/Reader (core) · BitStream (network) | ✅ ByteStream 이전 (+ string · f32/f64 · span 생성자) | BitStream [계획] |
| System | 없음 | ⬜ [계획] | CPU · 메모리 정보 |
| Plugin | 없음 | ⬜ [계획] | 동적 라이브러리 로딩 |
| Random | CounterRng | ✅ 이전 (동결) | |
| Utility | Fnv1a · Sha256 · SemVer | ✅ 이전 | UUID [계획] |

## 5. 표준 라이브러리로 대체 (재구현하지 않음)

- 스레드 · 뮤텍스 · 조건 변수 · atomic: `<thread>` `<mutex>` `<condition_variable>` `<atomic>` 을 그대로 쓴다. Threading 모듈은 표준에 없는 것(스레드 이름 · 우선순위 · affinity · 스핀락 등)만 담는다.
- 경로: `std::filesystem::path` 를 공개 API 에 그대로 쓴다 (별도 Path 타입 없음).
- 시간 단위: `std::chrono` 타입을 그대로 쓴다 (Stopwatch 는 별칭과 편의 함수만).
- 포맷: `std::format`. 결과 타입: `std::expected`.
- `<random>` 분포는 **쓰지 않는다** — 표준 라이브러리마다 결과가 달라 결정론이 깨진다 (CounterRng 의 변환 함수만 사용).

## 6. 중복 · 정리 후보 (Sandbox 쪽)

- `platform/process/Process.cpp` 의 `widen` (UTF-8 → UTF-16) 과 `foundation/io/Console.cpp` 의 `WideCharToMultiByte` 호출 → Axiontela `text/Utf16.hpp` 하나로. (Sandbox 마이그레이션 Phase 5 의 중복 제거 단계에서 처리)
- `foundation/io/AppPaths.cpp` 의 `env()` · 플랫폼별 getenv → `platform::environmentVariable`.

## 7. 성능 기준선

Sandbox `bench/` 에는 Foundation 단독 벤치마크가 없다 (ECS · 시뮬 · 네트워크 · 렌더 · GUI · 스크립트만). 이전한 코드는 **알고리즘을 바꾸지 않았다** (이름 · 네임스페이스 · include 경로만) — 그래서 이번 단계의 성능 회귀 위험은 낮지만, 요구사항 9장의 "추출 전후 동일 환경 비교"는 아직 **수행하지 않았다**. Phase 2 에서 `benchmarks/` 에 동일 입력 벤치를 만들고 Sandbox 쪽 동일 코드와 비교한다 (docs/roadmap/ROADMAP.md).
