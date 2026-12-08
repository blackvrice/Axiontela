# Axiontela API (0.1)

모듈별 절. 필요한 모듈만 읽는다. 각 헤더의 머리말 주석이 세부 계약의 정본이다.
표기: **TS** = 스레드 안전성, **Err** = 오류 처리, **Perf** = 성능 특성.

공통: `#include <axiontela/<module>/<File>.hpp>`, 링크 `Axiontela::<Module>` (의존 모듈 자동). `Expected<T>` 는 `Result<T>` 의 별칭.

---

## Base — `Axiontela::Base`

| 헤더 | 내용 |
|---|---|
| `base/Types.hpp` | `i8…i64 u8…u64 usize f32 f64` |
| `base/Error.hpp` | `ErrorCode`, `Error`, `Result<T>`, `makeError`, `errorCodeFrom(std::error_code)`, `makeSystemError` |
| `base/Handle.hpp` | `Handle<Tag>` (index + generation, `toU64` / `fromU64`, 정렬 · 해시 가능) |
| `base/Version.hpp` | `kSdkVersion`, `kSdkVersionString`, `kSdkGitCommit`, `AXIONTELA_VERSION_*` (생성) |

```cpp
axiontela::Result<int> parsePort(std::string_view s) {
    if (s.empty()) return axiontela::makeError(axiontela::ErrorCode::InvalidArgument, "empty port", "config:port");
    return 8080;
}
std::error_code ec; std::filesystem::remove("x", ec);
if (ec) return axiontela::makeSystemError(ec, "remove failed", "x");   // code = NotFound 등, systemCode = 원래 번호
```

- **Err**: `ErrorCode` 는 끝에만 추가한다 (기존 값 동결). `Error::describe()` → `"NotFound: msg [context]"`.
- **TS**: 값 타입.

## Diagnostics — `Axiontela::Diagnostics`

```cpp
AXIONTELA_ASSERT(index < size, "index out of range");   // Debug (또는 AXIONTELA_ENABLE_ASSERTS=1) 에서만 평가
AXIONTELA_VERIFY(handle != nullptr, "must exist");      // 항상 평가, 실패하면 abort
axiontela::setAssertHandler(myHandler);                 // 테스트용 — 반환하면 계속 실행

axiontela::log::setLevel(axiontela::log::Level::Debug);
axiontela::log::info("net", "client {} connected", id); // std::format 문법. 꺼진 레벨은 포맷 비용 없음
axiontela::log::setSink([](auto level, auto category, auto msg) { /* 파일 · 콘솔 */ });
auto lines = axiontela::log::recentLines();             // 마지막 256 줄 (충돌 보고용)
```

- **TS**: 로그 · 단언 처리기 교체 모두 스레드 안전 (싱크는 내부 락 안에서 호출 — 싱크에서 다시 로그를 쓰지 않는다).
- **Perf**: 레벨 검사는 atomic load 하나. 기록은 락 + 포맷 + 기본 싱크의 `fflush`.

## Utility — `Axiontela::Utility`

```cpp
axiontela::u64 id = axiontela::fnv1a64("eco.rabbit");                 // ★ 동결 해시 (constexpr)
axiontela::Sha256 h; h.update(bytes); auto hex = axiontela::toHex(h.finish());
auto v = axiontela::parseSemVer("1.4.0-beta.2");                     // Result<SemVer>
auto r = axiontela::parseVersionRange("^0.2");                       // >=0.2.0 <0.3.0
bool ok = v && r && r->contains(*v);
```

- SHA-256 은 무결성 확인용이다 — 보안 · 서명 API 가 아니다.
- **TS**: 순수 함수 · 값 타입. `Sha256` 객체 하나는 한 스레드가.

## Text — `Axiontela::Text`

```cpp
axiontela::usize pos = 0; char32_t cp = axiontela::utf8::decodeNext(s, pos); // 잘못된 바이트 → U+FFFD
std::u16string w = axiontela::utf16::fromUtf8("한글");
std::string s8   = axiontela::utf16::toUtf8(w);
auto lc = axiontela::text::lineColAt(text, offset, axiontela::text::ColumnUnit::Utf16); // LSP 위치 변환
```

- **Err**: 실패를 돌려주지 않고 U+FFFD 로 바꾼다. **TS**: 순수 함수.

## Time — `Axiontela::Time`

```cpp
axiontela::Stopwatch sw;  work();  double ms = sw.elapsedMilliseconds();  auto frame = sw.lap();
```

- `steady_clock` 기반 (단조). 결정론 시뮬레이션은 이 값을 보지 않는다. **TS**: 객체 하나는 한 스레드.

## Math — `Axiontela::Math`

`Vec2` (f32: `+ - * / dot lengthSquared length`, constexpr), `Vec2i` (i32, x 우선 정렬). 그 밖의 수학 타입은 [계획].

## Random — `Axiontela::Random`

