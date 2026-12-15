// Axiontela 마이크로 벤치마크. 결과는 ns/op — 같은 기계 · 같은 빌드 구성끼리만 비교한다.
// Sandbox 추출 전후 비교: 같은 소스를 Sandbox 쪽 (sbx::) 으로 빌드해 같은 표를 만든다 (docs/roadmap Phase 2).
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include <axiontela/collections/FlatMap.hpp>
#include <axiontela/collections/SlotMap.hpp>
#include <axiontela/collections/SmallVector.hpp>
#include <axiontela/diagnostics/Log.hpp>
#include <axiontela/memory/SlabAllocator.hpp>
#include <axiontela/random/CounterRng.hpp>
#include <axiontela/serialization/ByteStream.hpp>
#include <axiontela/task/JobSystem.hpp>
#include <axiontela/text/Utf16.hpp>
#include <axiontela/threading/ConcurrentQueue.hpp>
#include <axiontela/time/Stopwatch.hpp>
#include <axiontela/utility/Fnv1a.hpp>
#include <axiontela/utility/Sha256.hpp>

namespace {

volatile axiontela::u64 g_sink = 0; // 최적화로 사라지지 않게

template <class Fn>
void bench(const char* name, axiontela::u64 iterations, Fn&& fn) {
    fn(iterations / 10 + 1); // 예열
    const axiontela::Stopwatch sw;
    fn(iterations);
    const double ns = static_cast<double>(sw.elapsedNanoseconds()) / static_cast<double>(iterations);
    std::printf("%-36s %12.2f ns/op  (%llu ops)\n", name, ns, static_cast<unsigned long long>(iterations));
}

} // namespace

int main(int argc, char** argv) {
    using namespace axiontela;
    const u64 scale = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1;
    const std::string text(64, 'x');

    bench("fnv1a64 (64 B)", 2'000'000 * scale, [&](u64 n) {
        for (u64 i = 0; i < n; ++i) {
            g_sink = g_sink + fnv1a64(text);
        }
    });
    bench("sha256 (64 B)", 200'000 * scale, [&](u64 n) {
        for (u64 i = 0; i < n; ++i) {
            g_sink = g_sink + sha256(text)[0];
        }
    });
    bench("CounterRng::nextU64", 20'000'000 * scale, [&](u64 n) {
        random::CounterRng rng(42);
        for (u64 i = 0; i < n; ++i) {
            g_sink = g_sink + rng.nextU64();
        }
    });
    bench("ByteWriter varU + reader", 5'000'000 * scale, [&](u64 n) {
        std::vector<u8> buf;
        buf.reserve(16);
        for (u64 i = 0; i < n; ++i) {
            buf.clear();
            ByteWriter w(buf);
            w.varU(i);
            ByteReader r(buf);
            g_sink = g_sink + r.varU();
        }
    });
    bench("SmallVector<int,8> push x8", 2'000'000 * scale, [&](u64 n) {
        for (u64 i = 0; i < n; ++i) {
            SmallVector<int, 8> v;
            for (int k = 0; k < 8; ++k) {
                v.push_back(k);
            }
            g_sink = g_sink + v.size();
        }
    });
    bench("utf16::fromUtf8 (64 B)", 1'000'000 * scale, [&](u64 n) {
        for (u64 i = 0; i < n; ++i) {
            g_sink = g_sink + utf16::fromUtf8(text).size();
        }
    });
    bench("log::debug (level off)", 20'000'000 * scale, [&](u64 n) {
        log::setLevel(log::Level::Info);
        for (u64 i = 0; i < n; ++i) {
            log::debug("bench", "value {}", i);
        }
    });
    {
        JobSystem jobs(4);
        bench("JobSystem submit+wait (4 workers)", 200'000 * scale, [&](u64 n) {
            JobGroup group;
            std::atomic<u64> count{0};
            for (u64 i = 0; i < n; ++i) {
                jobs.submit(group, [&count] { count.fetch_add(1, std::memory_order_relaxed); });
            }
            group.wait();
            g_sink = g_sink + count.load();
        });
    }
    {
        SlabAllocator slab(256);
        bench("SlabAllocator 64B alloc+free", 5'000'000 * scale, [&](u64 n) {
            for (u64 i = 0; i < n; ++i) {
                void* p = slab.allocate(64, 16);
                g_sink = g_sink + reinterpret_cast<usize>(p);
                slab.deallocate(p, 64, 16);
            }
        });
    }
    {
        FlatMap<u32, u32> fm;
        for (u32 k = 0; k < 64; ++k) {
            fm.insertOrAssign(k * 3, k);
        }
        bench("FlatMap<u32,u32> find (64 items)", 10'000'000 * scale, [&](u64 n) {
            for (u64 i = 0; i < n; ++i) {
                const u32* p = fm.find(static_cast<u32>((i & 63u) * 3u));
                g_sink = g_sink + (p != nullptr ? *p : 0u);
            }
        });
    }
    {
        SlotMap<u64> sm;
        sm.reserve(64);
        bench("SlotMap<u64> emplace+find+erase", 5'000'000 * scale, [&](u64 n) {
            for (u64 i = 0; i < n; ++i) {
                const auto h = sm.emplace(i);
                const u64* p = sm.find(h);
                g_sink = g_sink + (p != nullptr ? *p : 0u);
                sm.erase(h);
            }
        });
    }
    {
        threading::MpmcQueue<u64> mq(1024);
        bench("MpmcQueue<u64> tryPush+tryPop", 5'000'000 * scale, [&](u64 n) {
            for (u64 i = 0; i < n; ++i) {
                (void)mq.tryPush(i);
                if (auto v = mq.tryPop()) {
                    g_sink = g_sink + *v;
                }
            }
        });
    }
    return 0;
}
