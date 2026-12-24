#include <atomic>

#include <axiontela/task/JobSystem.hpp>
#include <axiontela/threading/Thread.hpp>
#include <axiontela/utility/Sha256.hpp>

bool consumerSharedCheck() {
    axiontela::JobSystem jobs(2);
    std::atomic<int> n{0};
    axiontela::parallelFor(&jobs, 256, 16, [&](axiontela::usize b, axiontela::usize e) { n += static_cast<int>(e - b); });
    return n == 256 && axiontela::threading::hardwareThreads() > 0 &&
           axiontela::toHex(axiontela::sha256("abc")) ==
               "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
}
