#include <axiontela/system/SystemInfo.hpp>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>

#include <bit>
#include <system_error>
#include <vector>

#include "../CpuId.hpp"

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::system {
namespace {

std::error_code lastError() {
    return {static_cast<int>(GetLastError()), std::system_category()};
}

void readTopology(CpuInfo& info) {
    DWORD bytes = 0;
    GetLogicalProcessorInformationEx(RelationAll, nullptr, &bytes);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes == 0) {
        return;
    }
    std::vector<unsigned char> buffer(bytes);
    auto* base = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buffer.data());
    if (!GetLogicalProcessorInformationEx(RelationAll, base, &bytes)) {
        return;
    }
    u32 physical = 0;
    u32 logical = 0;
    for (DWORD offset = 0; offset < bytes;) {
        if (bytes - offset < sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)) {
            break;
        }
        auto* item = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buffer.data() + offset);
        if (item->Size == 0 || item->Size > bytes - offset) {
            break;
        }
        if (item->Relationship == RelationProcessorCore) {
            ++physical;
            for (WORD g = 0; g < item->Processor.GroupCount; ++g) {
                logical += static_cast<u32>(std::popcount(static_cast<u64>(item->Processor.GroupMask[g].Mask)));
            }
        } else if (item->Relationship == RelationCache && item->Cache.Level == 1 && info.cacheLineBytes == 0) {
            info.cacheLineBytes = item->Cache.LineSize;
        }
        offset += item->Size;
    }
    info.physicalCores = physical;
    if (logical != 0) {
        info.logicalCores = logical;
    }
}

} // namespace

CpuInfo cpuInfo() {
    CpuInfo info;
    SYSTEM_INFO si{};
    GetNativeSystemInfo(&si);
    info.logicalCores = si.dwNumberOfProcessors;
    readTopology(info);
    if (!detail::readCpuid(info.vendor, info.brand)) {
        // ARM64: 레지스트리의 프로세서 이름
        char name[256] = {};
        DWORD size = sizeof(name);
        if (RegGetValueA(HKEY_LOCAL_MACHINE, R"(HARDWARE\DESCRIPTION\System\CentralProcessor\0)", "ProcessorNameString",
                         RRF_RT_REG_SZ, nullptr, name, &size) == ERROR_SUCCESS) {
            info.brand = detail::trimmed(name);
        }
        info.vendor = "ARM";
    }
    return info;
}

Result<MemoryInfo> memoryInfo() {
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (!GlobalMemoryStatusEx(&status)) {
        return makeSystemError(lastError(), "GlobalMemoryStatusEx failed");
    }
    return MemoryInfo{status.ullTotalPhys, status.ullAvailPhys};
}

Result<ProcessMemory> processMemoryUsage() {
    PROCESS_MEMORY_COUNTERS counters{};
    if (!K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) {
        return makeSystemError(lastError(), "GetProcessMemoryInfo failed");
    }
    return ProcessMemory{counters.WorkingSetSize, counters.PeakWorkingSetSize};
}

} // namespace axiontela::system
