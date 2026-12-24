#include <cstdio>

bool consumerSharedCheck();

int main() {
    const bool ok = consumerSharedCheck();
    std::printf("consumer_shared: %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}
