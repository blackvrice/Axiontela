# Axiontela API (0.3)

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
- `Uuid` (`utility/Uuid.hpp`): `generateV4()` (random_device 시드, 스레드별) · `fromRandomBits(hi, lo)` (결정론) · `parse` → `Result<Uuid>` · `toString` (소문자) · 비교 가능. 보안 토큰 용도가 아니다.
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

```cpp
axiontela::FramePacer pacer(std::chrono::microseconds(16'667));  pacer.waitForNextFrame();   // sleep + 짧은 spin
axiontela::FixedTimestep step(std::chrono::milliseconds(50));    for (auto n = step.advance(dt); n > 0; --n) tick();
axiontela::Timer t(std::chrono::seconds(3));  if (t.expired()) { … }
```

- `FramePacer`: 한 프레임 넘게 밀리면 따라잡지 않고 기준을 다시 잡는다. `FixedTimestep`: 한 번에 최대 틱 수 (기본 8) — 넘친 시간은 `droppedTime()`.

## Math — `Axiontela::Math`

```cpp
using namespace axiontela;
Vec3 n = normalize(cross(b - a, c - a));                    // 0 벡터 → 0 벡터
Quat q = Quat::fromAxisAngle({0, 1, 0}, radians(90.0f));
Mat4 world = Mat4::translation(pos) * Mat4::rotation(q) * Mat4::scale({2, 2, 2});
Vec3 p = transformPoint(world, {1, 0, 0});
if (auto inv = inverse(world)) { … } else { /* 특이 행렬 */ }
Quat mid = slerp(q0, q1, 0.5f);
```

- `Vec2` · `Vec2i` (이전), `Vec3` · `Vec4` (`dot cross length normalize lerp`), `Quat` (해밀턴 곱, `rotate`, `slerp`), `Mat4` (column-major, `columns[c]`, `at(row, col)`, TRS · `transpose` · `inverse` → `std::optional` · `determinant`), `MathUtil` (`kPi radians degrees smoothstep approxEqual`).
- 좌표계 · 투영 행렬 (그래픽스 API 마다 다름) 은 넣지 않는다 — 그래픽스 SDK 의 몫.
- f32 연산은 플랫폼 · 컴파일러 플래그에 따라 마지막 비트가 다를 수 있다 → 결정론 시뮬레이션 상태에 쓰지 않는다 (Random · 정수 연산 사용).
- **TS**: 값 타입 — 공유 읽기 안전.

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
- `BitWriter` · `BitReader` (`serialization/BitStream.hpp`, 신규 — 동결 아님): LSB-first 비트 단위, `write(v, bits)` · `writeSigned` (zigzag) · `writeBool` · `alignToByte`. 끝을 넘으면 오류 플래그.

## Collections — `Axiontela::Collections`

```cpp
axiontela::SmallVector<int, 8> v;  v.push_back(1);   // 8 개까지 힙 할당 없음
axiontela::FixedString<32> name;  if (!name.assign("player")) { /* 넘침 — 내용 유지 */ }
```

