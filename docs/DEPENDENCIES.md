# Dependencies & SDK packaging

## 1. Axiontela 자신의 의존

| 종류 | 내용 |
|---|---|
| 자체 SDK | **없음** (최하위). GraphicsSDK · GraphicsUI · Sandbox 를 include · 링크하지 않는다 |
| 시스템 | `Threads::Threads` (Task · Threading · Profiling), Windows `shell32` (Platform — CommandLineToArgvW) · `advapi32` (System), POSIX `${CMAKE_DL_LIBS}` (Plugin — dlopen), `kernel32` (기본) |
| 서드파티 (라이브러리) | 없음 |
| 서드파티 (테스트 전용) | doctest (MIT) — `tests/third_party/`, 패키지에 들어가지 않는다 |
| 모듈 간 | `cmake/AxiontelaModuleGraph.cmake` |

## 2. 바이너리 패키지 형식

```text
Axiontela-<ver>-<os>-<arch>-<compiler>[-static-crt]/
├── include/axiontela/<module>/*.hpp        공개 헤더 (+ base/Version.hpp 생성물)
├── lib/Axiontela<Module>.lib|.a             Release
├── lib/Axiontela<Module>d.lib|.a            Debug
├── lib/cmake/Axiontela/                     AxiontelaConfig · ConfigVersion · Targets(-debug/-release)
├── docs/API.md, docs/QUICKSTART.md
├── manifest.json
├── checksums.sha256                       패키지 안 모든 파일 (manifest 포함)
├── LICENSE, THIRD_PARTY_NOTICES.md
Axiontela-<…>.zip|.tar.gz  + .sha256         아카이브 체크섬
Axiontela-<…>-symbols.zip  + .sha256         MSVC PDB (lib/Axiontela<Module>[d].pdb)
```

헤더 전용 모듈 (Time · Random · Serialization · Collections · Event) 은 `.lib` 가 없다 (INTERFACE 타깃).
`src/` · `tests/` · 연구 코드는 패키지에 들어가지 않는다 — `tools/test_consumer.cmake` 가 `.cpp/.c` 가 섞였는지 검사한다.

### manifest.json (format 1)

| 키 | 뜻 |
|---|---|
| `name` · `version` · `gitCommit` · `createdUtc` | SDK 식별 |
| `os` · `architecture` · `compiler{id,version}` · `cxxStandard` | 빌드 대상 |
| `abi{tag, compatibility, msvcRuntime}` | ABI 태그 `MAJOR.MINOR`, 0.x 는 MINOR 까지 같아야 호환, CRT 종류 |
| `configurations` · `debugPostfix` · `libraryType` | `["Debug","Release"]`, `d`, `static` |
| `modules` | 패키지에 든 모듈 |
| `dependencies` | 의존 SDK `[{name, version}]` — Axiontela 는 `[]` |
| `systemDependencies` | `["Threads"]` |
| `libraries` | `[{file, sha256}]` |
| `checksums` | `checksums.sha256` |

만들기: `cmake -DPRESET=<preset> -P tools/package.cmake` (Debug · Release 빌드 뒤). 검증: `tools/test_consumer.cmake`.
CPack (`cpack --config build/<preset>/CPackConfig.cmake`) 도 동작하지만 manifest 를 만들지 않는 보조 경로다.

## 3. 소비자 쪽 의존 관리 (SDK 공통 규격)

`packaging/consumer/AxiontelaDependency.cmake` — 다른 자체 SDK 도 같은 규격 (`<Sdk>Dependency.cmake` + 잠금 파일의 `sdks.<Sdk>`) 을 쓸 수 있게 설계했다.

### 모드

| 모드 | 동작 | 용도 |
|---|---|---|
| `PACKAGE` (기본 권장) | 잠금 파일의 URL 에서 받거나 캐시를 쓰고, SHA-256 확인 → 압축 풀기 → `find_package(Axiontela <ver> EXACT)` | 일반 개발 · CI |
| `SYSTEM` | 설치된 SDK 를 `find_package` (잠금 파일이 있으면 그 버전과 EXACT) | 배포판 · 사내 설치 |
| `SOURCE` | `add_subdirectory(<SOURCE_DIR>)` | SDK 개발 · 디버깅 |

세 모드 모두 같은 타깃 (`Axiontela::<Module>`) 을 만든다. 이미 `Axiontela::Base` 가 있으면 다시 연결하지 않는다 (한 빌드에 두 벌 금지).

### 잠금 파일 `axiontela.lock.json`

```json
{
  "format": 1,
  "sdks": {
    "Axiontela": {
      "version": "0.1.0",
      "packages": {
        "windows-x64-msvc":      { "url": "https://github.com/<owner>/Axiontela/releases/download/v0.1.0/Axiontela-0.1.0-windows-x64-msvc.zip", "sha256": "…" },
        "linux-x64-gnu":         { "url": "…tar.gz", "sha256": "…" },
        "macos-arm64-appleclang":{ "url": "…tar.gz", "sha256": "…" }
      }
    }
  }
}
```

- **최신 버전을 자동으로 받지 않는다** — 잠금 파일의 정확한 버전 · 체크섬만.
- 버전 변경 = 잠금 파일 수정 (커밋으로 리뷰). 이전 버전 복구 = 잠금 파일을 되돌린다 — 캐시에 남아 있으면 다시 받지 않는다.
- `url` 은 `https://` 또는 `file://` (사내 미러 · 오프라인).

### 캐시

`AXIONTELA_CACHE_DIR` (CMake 변수 또는 환경 변수) → 기본 Windows `%LOCALAPPDATA%/axiontela/cache`, 그 밖 `$XDG_CACHE_HOME/axiontela` · `~/.cache/axiontela`.
구조 `<cache>/Axiontela/<version>/<platform>/{archive, Axiontela-…/, .verified-<sha256>}`. 버전 · 플랫폼마다 따로라 여러 프로젝트가 공유한다.

### 검증 상태

| 항목 | 상태 |
|---|---|
| PACKAGE (file:// URL, 캐시, 체크섬, 압축 풀기, find_package EXACT) | Windows MSVC 에서 실행 검증 |
| SYSTEM | Windows MSVC 에서 실행 검증 |
| SOURCE | Windows MSVC 에서 실행 검증 |
| v0.1.0 릴리스 패키지 (체크섬 · 압축 풀기 · find_package EXACT · 링크) | Windows MSVC 에서 Sandbox 전체 빌드 · 테스트로 실행 검증 (아카이브를 캐시에 미리 둠) |
| https 다운로드 (GitHub Releases) | Windows MSVC 에서 실행 검증 — 빈 캐시에서 v0.1.0 을 받아 체크섬 · 압축 풀기 · find_package EXACT, Sandbox 전체 빌드 · CTest (OFF 기준선과 같음) |
| 잠금 파일 갱신 도구 (`update` 명령) | [계획] — 지금은 손으로 고친다 |
| 여러 SDK 간 버전 해결 (GraphicsSDK → Axiontela) | [계획] |
