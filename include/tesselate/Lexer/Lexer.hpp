#ifndef TESSELATE_LEXER_LEXER_HPP
#define TESSELATE_LEXER_LEXER_HPP

#include "tesselate/Lexer/KeywordTable.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Memory/Arena.hpp"

#include <cstddef>
#include <string>
#include <unordered_map>

class Lexer
{
public:

    Lexer(const char* source, Arena& arena, size_t firstLine = 1);

    [[nodiscard]] auto nextToken() -> Token*;

    [[nodiscard]] auto getSourceComments() const -> const std::unordered_map<size_t, std::string>&
    {
        return sourceComments_;
    }

private:

    const char* start_;
    const char* current_;
    size_t line_;
    size_t column_{1};
    size_t startColumn_{1};
    Arena& arena_;
    std::unordered_map<size_t, std::string> sourceComments_;

    inline auto advance(size_t n = 1) noexcept -> char;
    [[nodiscard]] constexpr auto peek() const noexcept -> char;
    [[nodiscard]] constexpr auto peekNext() const noexcept -> char;
    inline auto match(char expected) noexcept -> bool;
    [[nodiscard]] constexpr auto isAtEnd() const noexcept -> bool;

    inline void skipWhitespace() noexcept;
    [[nodiscard]] inline auto skipComments() -> Token*;

    [[nodiscard]] inline auto makeToken(TokenType type) -> Token*;
    [[nodiscard]] inline auto makeToken(TokenType type, const char* lexStart, size_t length)
        -> Token*;
    [[nodiscard]] inline auto makeNumber() -> Token*;
    [[nodiscard]] inline auto makeIdentifier() -> Token*;

    inline void resetColumn() noexcept;
};

#endif // TESSELATE_LEXER_LEXER_HPP
