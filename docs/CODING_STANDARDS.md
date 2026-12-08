# Coding standards

Sandbox (`docs/12-CODING-STANDARDS.md`) 와 GraphicsSDK 의 규칙을 이어받는다. 포맷은 `.clang-format` (Sandbox 와 같다).

## 이름

| 대상 | 규칙 | 예 |
|---|---|---|
| 네임스페이스 | 소문자. 헤더 · 소스에서는 ABI 태그와 함께 연다: `namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::io {` (Version.hpp). 사용은 `axiontela::io::` | `axiontela`, `axiontela::io`, `axiontela::platform` |
| 타입 · enum · enum 값 | PascalCase | `JobSystem`, `ErrorCode::NotFound` |
| 함수 · 변수 · 필드 | camelCase | `writeFileAtomic`, `logicalProcessors` |
| private 멤버 | `m_` 접두 | `m_queue` |
| 상수 | `k` 접두 | `kMaxWorkers` |
| 매크로 | `AXIONTELA_` 접두 대문자 | `AXIONTELA_ASSERT` |
| 파일 | PascalCase.hpp/.cpp, 테스트 `test_<topic>.cpp` | `FileIo.hpp` |

## 규칙

1. C++23. `std::expected` · `std::format` · `std::span` · `std::filesystem` 을 쓴다. 표준에 있는 것을 다시 만들지 않는다.
2. 실패 가능 → `Result<T>`. 예외를 밖으로 내지 않는다 (`std::filesystem` 은 `error_code` 오버로드만). 불변식 → `AXIONTELA_ASSERT`.
3. 미지원은 `ErrorCode::Unsupported`. 오류를 성공 · 0 · 빈 결과로 바꾸지 않는다.
4. RAII. 소유 = 값 / `unique_ptr`. 공유 소유 (`shared_ptr`) 는 근거가 있을 때만.
5. 공개 헤더에 운영체제 헤더 · 구현 세부를 넣지 않는다 (pImpl 또는 `src/` 의 선언).
6. 과도한 템플릿 · 상속을 피한다. 가상 함수는 실제 다형성이 필요할 때만.
7. 핫 경로의 할당 · 락은 측정 근거와 함께 추가한다.
8. 스레드 안전성을 공개 타입 · 함수마다 적는다.
9. 결정론 코드 (★ 동결) 는 바꾸지 않는다 — ARCHITECTURE.md 4장.
10. 주석은 "왜" (수명 · 동기화 · 플랫폼 차이 · 결정론 가정) 를 적는다. 자명한 코드는 주석 없이.
11. 경고 0: MSVC `/W4 /permissive-`, GCC/Clang `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wold-style-cast`. 프리셋은 경고를 오류로 다룬다.

## 리뷰 체크리스트

- [ ] 새 include 가 모듈 그래프를 지키는가 (`ctest -R ModuleDependencies`)
- [ ] 공개 API 에 예제 · 오류 · 스레드 안전성이 적혀 있는가 (헤더 머리말 + API.md)
- [ ] 단위 테스트가 그 모듈만 링크해서 통과하는가
- [ ] 플랫폼별 코드가 검증한 플랫폼과 아닌 플랫폼을 구분해 기록되었는가
- [ ] SOURCE_MAP.md · DEVELOPMENT_LOG.md 갱신
