#ifndef COMPILER_LEXER_ERRORDESCRIPTIONS_HPP_
#define COMPILER_LEXER_ERRORDESCRIPTIONS_HPP_

#include "Token.hpp"
#include <array>
#include <algorithm>
#include <ranges>

struct ErrorDescriptionEntry
{
    TokenType type;
    const char *description;

    constexpr bool operator==(TokenType t) const noexcept { return type == t; }
};

inline constexpr std::array ERROR_DESCRIPTIONS
{
    ErrorDescriptionEntry{TokenType::InvalidChar, "Invalid character"},
    ErrorDescriptionEntry{TokenType::InvalidNumLeadingZeroInInteger, "Invalid number (leading zero in integer)"},
    ErrorDescriptionEntry{TokenType::InvalidNumLeadingZeroInFloat, "Invalid number (leading zero in float)"},
    ErrorDescriptionEntry{TokenType::InvalidNumTrailingZeroInFloat, "Invalid number (trailing zero in float)"},
    ErrorDescriptionEntry{TokenType::InvalidNumLeadingZeroInFloatExponent, "Invalid number (leading zero in float exponent)"},
    ErrorDescriptionEntry{TokenType::InvalidNumNoDigitAfterDecimalPoint, "Invalid number (no digit after decimal point)"},
    ErrorDescriptionEntry{TokenType::InvalidNumNoDigitOrSignAfterExponent, "Invalid number (no digit or sign after exponent)"},
    ErrorDescriptionEntry{TokenType::InvalidNumExponentRequiresFraction, "Invalid number (exponent requires fraction)"},
    ErrorDescriptionEntry{TokenType::InvalidNumAlphabeticCharacterInNumber, "Invalid number (alphabetic character in number)"},
    ErrorDescriptionEntry{TokenType::InvalidIdStartingWithUnderscore, "Invalid identifier (starting with '_')"},
    ErrorDescriptionEntry{TokenType::UnterminatedBlockComment, "Unterminated block comment"}
};

inline constexpr bool isErrorToken(TokenType type)
{
    return std::ranges::contains(ERROR_DESCRIPTIONS, type, &ErrorDescriptionEntry::type);
}

inline const char *getErrorDescription(TokenType type)
{
    auto it = std::ranges::find_if(ERROR_DESCRIPTIONS, [type](const auto &e) { return e.type == type; });
    return (it != ERROR_DESCRIPTIONS.end()) ? it->description : "Unknown error";
}

#endif /* COMPILER_LEXER_ERRORDESCRIPTIONS_HPP_ */
