# Axiontela

독립 크로스 플랫폼 C++23 기반 라이브러리. 게임 엔진 · GUI 프레임워크 · 도구 · 서버가 같이 쓰는 최하위 SDK 다.
Sandbox 의 범용 Foundation 코드를 추출해 시작했지만 Sandbox 에 의존하지 않는다.

| 모듈 | 내용 |
|---|---|
| Base | 정수 별칭 · `Result<T>`/`Error` · OS 오류 변환 · `Handle` · 버전 |
| Diagnostics | `AXIONTELA_ASSERT` · 로그 |
| Utility | FNV-1a · SHA-256 · SemVer |
| Text | UTF-8 · UTF-16 · 텍스트 위치 |
| Time | Stopwatch |
| Math | Vec2 · Vec2i |
| Random | 결정론 카운터 난수 |
| Serialization | ByteWriter · ByteReader |
| Collections | SmallVector · FixedString |
| IO | 파일 읽기 · 원자적 쓰기 |
| Platform | 플랫폼 정보 · 환경 변수 · 경로 · 콘솔 · 프로세스 |
| Task | JobSystem · parallelFor |

계획된 모듈 (Memory · Threading · Event · Profiling · System · Plugin) 과 상태: [docs/roadmap/ROADMAP.md](docs/roadmap/ROADMAP.md).

```cmake
find_package(Axiontela 0.1 CONFIG REQUIRED)
target_link_libraries(app PRIVATE Axiontela::IO Axiontela::Task)   # 또는 Axiontela::Core
```

- 시작하기: [docs/QUICKSTART.md](docs/QUICKSTART.md) · API: [docs/API.md](docs/API.md) · 구조: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
- 패키지 · 잠금 파일: [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) · Sandbox 이전: [docs/MIGRATION.md](docs/MIGRATION.md)
- 에이전트 · 기여자: [AGENTS.md](AGENTS.md)

지원: Windows x64 / MSVC (검증됨), Linux x64 / GCC · Clang, macOS arm64 / Apple Clang (구현됨, 실행 검증 전). 정적 라이브러리.
라이선스: MIT ([LICENSE](LICENSE)).
