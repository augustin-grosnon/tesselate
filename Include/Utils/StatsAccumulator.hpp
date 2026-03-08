#ifndef COMPILER_UTILS_STATSACCUMULATOR_HPP_
#define COMPILER_UTILS_STATSACCUMULATOR_HPP_

#include "Arena.hpp"

#ifdef ARENA_STATS

#include <mutex>
#include <iosfwd>

struct StatsAccumulator
{
    std::mutex mutex;
    Arena::Stats total{};

    void merge(const Arena &arena) noexcept;
    void print(std::ostream &out) const;
};

#else

struct StatsAccumulator
{
    void merge([[maybe_unused]] const Arena & /*TODO: add name for clarity*/) noexcept {}
};

#endif /* ARENA_STATS */

#endif /* COMPILER_UTILS_STATSACCUMULATOR_HPP_ */