- `SmallVector`: std::vector 와 같은 의미, `eraseUnordered` O(1), `shrinkToFit` 으로만 인라인 복귀.
- `StaticVector<T, N>`: 힙 할당 없는 고정 최대 용량 벡터 (`tryPushBack`/`tryEmplaceBack` 실패 반환).
- `FixedString<N>`: 힙 없음, `assign`/`append`/`clear`/`startsWith`/`endsWith`/`c_str`/`<=>`/`std::hash`, 넘치면 실패 (잘라내지 않는다). **TS**: 컨테이너 하나는 한 스레드.
- `RingBuffer<T, N>`: 인라인 고정 용량 FIFO. `tryPush` (가득 차면 false) · `pushOverwrite` (가장 오래된 것 덮어씀) · `popFront` (빈 버퍼는 단언), 인덱스 0 = 가장 오래된 것.
- `SparseSet<T>`: u32 키 → 값, 값은 연속 배열 (순회 빠름). `emplace` · `erase` (swap-pop — 순서 바뀜) · `find` · `shrinkToFit` · `keys()` · `values()`.
- `FlatMap<K, V>` · `FlatSet<K>`: 정렬된 연속 `std::vector` 기반 이진 탐색 O(log N) 맵/집합 (이종 키 조회 지원).
- `SlotMap<T, Tag>`: `Handle<Tag>` 세대 핸들 기반 밀집 슬롯 맵 (O(1) 삽입·조회·삭제, 댕글링 핸들 탐지).
- `StableVector<T, ChunkSize>`: 청크 기반 벡터 — 추가 시 기존 원소 포인터 · 참조가 무효화되지 않는다.
- `DynamicBitSet`: `u64` 워드 배열 기반 동적 비트셋 (`count`, `findFirstSet`, `findFirstZero`, `&`/`|`/`^`).
- `FreeList`: O(1) 정수 인덱스 할당 · LIFO 재활용.
- `IntrusiveList<T, Hook>`: 힙 할당 없는 침습형 이중 연결 리스트 (O(1) 노드 삽입 · 제거).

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
- 구현 상태: Windows (로컬 + CI), Linux · macOS (CI) 실행 검증 완료 (ROADMAP 플랫폼 표).
- **TS**: 함수는 재진입 가능. `ChildProcess` 객체 하나는 한 스레드.

## Memory — `Axiontela::Memory`

```cpp
axiontela::Arena arena(64 * 1024);                 // 프레임 · 로딩 임시 메모리
auto* verts = arena.allocateArray<Vertex>(n);      // trivially destructible 만 — 소멸자를 부르지 않는다
auto m = arena.mark();  /* … */  arena.rewind(m);  // 또는 arena.reset() (블록은 남는다), release() (반납)

axiontela::ObjectPool<Particle> pool(256);         // 같은 크기 객체 — O(1) 할당 · 해제, 해제 칸 LIFO 재사용
Particle* p = pool.create(args...);  pool.destroy(p);

axiontela::TrackingResource tracker;               // std::pmr upstream 통계
std::pmr::vector<int> v(&tracker);  auto s = tracker.stats();   // bytesInUse · peakBytes · allocations · deallocations
```

- `isPowerOfTwo` · `alignUp` · `alignDown` · `alignOffset` · `isAligned` · `alignedAlloc`/`alignedFree` (`memory/Alignment.hpp`).
- `Arena` + `ArenaResource` (`std::pmr` 어댑터), `LinearAllocator` · `StackAllocator` · `ScratchAllocator` · `threadScratchArena()` (`memory/LinearAllocator.hpp`).
- `Pool` · `ObjectPool` (`capacity`/`usedBytes`/`reservedBytes`), `FreeListAllocator` (분할 · 인접 병합 · `fragmentationRatio()`), `SlabAllocator` + `SlabResource` (16B~2048B 8개 클래스, 최대 64B 정렬), `PageAllocator` (OS 페이지 할당 — `VirtualAlloc`/`mmap`, `Result<PageAllocation>`).
- `TrackingResource` + `ScopedAllocationTag` (태그별 통계 `tagStats`/`allTagStats`) + `BudgetResource` (바이트 예산 상한 · 초과 시 `std::bad_alloc`).
- **Err**: `Arena`/`Linear`/`Stack`/`FreeList`/`Pool`/`Slab` 할당 실패는 `nullptr`, `PageAllocator` 는 `Result<PageAllocation>`, `std::pmr` 어댑터는 `std::bad_alloc`.
- **TS**: 개별 할당기 인스턴스는 한 스레드 (`threadScratchArena()` 는 스레드별 독립 인스턴스). `TrackingResource` · `BudgetResource` · `PageAllocator` · `ScopedAllocationTag` 는 스레드 안전.

## Threading — `Axiontela::Threading`

