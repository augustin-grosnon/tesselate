#ifndef COMPILER_LEXER_LEXERERRORDESCRIPTIONS_HPP_
#define COMPILER_LEXER_LEXERERRORDESCRIPTIONS_HPP_

#include "Token.hpp"
#include <array>
#include <algorithm>
#include <ranges>

struct LexerErrorDescriptionEntry
{
    TokenType type;
    const char *description;

    constexpr bool operator==(TokenType t) const noexcept { return type == t; }
};

inline constexpr std::array ERROR_DESCRIPTIONS
{
    LexerErrorDescriptionEntry{TokenType::InvalidChar, "Invalid character"},
    LexerErrorDescriptionEntry{TokenType::InvalidNumLeadingZeroInInteger, "Invalid number (leading zero in integer)"},
    LexerErrorDescriptionEntry{TokenType::InvalidNumLeadingZeroInFloat, "Invalid number (leading zero in float)"},
    LexerErrorDescriptionEntry{TokenType::InvalidNumTrailingZeroInFloat, "Invalid number (trailing zero in float)"},
    LexerErrorDescriptionEntry{TokenType::InvalidNumLeadingZeroInFloatExponent, "Invalid number (leading zero in float exponent)"},
    LexerErrorDescriptionEntry{TokenType::InvalidNumNoDigitAfterDecimalPoint, "Invalid number (no digit after decimal point)"},
    LexerErrorDescriptionEntry{TokenType::InvalidNumNoDigitOrSignAfterExponent, "Invalid number (no digit or sign after exponent)"},
    LexerErrorDescriptionEntry{TokenType::InvalidNumExponentRequiresFraction, "Invalid number (exponent requires fraction)"},
    LexerErrorDescriptionEntry{TokenType::InvalidNumAlphabeticCharacterInNumber, "Invalid number (alphabetic character in number)"},
    LexerErrorDescriptionEntry{TokenType::InvalidIdStartingWithUnderscore, "Invalid identifier (starting with '_')"},
    LexerErrorDescriptionEntry{TokenType::UnterminatedBlockComment, "Unterminated block comment"}
};

inline constexpr bool isErrorToken(TokenType type)
{
    return std::ranges::contains(ERROR_DESCRIPTIONS, type, &LexerErrorDescriptionEntry::type);
}

inline const char *getErrorDescription(TokenType type)
{
    auto it = std::ranges::find_if(ERROR_DESCRIPTIONS, [type](const auto &e) { return e.type == type; });
    return (it != ERROR_DESCRIPTIONS.end()) ? it->description : "Unknown error";
}

#endif /* COMPILER_LEXER_LEXERERRORDESCRIPTIONS_HPP_ */
