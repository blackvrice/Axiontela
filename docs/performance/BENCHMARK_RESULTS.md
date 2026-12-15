# Axiontela Core SDK — 벤치마크 기준선

> 같은 기계 · 같은 빌드 구성(Release)에서 5회 반복 실행하여 최소 · 중앙값 · 최대를 기록한다.

## v0.3.0 — 2026-12-15 (Threading & Task System)

- **환경**: Windows 11 x64, MSVC 19.44.35228, Ninja Multi-Config, `windows-msvc-release` (`axiontela_bench.exe`, 기본 배수 1)
- **측정 방법**: 각 항목당 예열(`iterations / 10 + 1`) 후 본 측정 5회 반복 (`ns/op`)

| 항목 | 연산 수 (ops) | v0.2.0 중앙값 | v0.3.0 최소 | v0.3.0 중앙값 | v0.3.0 최대 |
|---|---:|---:|---:|---:|---:|
| `fnv1a64 (64 B)` | 2,000,000 | 64.90 | 63.80 | **64.20** | 68.01 |
| `sha256 (64 B)` | 200,000 | 525.73 | 505.25 | **528.69** | 556.24 |
| `CounterRng::nextU64` | 20,000,000 | 1.09 | 1.05 | **1.06** | 1.09 |
| `ByteWriter varU + reader` | 5,000,000 | 8.78 | 8.50 | **8.66** | 8.99 |
| `SmallVector<int,8> push x8` | 2,000,000 | 18.13 | 17.44 | **17.54** | 17.90 |
| `utf16::fromUtf8 (64 B)` | 1,000,000 | 193.51 | 187.80 | **192.25** | 194.55 |
| `log::debug (level off)` | 20,000,000 | 3.46 | 3.30 | **3.37** | 3.59 |
| `JobSystem submit+wait (4 workers)` | 200,000 | 235.62 | 308.31 | **318.30** | 380.40 |
| `SlabAllocator 64B alloc+free` | 5,000,000 | 6.69 | 6.48 | **6.59** | 6.87 |
| `FlatMap<u32,u32> find (64 items)` | 10,000,000 | 6.80 | 6.37 | **6.42** | 6.62 |
| `SlotMap<u64> emplace+find+erase` | 5,000,000 | 14.69 | 14.05 | **14.11** | 14.49 |
| `MpmcQueue<u64> tryPush+tryPop` *(신규)* | 5,000,000 | — | 12.64 | **12.71** | 14.03 |

> 참고: `JobSystem submit+wait` 단일 외부 스레드 마이크로벤치는 3단계 우선순위 큐 및 Work Stealing 탐색 비용이 반영되었으며(235.62 → 318.30 ns/op), v0.12.0(Performance Optimization)에서 lock-free Chase-Lev Work-Stealing Deque로 최적화 예정.

## v0.2.0 — 2026-12-15 (Memory & Collections)

- **환경**: Windows 11 x64, MSVC 19.44.35228, Ninja Multi-Config, `windows-msvc-release` (`axiontela_bench.exe`, 기본 배수 1)
- **측정 방법**: 각 항목당 예열(`iterations / 10 + 1`) 후 본 측정 5회 반복 (`ns/op`)

| 항목 | 연산 수 (ops) | v0.1.1 중앙값 | v0.2.0 최소 | v0.2.0 중앙값 | v0.2.0 최대 |
|---|---:|---:|---:|---:|---:|
| `fnv1a64 (64 B)` | 2,000,000 | 65.72 | 64.29 | **64.90** | 70.43 |
| `sha256 (64 B)` | 200,000 | 534.92 | 516.80 | **525.73** | 564.89 |
| `CounterRng::nextU64` | 20,000,000 | 1.10 | 1.07 | **1.09** | 1.14 |
| `ByteWriter varU + reader` | 5,000,000 | 8.87 | 8.60 | **8.78** | 9.15 |
| `SmallVector<int,8> push x8` | 2,000,000 | 18.11 | 17.74 | **18.13** | 18.87 |
| `utf16::fromUtf8 (64 B)` | 1,000,000 | 195.85 | 186.99 | **193.51** | 198.98 |
| `log::debug (level off)` | 20,000,000 | 3.47 | 3.45 | **3.46** | 3.57 |
| `JobSystem submit+wait (4 workers)` | 200,000 | 245.39 | 214.12 | **235.62** | 250.70 |
| `SlabAllocator 64B alloc+free` *(신규)* | 5,000,000 | — | 6.61 | **6.69** | 6.82 |
| `FlatMap<u32,u32> find (64 items)` *(신규)* | 10,000,000 | — | 6.44 | **6.80** | 7.16 |
| `SlotMap<u64> emplace+find+erase` *(신규)* | 5,000,000 | — | 14.33 | **14.69** | 14.98 |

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