```cpp
axiontela::threading::setCurrentThreadName("io-worker");     // Result<void> — 긴 이름은 플랫폼 한도로 자른다
auto name = axiontela::threading::currentThreadName();       // Result<std::string>
unsigned n = axiontela::threading::hardwareThreads();         // 최소 1
axiontela::threading::SpinLock lock;  std::lock_guard g(lock);  // 아주 짧은 임계 구역만
axiontela::threading::SpscQueue<Msg, 1024> q;  q.tryPush(m);  while (auto x = q.tryPop()) { … }
```

- 표준에 있는 것 (`std::thread` · `std::mutex` · `std::atomic` · `std::jthread`) 은 그대로 쓴다. 여기에는 표준에 없는 것만 둔다.
- 스레드 제어: `setCurrentThreadName` / `currentThreadName`, `setCurrentThreadAffinity(u64 mask)` (Windows · Linux 지원, macOS `ErrorCode::Unsupported`), `setCurrentThreadPriority(ThreadPriority)` (호출한 스레드만 — Linux 는 스레드별 nice, macOS 는 `pthread_setschedparam`), `currentThreadId()`, `hardwareThreads()`, `cpuRelax()`.
- 동기화 · 큐: `SpinLock` (스핀/yield/`atomic::wait` 백오프), `AtomicEvent` (C++20 `atomic::wait`/`notify_all`), `SpscQueue<T, N>`, `MpscQueue<T>` (lock-free), `MpmcQueue<T>` (Vyukov lock-free 링), `BoundedQueue<T>` (블로킹 · 타임아웃 · `close()`).
- **Err**: 운영체제 실패 → `makeSystemError`, 미지원 플랫폼 → `ErrorCode::Unsupported`. **TS**: 각 큐 계약에 명시된 동시 접근 안전.
- 구현 상태: Windows (로컬 + CI), Linux · macOS (CI) 실행 검증 완료 (ROADMAP 플랫폼 표).

## Event — `Axiontela::Event`

```cpp
axiontela::Signal<int> changed;
axiontela::ScopedConnection c = changed.connect([](int v) { … });  // c 가 사라지면 끊긴다
changed.emit(3);

axiontela::EventQueue events;
auto sub = events.subscribe<Resized>([](const Resized& e) { … });
events.publish(Resized{800, 600});       // 즉시
events.enqueue(Resized{1024, 768});      // 아무 스레드 → dispatchQueued() 에서 전달
```

- emit 중 connect 한 슬롯은 그 emit 에서 부르지 않고, 끊은 슬롯은 (아직이면) 부르지 않는다. Signal 이 먼저 사라져도 Connection 은 안전.
- **TS**: `Signal` 은 한 스레드. `EventQueue::enqueue` 만 여러 스레드 (mutex), 나머지는 소유 스레드.

## Profiling — `Axiontela::Profiling`

```cpp
axiontela::profiling::setEnabled(true);
{ AXIONTELA_PROFILE_SCOPE("update"); … }                 // 이름은 문자열 리터럴 (포인터만 저장)
std::string json = axiontela::profiling::exportChromeTrace();   // chrome://tracing · Perfetto
axiontela::profiling::clear();
```

- 꺼져 있으면 스코프 비용은 atomic load 하나. `AXIONTELA_PROFILING=0` 으로 매크로를 완전히 뺄 수 있다.
- 스레드당 최대 65536 개 — 넘치면 버리고 `droppedEvents()` 증가.
- **TS**: 기록은 스레드별 버퍼 (잠금 없음). `exportChromeTrace` · `clear` 는 기록이 멈춘 뒤 부른다.

## Task — `Axiontela::Task`

```cpp
axiontela::JobSystem jobs(std::thread::hardware_concurrency() - 1);   // 0 이면 제출 즉시 호출 스레드에서 실행
axiontela::JobGroup group;
jobs.submit(group, [&slot] { slot.result = compute(slot.input); });
group.wait();
axiontela::parallelFor(&jobs, count, 256, [&](axiontela::usize b, axiontela::usize e) { /* [b, e) 만 쓴다 */ });
```

