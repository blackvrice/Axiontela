# Axiontela Core SDK — 벤치마크 기준선

> 같은 기계 · 같은 빌드 구성(Release)에서 5회 반복 실행하여 최소 · 중앙값 · 최대를 기록한다.

## v0.1.1 — 2026-12-15 (기준선)

- **환경**: Windows 11 x64, MSVC 19.44.35228, Ninja Multi-Config, `windows-msvc-release` (`axiontela_bench.exe`, 기본 배수 1)
- **측정 방법**: 각 항목당 예열(`iterations / 10 + 1`) 후 본 측정 5회 반복 (`ns/op`)

| 항목 | 연산 수 (ops) | 최소 (ns/op) | 중앙값 (ns/op) | 최대 (ns/op) |
|---|---:|---:|---:|---:|
| `fnv1a64 (64 B)` | 2,000,000 | 65.22 | **65.72** | 66.14 |
| `sha256 (64 B)` | 200,000 | 527.86 | **534.92** | 539.45 |
| `CounterRng::nextU64` | 20,000,000 | 1.08 | **1.10** | 1.18 |
| `ByteWriter varU + reader` | 5,000,000 | 8.76 | **8.87** | 9.17 |
| `SmallVector<int,8> push x8` | 2,000,000 | 17.78 | **18.11** | 18.21 |
| `utf16::fromUtf8 (64 B)` | 1,000,000 | 189.85 | **195.85** | 214.94 |
| `log::debug (level off)` | 20,000,000 | 3.45 | **3.47** | 3.77 |
| `JobSystem submit+wait (4 workers)` | 200,000 | 237.79 | **245.39** | 255.10 |

> 참고: v0.1.1에서 `SmallVector::isInline()` 및 예외 안전 경로(`try/catch` 재할당 가드)가 정리되었으며, 향후 v0.2.0(Memory & Collections) 및 v0.12.0(Performance Optimization)에서 이 중앙값을 기준으로 회귀 및 개선 폭을 비교한다.
