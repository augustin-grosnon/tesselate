#ifndef COMPILER_LEXER_LEXERERRORDESCRIPTIONS_HPP_
#define COMPILER_LEXER_LEXERERRORDESCRIPTIONS_HPP_

#include "Token.hpp"

#include <algorithm>
#include <array>
#include <compare>
#include <string_view>

struct alignas(
    32
) LexerErrorDescriptionEntry
{
    TokenType type;
    std::string_view description;

    [[nodiscard]] friend constexpr auto operator==(
        const LexerErrorDescriptionEntry& e, TokenType t
    ) noexcept -> bool
    {
        return e.type == t;
    }
    [[nodiscard]] friend constexpr auto operator<=>(
        const LexerErrorDescriptionEntry& a, const LexerErrorDescriptionEntry& b
    ) noexcept -> std::strong_ordering
    {
        return a.type <=> b.type;
    }
};

inline constexpr std::array ERROR_DESCRIPTIONS{
    LexerErrorDescriptionEntry{.type = TokenType::InvalidChar, .description = "Invalid character"},
    LexerErrorDescriptionEntry{
        .type = TokenType::InvalidNumLeadingZeroInInteger,
        .description = "Invalid number (leading zero in integer)"},
    LexerErrorDescriptionEntry{
        .type = TokenType::InvalidNumLeadingZeroInFloat,
        .description = "Invalid number (leading zero in float)"},
    LexerErrorDescriptionEntry{
        .type = TokenType::InvalidNumTrailingZeroInFloat,
        .description = "Invalid number (trailing zero in float)"},
    LexerErrorDescriptionEntry{
        .type = TokenType::InvalidNumLeadingZeroInFloatExponent,
        .description = "Invalid number (leading zero in float exponent)"},
    LexerErrorDescriptionEntry{
        .type = TokenType::InvalidNumNoDigitAfterDecimalPoint,
        .description = "Invalid number (no digit after decimal point)"},
    LexerErrorDescriptionEntry{
        .type = TokenType::InvalidNumNoDigitOrSignAfterExponent,
        .description = "Invalid number (no digit or sign after exponent)"},
    LexerErrorDescriptionEntry{
        .type = TokenType::InvalidNumExponentRequiresFraction,
        .description = "Invalid number (exponent requires fraction)"},
    LexerErrorDescriptionEntry{
        .type = TokenType::InvalidNumAlphabeticCharacterInNumber,
        .description = "Invalid number (alphabetic character in number)"},
    LexerErrorDescriptionEntry{
        .type = TokenType::InvalidIdStartingWithUnderscore,
        .description = "Invalid identifier (starting with '_')"},
    LexerErrorDescriptionEntry{
        .type = TokenType::UnterminatedBlockComment, .description = "Unterminated block comment"}};
static_assert(
    std::ranges::is_sorted(ERROR_DESCRIPTIONS, {}, &LexerErrorDescriptionEntry::type),
    "ERROR_DESCRIPTIONS must be sorted by TokenType for correct lookup"
);

[[nodiscard]] constexpr auto isErrorToken(
    TokenType type
) -> bool
{
    return std::ranges::contains(ERROR_DESCRIPTIONS, type, &LexerErrorDescriptionEntry::type);
}

[[nodiscard]] constexpr auto getErrorDescription(
    TokenType type
) noexcept -> std::string_view
{
    const auto* it = std::ranges::find(ERROR_DESCRIPTIONS, type, &LexerErrorDescriptionEntry::type);
    return (it != ERROR_DESCRIPTIONS.end()) ? it->description : "Unknown error";
}

#endif /* COMPILER_LEXER_LEXERERRORDESCRIPTIONS_HPP_ */
