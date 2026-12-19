#include "tesselate/Memory/StringInterner.hpp"

#include "tesselate/Memory/Arena.hpp"

#include <cassert>
#include <cstddef>
#include <string_view>

StringInterner::StringInterner(
    Arena& arena
)
    : arena_(arena)
    , table_(arena.resource())
{
}

auto StringInterner::intern(
    std::string_view sv
) -> std::string_view
{
    const auto it = table_.find(sv);
    if (it != table_.end())
    {
        return *it;
    }
    const std::string_view stored = arena_.copyStr(sv);
    const auto [inserted, wasInserted] = table_.insert(stored);
    assert(wasInserted && "StringInterner must insert newly copied strings exactly once");
    assert(
        *inserted == stored && "StringInterner must return the interned string that was inserted"
    );
    return *inserted;
}

auto StringInterner::size() const noexcept -> std::size_t
{
    return table_.size();
}
