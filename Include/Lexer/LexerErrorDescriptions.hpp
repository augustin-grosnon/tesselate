#ifndef COMPILER_LEXER_LEXERERRORDESCRIPTIONS_HPP_
#define COMPILER_LEXER_LEXERERRORDESCRIPTIONS_HPP_

#include "Token.hpp"
#include <algorithm>
#include <array>

struct LexerErrorDescriptionEntry
{
    TokenType type;
    const char *description;

    constexpr auto operator==(TokenType otherType) const noexcept -> bool { return type == otherType; }
} __attribute__((aligned(16)));

inline constexpr std::array ERROR_DESCRIPTIONS
{
    LexerErrorDescriptionEntry{.type=TokenType::InvalidChar, .description="Invalid character"},
    LexerErrorDescriptionEntry{.type=TokenType::InvalidNumLeadingZeroInInteger, .description="Invalid number (leading zero in integer)"},
    LexerErrorDescriptionEntry{.type=TokenType::InvalidNumLeadingZeroInFloat, .description="Invalid number (leading zero in float)"},
    LexerErrorDescriptionEntry{.type=TokenType::InvalidNumTrailingZeroInFloat, .description="Invalid number (trailing zero in float)"},
    LexerErrorDescriptionEntry{.type=TokenType::InvalidNumLeadingZeroInFloatExponent, .description="Invalid number (leading zero in float exponent)"},
    LexerErrorDescriptionEntry{.type=TokenType::InvalidNumNoDigitAfterDecimalPoint, .description="Invalid number (no digit after decimal point)"},
    LexerErrorDescriptionEntry{.type=TokenType::InvalidNumNoDigitOrSignAfterExponent, .description="Invalid number (no digit or sign after exponent)"},
    LexerErrorDescriptionEntry{.type=TokenType::InvalidNumExponentRequiresFraction, .description="Invalid number (exponent requires fraction)"},
    LexerErrorDescriptionEntry{.type=TokenType::InvalidNumAlphabeticCharacterInNumber, .description="Invalid number (alphabetic character in number)"},
    LexerErrorDescriptionEntry{.type=TokenType::InvalidIdStartingWithUnderscore, .description="Invalid identifier (starting with '_')"},
    LexerErrorDescriptionEntry{.type=TokenType::UnterminatedBlockComment, .description="Unterminated block comment"}
};

constexpr auto isErrorToken(TokenType type) -> bool
{
    return std::ranges::contains(ERROR_DESCRIPTIONS, type, &LexerErrorDescriptionEntry::type);
}

inline auto getErrorDescription(TokenType type) -> const char *
{
    const auto *iterator = std::ranges::find_if(ERROR_DESCRIPTIONS, [type](const auto &error) -> auto { return error.type == type; });
    return (iterator != ERROR_DESCRIPTIONS.end()) ? iterator->description : "Unknown error";
}

#endif /* COMPILER_LEXER_LEXERERRORDESCRIPTIONS_HPP_ */
