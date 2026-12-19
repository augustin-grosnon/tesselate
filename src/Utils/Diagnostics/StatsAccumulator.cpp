#include "Utils/Diagnostics/StatsAccumulator.hpp"

#ifdef ARENA_STATS

#include <algorithm>
#include <iomanip>
#include <ostream>

void StatsAccumulator::merge(const Arena &arena) noexcept
{
    const Arena::Stats s = arena.getStats();
    std::scoped_lock lock(mutex);
    total.totalBytesRequested += s.totalBytesRequested;
    total.totalBytesConsumed  += s.totalBytesConsumed;
    total.allocationCount     += s.allocationCount;
    total.blockAllocCount     += s.blockAllocCount;
    total.dtorCount           += s.dtorCount;
    total.blockCount          += s.blockCount;
    total.liveBytes           += s.liveBytes;
    total.peakBytesAllocated   = std::max(total.peakBytesAllocated, s.peakBytesAllocated);
    if (total.blockSize == 0) { total.blockSize = s.blockSize; }
}

void StatsAccumulator::print(std::ostream &out) const
{
    const auto &s = total;
    const size_t padding = (s.totalBytesConsumed >= s.liveBytes)
                            ? s.totalBytesConsumed - s.liveBytes
                            : 0;
    const double padPct = (s.totalBytesConsumed > 0)
                           ? 100.0 * static_cast<double>(padding)
                           / static_cast<double>(s.totalBytesConsumed)
                           : 0.0;
    const size_t capacity = (s.blockSize > 0) ? s.blockCount * s.blockSize : 1;
    const double utilPct = (capacity > 0)
                            ? 100.0 * static_cast<double>(s.totalBytesConsumed)
                            / static_cast<double>(capacity)
                            : 0.0;
    const double avgAlloc = (s.allocationCount > 0)
                             ? static_cast<double>(s.totalBytesRequested)
                             / static_cast<double>(s.allocationCount)
                             : 0.0;

    out << "┌─────────────────────────────────────────────────┐\n"
#ifdef ARENA_USE_SYSTEM_ALLOC
        << "│  System Allocator Statistics (via Arena) [agg]  │\n"
#else
        << "│        Aggregated Arena Memory Statistics       │\n"
#endif
        << "├─────────────────────────────────────┬───────────┤\n";

    auto row = [&](const char *label, size_t value)
    {
        out << "│  " << std::left << std::setw(35) << label
            << "│ " << std::right << std::setw(9) << value << " │\n";
    };
    auto rowf = [&](const char *label, double value, int prec = 2)
    {
        out << "│  " << std::left << std::setw(35) << label
            << "│ " << std::right << std::setw(8) << std::fixed
            << std::setprecision(prec) << value << "% │\n";
    };
    auto rowdbl = [&](const char *label, double value, int prec = 1)
    {
        out << "│  " << std::left << std::setw(35) << label
            << "│ " << std::right << std::setw(8) << std::fixed
            << std::setprecision(prec) << value << "  │\n";
    };

    row("Allocations", s.allocationCount);
    row("Bytes requested", s.totalBytesRequested);
    row("Bytes consumed (w/ padding)", s.totalBytesConsumed);
    row("Padding overhead (B)", padding);
    rowf("Padding overhead", padPct);
    row("Peak bytes allocated (per arena)", s.peakBytesAllocated);
    row("Live bytes allocated", s.liveBytes);
    row("Blocks (active)", s.blockCount);
    row("Total block allocs", s.blockAllocCount);
    row("Block size (B)", s.blockSize);
    rowf("Block utilization", utilPct);
    rowdbl("Avg allocation size (B)", avgAlloc);
    row("Dtors registered (live)", s.dtorCount);

    out << "└─────────────────────────────────────┴───────────┘\n";
}

#endif  /* ARENA_STATS */
