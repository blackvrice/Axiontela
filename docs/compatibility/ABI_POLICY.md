# Axiontela ABI & Compatibility Policy (1.x SemVer)

## 1. 버전 및 ABI 식별자

- **SemVer 1.x 정책**: `MAJOR` 버전(`1`)이 같은 모든 릴리스(`1.0.0`, `1.0.1`, `1.0.2`, `1.1.0` 등)는 하위 ABI 호환성을 유지한다.
- **인라인 ABI 네임스페이스**: `axiontela::abi_v1` (`AXIONTELA_ABI_NAMESPACE=abi_v1`)
- **ABI 태그**: `AXIONTELA_ABI_TAG="1"` (MSVC `#pragma detect_mismatch("axiontela_abi", "1")`로 0.x와 1.x 혼용 링크 차단)
- **CMake 패키지 호환성**: `SameMajorVersion`
- **C11 ABI 버전**: `AXIONTELA_C_ABI_VERSION=1`

## 2. 1.x 패치/마이너 릴리스에서 금지되는 변경

- 공개 함수 시그니처, 반환 타입, `noexcept` 규격 변경
- 공개 클래스/구조체의 크기(`sizeof`), 정렬(`alignof`), 멤버 배치, 가상 함수 테이블(vtable) 변경
- `enum class` 기존 열거자의 숫자 값 변경 (신규 항목은 끝에만 추가, `kLastErrorCode` 갱신)
- C ABI(`axiontela_c.h`) 기존 export 심볼 이름·매개변수·반환 타입 변경
- CMake exported target 이름(`Axiontela::Core`, `Axiontela::<Module>`, `Axiontela::C`) 변경

## 3. 헤더 전용 vs 바이너리 패치 적용 범위

- **공유 라이브러리(`Axiontela::C`)**: 동일 `AXIONTELA_C_ABI_VERSION` 내에서는 소비자 재컴파일 없이 드롭인 교체로 패치가 즉시 반영된다.
- **정적 라이브러리(`Axiontela::Task` 등)**: 구현(`.cpp`) 패치 반영을 위해 소비자 재링크가 필요하다.
- **헤더 전용 구현(`MemoryStream.hpp`, `BufferedStream.hpp`, `TextUtil.hpp`, `Deadline.hpp`)**: 소비자 번역 단위에 인라인되므로 패치 반영을 위해 재컴파일이 필요하다.
