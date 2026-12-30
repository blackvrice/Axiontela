# Axiontela

독립 크로스 플랫폼 C++23 기반 라이브러리 (현재 버전: **v1.0.2**, ABI: **`abi_v1` / Tag `1`**, C11 ABI: **v1**).
게임 엔진 · GUI 프레임워크 · 도구 · 서버가 같이 쓰는 최하위 Foundation SDK 다.
Sandbox 의 범용 Foundation 코드를 추출해 시작했지만 Sandbox 에 의존하지 않는다.

| 모듈 | 내용 |
|---|---|
| Base | 정수 별칭 · `Result<T>`/`Error` · OS 오류 변환 · `Handle` · 버전 (`abi_v1`, `SameMajorVersion`) |
| Diagnostics | `AXIONTELA_ASSERT` · `AXIONTELA_VERIFY` · 로그 (`recentLines`) · `RingBufferLogSink` |
| Utility | FNV-1a (동결) · CRC-32 / CRC-32C · SHA-256 · SemVer · UUID (v4) |
| Text | UTF-8 · UTF-16 · 엄격한 RFC 3629 UTF-32 · 텍스트 위치 (`TextPosition`) · `TextUtil` (`parseInt`/`parseDouble`) |
| Time | Stopwatch · Timer · FramePacer · FixedTimestep · `Deadline` |
| Math | Vec2 · Vec2i · Vec3 · Vec4 · Quat · Mat3 · Mat4 · Aabb2 · Aabb3 · MathUtil |
| Random | 결정론 카운터 난수 (`CounterRng`, 동결) · OS CSPRNG (`SecureRandom`) |
| Serialization | ByteWriter · ByteReader (동결) · BitWriter · BitReader |
| Collections | SmallVector · StaticVector · FixedString · RingBuffer · SparseSet · FlatMap · FlatSet · SlotMap · StableVector · DynamicBitSet · FreeList · IntrusiveList |
| IO | 파일 읽기 · 원자적 쓰기 · 디렉터리 교체 · `MemoryReader`/`MemoryWriter` · `BufferedReader`/`BufferedWriter` |
| Platform | 플랫폼 정보 · 환경 변수 · 경로 · 콘솔 · 프로세스 |
| Memory | Alignment · Arena/ArenaResource · Linear/Stack/Scratch · Pool/ObjectPool · FreeList · Slab/SlabResource · PageAllocator · Tracking/Tagging/Budget (`std::pmr`) |
| Threading | 스레드 이름 · CPU Affinity · 우선순위 · Thread ID · SpinLock/AtomicEvent · SPSC/MPSC/MPMC/BoundedQueue |
| Event | Signal · ScopedConnection · EventQueue |
| Profiling | CPU 구간 측정 · Chrome Trace JSON 내보내기 |
| Task | Work-Stealing JobSystem · Priority · Deterministic 모드 · parallelFor/Reduce/Transform · TaskHandle/Continuation/Cancel · TaskGraph (DAG) · `IExecutorHook`/`JobSystemExecutorAdapter` |
| System | CPU · 물리 메모리 · 프로세스 메모리 정보 |
| Plugin | DynamicLibrary · PluginDescriptor · loadPlugin · `PluginRegistry` (의존성 위상 정렬) |
| **C11 ABI (`Axiontela::C`)** | 순수 C11 공유 라이브러리 (`axiontela_c.h`, `axiontela_c.dll` / `libaxiontela_c.so` / `libaxiontela_c.dylib`, ABI v1) |

버전별 개발 로드맵과 릴리스 문서: [docs/roadmap/VERSION_ROADMAP.md](docs/roadmap/VERSION_ROADMAP.md) · [docs/releases/v1.0.2.md](docs/releases/v1.0.2.md) · [docs/compatibility/ABI_POLICY.md](docs/compatibility/ABI_POLICY.md).

```cmake
# C++23 모듈 사용
find_package(Axiontela 1.0 CONFIG REQUIRED)
target_link_libraries(app PRIVATE Axiontela::IO Axiontela::Task)   # 또는 Axiontela::Core

# 순수 C11 ABI 컴포넌트 요청 (v1.0.2+)
find_package(Axiontela 1.0 CONFIG REQUIRED COMPONENTS C)
target_link_libraries(c_app PRIVATE Axiontela::C)
```

- 시작하기: [docs/QUICKSTART.md](docs/QUICKSTART.md) · API: [docs/API.md](docs/API.md) · 구조: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
- 패키지 · 잠금 파일: [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) · 벤치마크: [docs/performance/BENCHMARK_RESULTS.md](docs/performance/BENCHMARK_RESULTS.md)
- 검증 보고서: [docs/validation/v1.0.2-validation.md](docs/validation/v1.0.2-validation.md) · 에이전트 · 기여자: [AGENTS.md](AGENTS.md)

지원: Windows x64 / MSVC (로컬 + CI 검증), Linux x64 / GCC · Clang (CI 검증), macOS arm64 / Apple Clang (CI 검증). 정적 라이브러리(기본 배포 패키지) 및 동적 라이브러리(`BUILD_SHARED_LIBS=ON`) 지원.
라이선스: MIT ([LICENSE](LICENSE)).