- 결정론 계약: Job 은 자기 결과 칸에만 쓰고, 결과는 `wait()` 뒤 제출 순서로 읽는다 → Worker 수와 무관한 결과. `ExecutionMode::Deterministic` 은 워커를 만들지 않고 호출 스레드에서 결정론적 순서로 즉시 실행한다.
- 스케줄링: 워커별 로컬 큐 + Work Stealing + `TaskPriority::{High, Normal, Low}` + `shutdown()` 우아한 종료. 워커 내부 중첩 `JobGroup::wait()` 는 work-helping 으로 스레드 풀 기아 데드락을 방지한다.
- 병렬 알고리즘: `parallelFor`, `parallelReduce` (청크 순서 결합), `parallelTransform`.
- 비동기 · DAG (`task/TaskScheduler.hpp`): `scheduleTask` → `TaskHandle<T>` (`wait`, `waitFor`, `get` → `Result<T>`, `.then()` Continuation), `CancellationSource`/`CancellationToken`, `TaskGraph` (DAG 의존성 · 순환 검출 `validate()` · `run()`).
- **TS**: `submit`/`submitDetached`/`scheduleTask`/`TaskHandle`/`CancellationSource` 멀티스레드 안전. `JobGroup` 은 진행 중에 파괴하지 않는다 (단언). Job 안에서 예외 금지.
## System — `Axiontela::System`

```cpp
auto cpu = axiontela::system::cpuInfo();            // vendor · brand · logicalCores · physicalCores · cacheLineBytes (모르면 0/빈 값)
auto mem = axiontela::system::memoryInfo();         // Result<MemoryInfo{totalPhysicalBytes, availablePhysicalBytes}>
auto rss = axiontela::system::processMemoryUsage(); // Result<ProcessMemory{residentBytes, peakResidentBytes}>
```

- 구현: `src/system/windows` (GetLogicalProcessorInformationEx · GlobalMemoryStatusEx · K32GetProcessMemoryInfo), `linux` (sysconf · /proc), `macos` (sysctl · mach). x86 은 CPUID 로 vendor · brand.
- **Err**: 메모리 조회 실패 → `makeSystemError` / `SystemError`. **TS**: 재진입 가능.
- 구현 상태: Windows (로컬 + CI), Linux · macOS (CI) 실행 검증 완료 (ROADMAP 플랫폼 표).

## Plugin — `Axiontela::Plugin`

```cpp
auto lib = axiontela::DynamicLibrary::open(dir / axiontela::DynamicLibrary::fileName("ext"));   // ext.dll · libext.so · libext.dylib
auto fn  = lib->function<int(int, int)>("ext_add");          // Result<int(*)(int, int)>

// 플러그인: AXIONTELA_PLUGIN_EXPORT const axiontela::PluginDescriptor* axiontela_plugin_descriptor();
auto plugin = axiontela::loadPlugin(path, /*hostApiVersion=*/3);   // Result<LoadedPlugin{library, name, version, apiVersion}>
```

- **Err**: 파일 없음 → `NotFound`, 로드 실패 → `SystemError`, 심볼 없음 → `NotFound`, 설명자 없음 → `ValidationFailed`, ABI · API 버전 다름 → `VersionMismatch`.
- `DynamicLibrary` 가 사라지면 언로드된다 — 그 뒤 함수 포인터를 쓰면 안 된다. 경계는 `extern "C"` 권장 (CRT · 컴파일러가 같아야 C++ 타입 교환 가능).
- **TS**: 객체 하나는 한 스레드. POSIX 는 `dlopen(RTLD_NOW | RTLD_LOCAL)`.
- Axiontela 자체의 동적 라이브러리 빌드 (`BUILD_SHARED_LIBS=ON`) 를 지원한다 (기본 배포 바이너리 패키지는 정적 라이브러리, 동적 바이너리 패키지는 `[계획]`).

