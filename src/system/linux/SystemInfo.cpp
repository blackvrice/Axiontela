#include <axiontela/system/SystemInfo.hpp>

#include <sys/sysinfo.h>
#include <unistd.h>

#include <cerrno>
#include <charconv>
#include <fstream>
#include <set>
#include <string>
#include <system_error>
#include <utility>

#include "../CpuId.hpp"

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::system {
namespace {

std::error_code lastError() {
    return {errno, std::generic_category()};
}

std::string valueAfterColon(const std::string& line) {
    const auto colon = line.find(':');
    return colon == std::string::npos ? std::string{} : detail::trimmed(line.substr(colon + 1));
}

// "1234 kB" 의 앞 숫자. 숫자가 없으면 0 (예외 없음)
u64 parseLeadingU64(const std::string& s) {
    u64 v = 0;
    std::from_chars(s.data(), s.data() + s.size(), v);
    return v;
}

// /proc/meminfo 의 "Key: N kB" → 바이트. 없으면 0
u64 meminfoBytes(const std::string& key) {
    std::ifstream in("/proc/meminfo");
    std::string line;
    while (std::getline(in, line)) {
        if (line.starts_with(key) && line.size() > key.size() && line[key.size()] == ':') {
            return parseLeadingU64(valueAfterColon(line)) * 1024u;
        }
    }
    return 0;
}

} // namespace

CpuInfo cpuInfo() {
    CpuInfo info;
    const long online = sysconf(_SC_NPROCESSORS_ONLN);
    info.logicalCores = online > 0 ? static_cast<u32>(online) : 0u;
    const long line = sysconf(_SC_LEVEL1_DCACHE_LINESIZE);
    info.cacheLineBytes = line > 0 ? static_cast<u32>(line) : 0u;

    const bool haveCpuid = detail::readCpuid(info.vendor, info.brand);

    // 물리 코어: (physical id, core id) 쌍의 수. ARM 커널은 이 필드가 없을 수 있다 → 0 (알 수 없음)
    std::set<std::pair<std::string, std::string>> cores;
    std::string physicalId;
    std::ifstream in("/proc/cpuinfo");
    std::string text;
    while (std::getline(in, text)) {
        if (text.empty()) {
            physicalId.clear();
            continue;
        }
        if (text.starts_with("physical id")) {
            physicalId = valueAfterColon(text);
        } else if (text.starts_with("core id")) {
            cores.emplace(physicalId, valueAfterColon(text));
        } else if (!haveCpuid && info.brand.empty() && (text.starts_with("model name") || text.starts_with("Model"))) {
            info.brand = valueAfterColon(text);
        } else if (!haveCpuid && info.vendor.empty() && text.starts_with("CPU implementer")) {
            info.vendor = "ARM";
        }
    }
    info.physicalCores = static_cast<u32>(cores.size());
    return info;
}

Result<MemoryInfo> memoryInfo() {
    struct sysinfo si {};
    if (sysinfo(&si) != 0) {
        return makeSystemError(lastError(), "sysinfo failed");
    }
    MemoryInfo m;
    m.totalPhysicalBytes = static_cast<u64>(si.totalram) * si.mem_unit;
    // MemAvailable (커널 3.14+) 이 free 보다 실제 여유를 잘 나타낸다
    const u64 available = meminfoBytes("MemAvailable");
    m.availablePhysicalBytes = available != 0 ? available : static_cast<u64>(si.freeram) * si.mem_unit;
    return m;
}

Result<ProcessMemory> processMemoryUsage() {
    std::ifstream in("/proc/self/status");
    if (!in) {
        return makeError(ErrorCode::IoError, "cannot open /proc/self/status");
    }
    ProcessMemory pm;
    std::string line;
    while (std::getline(in, line)) {
        if (line.starts_with("VmRSS:")) {
            pm.residentBytes = parseLeadingU64(valueAfterColon(line)) * 1024u;
        } else if (line.starts_with("VmHWM:")) {
            pm.peakResidentBytes = parseLeadingU64(valueAfterColon(line)) * 1024u;
        }
    }
    if (pm.residentBytes == 0) {
        return makeError(ErrorCode::Unsupported, "VmRSS not found in /proc/self/status");
    }
    return pm;
}

} // namespace axiontela::system
