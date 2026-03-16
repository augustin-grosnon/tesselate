#include "Memory/StringInterner.hpp"
#include "Memory/Arena.hpp"
#include <cstddef>
#include <string_view>

StringInterner::StringInterner(Arena &arena)
    : arena_(arena)
    , table_(arena.resource())
{
}

auto StringInterner::intern(std::string_view sv) -> std::string_view
{
    const auto it = table_.find(sv);
    if (it != table_.end())
    {
        return *it;
    }
    const std::string_view stored = arena_.copyStr(sv);
    table_.insert(stored);
    return stored;
}

auto StringInterner::size() const noexcept -> std::size_t
{
    return table_.size();
}
