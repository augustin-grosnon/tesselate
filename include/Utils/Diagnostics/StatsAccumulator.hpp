#ifndef UTILS_DIAGNOSTICS_STATSACCUMULATOR_HPP
#define UTILS_DIAGNOSTICS_STATSACCUMULATOR_HPP

#include "Memory/Arena.hpp"

#ifdef ARENA_STATS

#include <iosfwd>
#include <mutex>

struct StatsAccumulator
{
    std::mutex mutex;
    Arena::Stats total{};

    void merge(const Arena& arena) noexcept;
    void print(std::ostream& out) const;
};

#else

struct StatsAccumulator
{
    void merge(
        [[maybe_unused]] const Arena& /*arena*/
    ) noexcept
    {
    }
};

#endif /* ARENA_STATS */

#endif // UTILS_DIAGNOSTICS_STATSACCUMULATOR_HPP
