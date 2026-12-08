#include <doctest/doctest.h>

#include <axiontela/system/SystemInfo.hpp>

using namespace axiontela;

TEST_CASE("cpuInfo reports at least one logical core") {
    const system::CpuInfo cpu = system::cpuInfo();
    CHECK(cpu.logicalCores >= 1);
    CHECK(cpu.physicalCores <= cpu.logicalCores);
    if (cpu.cacheLineBytes != 0) {
        CHECK(cpu.cacheLineBytes >= 16);
        CHECK(cpu.cacheLineBytes <= 512);
    }
    MESSAGE("cpu: ", cpu.vendor, " | ", cpu.brand, " | logical ", cpu.logicalCores, " physical ", cpu.physicalCores,
            " line ", cpu.cacheLineBytes);
}

TEST_CASE("memoryInfo is plausible") {
    auto mem = system::memoryInfo();
    REQUIRE_MESSAGE(mem.has_value(), (mem ? "" : mem.error().describe()));
    CHECK(mem->totalPhysicalBytes >= 64ull * 1024 * 1024);
    CHECK(mem->availablePhysicalBytes <= mem->totalPhysicalBytes);
}

TEST_CASE("processMemoryUsage is non-zero") {
    auto pm = system::processMemoryUsage();
    REQUIRE_MESSAGE(pm.has_value(), (pm ? "" : pm.error().describe()));
    CHECK(pm->residentBytes > 0);
    if (pm->peakResidentBytes != 0) {
        CHECK(pm->peakResidentBytes >= pm->residentBytes);
    }
}
