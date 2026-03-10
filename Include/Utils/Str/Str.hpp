#ifndef COMPILER_UTILS_STR_STR_HPP_
#define COMPILER_UTILS_STR_STR_HPP_

#include "Utils/Ranges/Concepts.hpp"
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace utils::str
{
    // TODO: put all func impl in .cpp
    inline void appendDimensions(std::string &out, std::span<const int> dims)
    {
        for (const int dim : dims)
        {
            out += '[';
            if (dim > 0) { out += std::to_string(dim); }
            out += ']';
        }
    }

    [[nodiscard]] inline auto withDimensions(std::string_view base, std::span<const int> dims) -> std::string
    {
        std::string result{base};
        appendDimensions(result, dims);
        return result;
    }

    template<ranges::WriterLike W>
    void padWrite(W &out, std::string_view text, int width)
    {
        out.append(text);
        const int pad = width - static_cast<int>(text.size());
        for (int i = 0; i < pad; ++i) { out.append(' '); }
    }

    template<ranges::WriterLike W>
    void writePadded(W &out, std::string_view text, int width)
    {
        padWrite(out, text, width);
    }

    enum class EscapeMode : unsigned char
    {
        Newlines,
        DotLabel,
        Json
    };

    [[nodiscard]] constexpr auto escapedChar(char c, EscapeMode mode) noexcept -> std::string_view
    {
        using std::literals::string_view_literals::operator""sv;
        switch (mode)
        {
            case EscapeMode::Newlines:
                if (c == '\n') { return "\\n"sv;  }
                if (c == '\r') { return ""sv;      }
                if (c == '\t') { return "\\t"sv;   }
                if (c == '\\') { return "\\\\"sv;  }
                if (c == '"')  { return "\\\""sv;  }
                break;
            case EscapeMode::DotLabel:
                if (c == '<')  { return "\\<"sv;   }
                if (c == '>')  { return "\\>"sv;   }
                if (c == '{')  { return "\\{"sv;   }
                if (c == '}')  { return "\\}"sv;   }
                if (c == '|')  { return "\\|"sv;   }
                if (c == '"')  { return "\\\""sv;  }
                if (c == '\\') { return "\\\\"sv;  }
                break;
            case EscapeMode::Json:
                if (c == '"')  { return "\\\""sv;  }
                if (c == '\\') { return "\\\\"sv;  }
                if (c == '\n') { return "\\n"sv;   }
                if (c == '\r') { return "\\r"sv;   }
                if (c == '\t') { return "\\t"sv;   }
                if (c == '\b') { return "\\b"sv;   }
                if (c == '\f') { return "\\f"sv;   }
                break;
        }
        return {};
    }

    [[nodiscard]] constexpr auto needsEscaping(char c, EscapeMode mode) noexcept -> bool
    {
        return !escapedChar(c, mode).empty();
    }

    template<ranges::WriterLike W>
    void appendEscaped(W &out, std::string_view text, EscapeMode mode)
    {
        const char *it  = text.data();
        const char *end = it + text.size();
        while (it < end)
        {
            const char *special = it;
            while (special < end && !needsEscaping(*special, mode)) { ++special; }
            if (special > it) { out.append(it, static_cast<std::size_t>(special - it)); }
            if (special >= end) { break; }
            const std::string_view escaped = escapedChar(*special, mode);
            if (!escaped.empty()) { out.append(escaped); }
            it = special + 1;
        }
    }

    template<ranges::WriterLike W>
    void appendJsonEscaped(W &out, std::string_view text)
    {
        for (char chr : text)
        {
            const std::string_view esc = escapedChar(chr, EscapeMode::Json);
            if (!esc.empty())
            {
                out.append(esc);
            }
            else
            {
                const auto uchr = static_cast<unsigned char>(chr);
                if (uchr < 0x20)
                {
                    std::array<char, 7> buf{};
                    const int n = std::snprintf(buf.data(), sizeof(buf), "\\u%04x", uchr);
                    out.append(std::string_view{buf.data(), static_cast<std::size_t>(n)});
                }
                else
                {
                    out.append(chr);
                }
            }
        }
    }

    [[nodiscard]] constexpr auto trimLeft(std::string_view sv) noexcept -> std::string_view
    {
        const auto pos = sv.find_first_not_of(" \t\n\r");
        return (pos == std::string_view::npos) ? std::string_view{} : sv.substr(pos);
    }

    [[nodiscard]] constexpr auto trimRight(std::string_view sv) noexcept -> std::string_view
    {
        const auto pos = sv.find_last_not_of(" \t\n\r");
        return (pos == std::string_view::npos) ? std::string_view{} : sv.substr(0, pos + 1);
    }

    [[nodiscard]] constexpr auto trim(std::string_view sv) noexcept -> std::string_view
    {
        return trimRight(trimLeft(sv));
    }

    [[nodiscard]] inline auto qualifiedName(std::string_view scope, std::string_view member) -> std::string
    {
        std::string result;
        result.reserve(scope.size() + 2 + member.size());
        result += scope;
        result += "::";
        result += member;
        return result;
    }

    [[nodiscard]] constexpr auto parseUInt(std::string_view sv) noexcept -> int
    {
        int val = 0;
        for (const char c : sv)
        {
            if (c >= '0' && c <= '9') { val = (val * 10) + (c - '0'); }
        }
        return val;
    }

    [[nodiscard]] inline auto toEscapedJson(std::string_view text) -> std::string
    {
        struct StrSink
        {
            std::string buf;
            void append(std::string_view sv) { buf += sv; }
            void append(char c) { buf += c; }
        };
        StrSink sink;
        appendJsonEscaped(sink, text);
        return std::move(sink.buf);
    }

    [[nodiscard]] constexpr auto isQualified(std::string_view name) noexcept -> bool
    {
        return name.contains("::");
    }

    [[nodiscard]] constexpr auto splitQualified(std::string_view name) noexcept
        -> std::optional<std::pair<std::string_view, std::string_view>>
    {
        const auto pos = name.find("::");
        if (pos == std::string_view::npos) { return std::nullopt; }
        return std::pair{name.substr(0, pos), name.substr(pos + 2)};
    }

    [[nodiscard]] inline auto splitBy(std::string_view sv, char delim) -> std::vector<std::string_view>
    {
        std::vector<std::string_view> result;
        std::size_t start = 0;
        for (std::size_t i = 0; i <= sv.size(); ++i)
        {
            if (i == sv.size() || sv[i] == delim)
            {
                result.push_back(sv.substr(start, i - start));
                start = i + 1;
            }
        }
        return result;
    }

    template<std::ranges::input_range R>
        requires std::convertible_to<std::ranges::range_reference_t<R>, std::string_view>
    [[nodiscard]] inline auto join(R &&range, std::string_view sep) -> std::string
    {
        std::string result;
        bool first = true;
        for (auto &&elem : std::forward<R>(range))
        {
            if (!first) { result += sep; }
            first = false;
            result += std::string_view{elem};
        }
        return result;
    }

    template<std::ranges::input_range R, typename Proj>
        requires std::invocable<Proj, std::ranges::range_reference_t<R>>
    [[nodiscard]] inline auto joinBy(R &&range, std::string_view sep, Proj proj) -> std::string
    {
        std::string result;
        bool first = true;
        for (auto &&elem : std::forward<R>(range))
        {
            if (!first) { result += sep; }
            first = false;
            result += std::string_view{std::invoke(proj, std::forward<decltype(elem)>(elem))};
        }
        return result;
    }

    [[nodiscard]] constexpr auto after(std::string_view sv, std::string_view prefix) noexcept -> std::string_view
    {
        return sv.starts_with(prefix) ? sv.substr(prefix.size()) : sv;
    }

    [[nodiscard]] constexpr auto before(std::string_view sv, std::string_view suffix) noexcept -> std::string_view
    {
        return sv.ends_with(suffix) ? sv.substr(0, sv.size() - suffix.size()) : sv;
    }

    [[nodiscard]] constexpr auto contains(std::string_view sv, std::string_view sub) noexcept -> bool
    {
        return sv.contains(sub);
    }

    [[nodiscard]] inline auto repeat(std::string_view sv, std::size_t n) -> std::string
    {
        std::string result;
        result.reserve(sv.size() * n);
        for (std::size_t i = 0; i < n; ++i) { result += sv; }
        return result;
    }

} /* namespace utils::str */

#endif /* COMPILER_UTILS_STR_STR_HPP_ */
