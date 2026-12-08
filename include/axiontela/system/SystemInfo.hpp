#pragma once
// CPU · 메모리 정보 (System 모듈). 진단 · 로그 · 작업자 수 결정용 — 결정론 시뮬레이션은 보지 않는다.
//
//   axiontela::system::CpuInfo cpu = axiontela::system::cpuInfo();
//   log::info("sys", "{} ({} logical / {} physical)", cpu.brand, cpu.logicalCores, cpu.physicalCores);
//   if (auto mem = axiontela::system::memoryInfo()) { mem->totalPhysicalBytes; mem->availablePhysicalBytes; }
//   if (auto rss = axiontela::system::processMemoryUsage()) { rss->residentBytes; rss->peakResidentBytes; }
//
// 규칙: 알 수 없는 값은 0 / 빈 문자열 (cpuInfo 는 실패하지 않는다). 메모리 조회 실패는 Result 오류.
// 구현: src/system/{windows,linux,macos}/. 스레드 안전: 모든 함수는 재진입 가능.

#include <string>

#include <axiontela/base/Error.hpp>
#include <axiontela/base/Types.hpp>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::system {

struct CpuInfo {
    std::string vendor;      // "GenuineIntel" · "AuthenticAMD" · "Apple" · "ARM" … (모르면 빈 문자열)
    std::string brand;       // 사람이 읽는 모델 이름
    u32 logicalCores = 0;    // 운영체제가 보는 논리 프로세서 수
    u32 physicalCores = 0;   // 0 = 알 수 없음
    u32 cacheLineBytes = 0;  // 0 = 알 수 없음
};

struct MemoryInfo {
    u64 totalPhysicalBytes = 0;
    u64 availablePhysicalBytes = 0;
};

struct ProcessMemory {
    u64 residentBytes = 0;     // 현재 물리 메모리 사용 (working set · RSS)
    u64 peakResidentBytes = 0; // 0 = 알 수 없음
};

[[nodiscard]] CpuInfo cpuInfo();
[[nodiscard]] Result<MemoryInfo> memoryInfo();
[[nodiscard]] Result<ProcessMemory> processMemoryUsage();

} // namespace axiontela::system