```cpp
axiontela::random::CounterRng rng(axiontela::random::mixSeed(worldSeed, tick));
axiontela::u32 die = rng.below(6);         // [0, 6)
float t = rng.unitF32();                  // [0, 1)
```

- 상태 = (seed, counter). 같은 seed → 모든 플랫폼에서 같은 수열 (★ 동결). `<random>` 분포를 쓰지 않는다.
- **TS**: 객체 하나는 한 스레드. 스레드마다 다른 seed 의 생성기를 만든다.

## Serialization — `Axiontela::Serialization`

```cpp
std::vector<axiontela::u8> buf;
axiontela::ByteWriter w(buf);  w.varU(300);  w.varI(-5);  w.f32le(1.5f);  w.string("이름");
axiontela::ByteReader r(buf);  auto n = r.varU();  auto i = r.varI();  auto f = r.f32le();  auto s = r.string();
if (r.error() || !r.atEnd()) { /* 손상 · 잘림 */ }
```

- 인코딩: LEB128 · zigzag · 리틀 엔디안 · IEEE 비트 (★ 동결). **Err**: 예외 없이 오류 플래그, 이후 읽기는 0.
- **Perf**: 쓰기는 호출자 벡터에 push_back, 읽기는 복사 없음 (`string()` 은 버퍼를 가리키는 `string_view`).

## Collections — `Axiontela::Collections`

```cpp
axiontela::SmallVector<int, 8> v;  v.push_back(1);   // 8 개까지 힙 할당 없음
axiontela::FixedString<32> name;  if (!name.assign("player")) { /* 넘침 — 내용 유지 */ }
```

- `SmallVector`: std::vector 와 같은 의미, `eraseUnordered` O(1), `shrinkToFit` 으로만 인라인 복귀.
- `FixedString<N>`: 힙 없음, 넘치면 실패 (잘라내지 않는다). **TS**: 컨테이너 하나는 한 스레드.

## IO — `Axiontela::IO`

```cpp
auto data = axiontela::io::readFile(path);                  // Result<std::string>
if (auto r = axiontela::io::writeFileAtomic(path, bytes); !r) log(r.error().describe()); // 임시 파일 + rename
axiontela::io::createDirectories(dir);
axiontela::io::replaceDirectory(staging, target);           // 폴더 통째로 교체
```

- **Err**: 모두 `Result`. Windows 에서 백신 · 색인기가 잠깐 잡은 파일은 rename 을 짧게 재시도 (`renameRetrying`, 최대 약 2초).
- **TS**: 함수는 재진입 가능. 같은 경로를 동시에 쓰는 것은 호출자가 직렬화한다.

## Platform — `Axiontela::Platform`

```cpp
auto info = axiontela::platform::currentPlatform();         // os · architecture · pointerBits · logicalProcessors
auto home = axiontela::platform::environmentVariable("HOME");   // std::optional<std::string> (UTF-8)
auto exe  = axiontela::platform::executablePath();
auto cfg  = axiontela::platform::userConfigDir("myapp", "MYAPP_CONFIG_DIR");
axiontela::platform::useUtf8Output();                      // Windows 콘솔 UTF-8
auto args = axiontela::platform::utf8Arguments(argc, argv);

std::string argv2[] = {"git", "status"};
auto result = axiontela::process::runProcess(argv2, repoDir);  // Result<ProcessResult{exitCode, output}>
auto child  = axiontela::process::spawnProcess(argv2, {.cwd = dir, .logFile = log});
```

- **Err**: 실행 파일 없음 → `NotFound`. 운영체제 실패 → `IoError` 등.
- 구현 상태: Windows 실행 검증, Linux · macOS 는 코드 경로만 있고 이 저장소에서 아직 실행 검증하지 않았다 (ROADMAP 플랫폼 표).
- **TS**: 함수는 재진입 가능. `ChildProcess` 객체 하나는 한 스레드.

## Task — `Axiontela::Task`

```cpp
axiontela::JobSystem jobs(std::thread::hardware_concurrency() - 1);   // 0 이면 제출 즉시 호출 스레드에서 실행
axiontela::JobGroup group;
jobs.submit(group, [&slot] { slot.result = compute(slot.input); });
group.wait();
axiontela::parallelFor(&jobs, count, 256, [&](axiontela::usize b, axiontela::usize e) { /* [b, e) 만 쓴다 */ });
```

- 결정론 계약: Job 은 자기 결과 칸에만 쓰고, 결과는 `wait()` 뒤 제출 순서로 읽는다 → Worker 수와 무관한 결과.
- **TS**: `submit` 은 여러 스레드에서 호출 가능. `JobGroup` 은 진행 중에 파괴하지 않는다 (단언). Job 안에서 예외 금지.
- **Perf**: 전역 큐 하나 + mutex/condvar (work-stealing 아님). 작은 Job 이 아주 많으면 `parallelFor` 의 조각 크기를 키운다.
