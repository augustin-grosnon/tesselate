#ifndef COMPILER_LEXER_TOKEN_HPP_
#define COMPILER_LEXER_TOKEN_HPP_

#include "Memory/Arena.hpp"
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

enum class TokenType : uint8_t
{
    Identifier,
    IntNum,
    FloatNum,

    Eq,
    NotEq,
    Lt,
    Gt,
    Leq,
    Geq,

    Plus,
    Minus,
    Mult,
    Div,
    Assign,

    OpenPar,
    ClosePar,
    OpenCubr,
    CloseCubr,
    OpenSqBr,
    CloseSqBr,

    Semi,
    Comma,
    Dot,
    Colon,
    ColonColon,

    If,
    Then,
    Else,
    While,
    Class,
    Integer,
    Float,

    Do,
    End,
    Public,
    Private,

    Or,
    And,
    Not,

    Read,
    Write,
    Return,
    Inherits,
    Local,
    Void,
    Main,

    InlineComment,
    BlockComment,

    EndOfFile,

    InvalidChar,
    /*
        InvalidNum:

        leading zero in integer
        leading zero in float

        trailing zero in float
        leading zero in float exponent
        no digit after decimal point
        no digit or sign after exponent
        exponent requires fraction
        alphabetic character in number
    */
    InvalidNumLeadingZeroInInteger,
    InvalidNumLeadingZeroInFloat,
    InvalidNumTrailingZeroInFloat,
    InvalidNumLeadingZeroInFloatExponent,
    InvalidNumNoDigitAfterDecimalPoint,
    InvalidNumNoDigitOrSignAfterExponent,
    InvalidNumExponentRequiresFraction,
    InvalidNumAlphabeticCharacterInNumber,
    /*
        InvalidId:

        starting with '_'
    */
    InvalidIdStartingWithUnderscore,
    UnterminatedBlockComment,

    Unknown,
};

struct Token
{
    TokenType type = TokenType::Unknown;
    std::string_view lexeme;
    // const char *lexeme{}; // TODO: use string_view?
    // size_t length{};
    size_t line{};
    size_t column{};

    [[nodiscard]] static auto create(Arena &arena, TokenType type, const char *lexeme, size_t length, size_t line, size_t column) -> Token *
    {
        auto *token = arena.create<Token>();
        *token = {.type=type, .lexeme=std::string_view(lexeme, length), .line=line, .column=column};
        return token;
    }
};

static_assert(alignof(Token) <= 64);
static_assert(sizeof(TokenType) == 1);
static_assert(sizeof(Token) <= 64);
static_assert(std::is_trivially_copyable_v<Token>);
static_assert(std::is_trivially_destructible_v<Token>);
static_assert(std::is_standard_layout_v<Token>, "Token must be standard-layout");
static_assert(std::is_same_v<std::underlying_type_t<TokenType>, uint8_t>, "TokenType underlying type must be uint8_t");

#endif /* COMPILER_LEXER_TOKEN_HPP_ */
