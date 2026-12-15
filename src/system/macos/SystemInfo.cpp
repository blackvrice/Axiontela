#include <axiontela/system/SystemInfo.hpp>

#include <mach/mach.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <string>
#include <system_error>

#include "../CpuId.hpp"

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::system {
namespace {

std::error_code lastError() {
    return {errno, std::generic_category()};
}

template <class T>
bool sysctlValue(const char* name, T& out) {
    usize size = sizeof(out);
    return sysctlbyname(name, &out, &size, nullptr, 0) == 0;
}

std::string sysctlString(const char* name) {
    usize size = 0;
    if (sysctlbyname(name, nullptr, &size, nullptr, 0) != 0 || size == 0) {
        return {};
    }
    std::string s(size, '\0');
    if (sysctlbyname(name, s.data(), &size, nullptr, 0) != 0) {
        return {};
    }
    while (!s.empty() && s.back() == '\0') {
        s.pop_back();
    }
    return s;
}

} // namespace

CpuInfo cpuInfo() {
    CpuInfo info;
    i32 logical = 0;
    i32 physical = 0;
    i64 line = 0;
    if (sysctlValue("hw.logicalcpu", logical) && logical > 0) {
        info.logicalCores = static_cast<u32>(logical);
    }
    if (sysctlValue("hw.physicalcpu", physical) && physical > 0) {
        info.physicalCores = static_cast<u32>(physical);
    }
    if (sysctlValue("hw.cachelinesize", line) && line > 0) {
        info.cacheLineBytes = static_cast<u32>(line);
    }
    if (!detail::readCpuid(info.vendor, info.brand)) {
        info.vendor = "Apple";
    }
    if (info.brand.empty()) {
        info.brand = sysctlString("machdep.cpu.brand_string");
    }
    return info;
}

Result<MemoryInfo> memoryInfo() {
    MemoryInfo m;
    u64 total = 0;
    if (!sysctlValue("hw.memsize", total)) {
        return makeSystemError(lastError(), "sysctl hw.memsize failed");
    }
    m.totalPhysicalBytes = total;

    vm_statistics64_data_t stats{};
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    const mach_port_t host = mach_host_self();
    const kern_return_t kr =
        host_statistics64(host, HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&stats), &count);
    mach_port_deallocate(mach_task_self(), host);
    if (kr != KERN_SUCCESS) {
        return makeError(ErrorCode::SystemError, "host_statistics64 failed");
    }
    const u64 page = static_cast<u64>(vm_page_size);
    m.availablePhysicalBytes =
        (static_cast<u64>(stats.free_count) + stats.inactive_count + stats.purgeable_count) * page;
    return m;
}

Result<ProcessMemory> processMemoryUsage() {
    mach_task_basic_info_data_t taskInfo{};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&taskInfo), &count) !=
        KERN_SUCCESS) {
        return makeError(ErrorCode::SystemError, "task_info failed");
    }
    ProcessMemory pm;
    pm.residentBytes = taskInfo.resident_size;
    pm.peakResidentBytes = taskInfo.resident_size_max;
    return pm;
}

} // namespace axiontela::system
