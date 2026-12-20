#ifndef TESSELATE_FRONTEND_SOURCEMAP_HPP
#define TESSELATE_FRONTEND_SOURCEMAP_HPP

#include <cstddef>
#include <deque>
#include <string>
#include <string_view>
#include <utility>

inline constexpr size_t linesPerFile = size_t{1} << 20U;

[[nodiscard]] constexpr auto isImportedLine(
    size_t line
) noexcept -> bool
{
    return line >= linesPerFile;
}

[[nodiscard]] constexpr auto localLine(
    size_t line
) noexcept -> size_t
{
    return line % linesPerFile;
}

[[nodiscard]] constexpr auto declarationOrder(
    size_t line
) noexcept -> std::pair<bool, size_t>
{
    return {!isImportedLine(line), line};
}

struct SourceLocation
{
    std::string_view file;
    size_t line = 0;
};

class SourceMap
{
public:

    auto add(
        std::string file
    ) -> size_t
    {
        const size_t firstLine = (files_.size() * linesPerFile) + 1;
        files_.push_back(std::move(file));
        return firstLine;
    }

    [[nodiscard]] auto locate(
        size_t line
    ) const -> SourceLocation
    {
        return {.file = files_.at(line / linesPerFile), .line = localLine(line)};
    }

    [[nodiscard]] auto file(
        size_t index
    ) const -> std::string_view
    {
        return files_.at(index);
    }

    [[nodiscard]] auto size() const -> size_t
    {
        return files_.size();
    }

private:

    std::deque<std::string> files_;
};

#endif // TESSELATE_FRONTEND_SOURCEMAP_HPP
