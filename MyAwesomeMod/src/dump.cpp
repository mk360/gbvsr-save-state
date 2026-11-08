#include "dump.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <algorithm>
#include <cstdint>
#include <fstream>

namespace
{
    bool is_readable(DWORD protect)
    {
        if (protect & (PAGE_GUARD | PAGE_NOACCESS)) return false;
        switch (protect & 0xFF)
        {
        case PAGE_READONLY:
        case PAGE_READWRITE:
        case PAGE_WRITECOPY:
        case PAGE_EXECUTE_READ:
        case PAGE_EXECUTE_READWRITE:
        case PAGE_EXECUTE_WRITECOPY:
            return true;
        default:
            return false;
        }
    }

    // How many bytes from `start` (up to `size`) are readable without a gap.
    std::size_t readable_span(const std::uint8_t* start, std::size_t size)
    {
        std::size_t total = 0;
        while (total < size)
        {
            const std::uint8_t* cur = start + total;
            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQuery(cur, &mbi, sizeof(mbi)) == 0) break;
            if (mbi.State != MEM_COMMIT || !is_readable(mbi.Protect)) break;

            const auto* region_end = static_cast<const std::uint8_t*>(mbi.BaseAddress) + mbi.RegionSize;
            const std::size_t avail = static_cast<std::size_t>(region_end - cur);
            total += std::min(avail, size - total);
        }
        return total;
    }
}

std::size_t dump_memory(const void* address, std::size_t size, const std::string& path)
{
    if (address == nullptr || size == 0) return 0;

    const auto* start = static_cast<const std::uint8_t*>(address);
    const std::size_t len = readable_span(start, size);
    if (len == 0) return 0;

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return 0;

    out.write(reinterpret_cast<const char*>(start), static_cast<std::streamsize>(len));
    return out ? len : 0;
}