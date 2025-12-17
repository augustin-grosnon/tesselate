#ifndef COMPILER_LEXER_TOKEN_HPP_
#define COMPILER_LEXER_TOKEN_HPP_

#include <cstddef>
#include <string_view>
#include "Arena.hpp"

enum class TokenType
{
    Identifier,
    Integer,
    Float,
    Fraction,
    Letter,
    Digit,
    NonZero,

    Plus,
    Minus,
    Mult,
    Div,
    Eq,
    NotEq,
    Lt,
    Leq,
    Gt,
    Geq,
    Assign,
    Arrow,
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

    Int,
    FloatKw,
    Void,
    Class,
    Self,
    Isa,
    Implementation,
    While,
    If,
    Then,
    Else,
    And,
    Or,
    Not,
    Read,
    Write,
    Return,
    Local,
    Constructor,
    Attribute,
    Function,
    Public,
    Private,

    InlineComment,
    BlockComment,

    EndOfFile,

    InvalidChar,
    InvalidNum,
    InvalidId,

    Unknown,
};

struct Token
{
    TokenType type;
    const char *lexeme;
    size_t length;
    size_t line;

    static Token *Create(Arena &arena, TokenType type, const char *lexeme, size_t length, size_t line)
    {
        Token *token = arena.Create<Token>();
        token->type = type;
        token->lexeme = lexeme;
        token->length = length;
        token->line = line;
        return token;
    }
};

#endif  // COMPILER_LEXER_TOKEN_HPP_
