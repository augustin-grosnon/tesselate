#ifndef COMPILER_LEXER_TOKEN_HPP_
#define COMPILER_LEXER_TOKEN_HPP_

#include <cstddef>
#include <string_view>
#include "Arena.hpp"

enum class TokenType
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

    // TODO: add keyword to recognize error types
    InvalidChar,
    InvalidNum,
    InvalidId,
    UnterminatedBlockComment,

    Unknown,
};

struct Token
{
    TokenType type;
    const char *lexeme;
    size_t length;
    size_t line;
    size_t column;

    static Token *create(Arena &arena, TokenType type, const char *lexeme, size_t length, size_t line, size_t column)
    {
        Token *token = arena.create<Token>();
        token->type = type;
        token->lexeme = lexeme;
        token->length = length;
        token->line = line;
        token->column = column;
        return token;
    }
};

#endif /* COMPILER_LEXER_TOKEN_HPP_ */
