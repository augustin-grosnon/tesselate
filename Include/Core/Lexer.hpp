#ifndef COMPILER_LEXER_LEXER_HPP_
#define COMPILER_LEXER_LEXER_HPP_

#include <cstddef>
#include <string_view>
#include "Token.hpp"
#include "Arena.hpp"
#include "KeywordTable.hpp"

class Lexer
{
    public:
        Lexer(const char *source, Arena &arena);

        Token *NextToken();

    private:
        const char *start_;
        const char *current_;
        size_t line_;
        Arena &arena_;
        KeywordTable keywords_;

        char Advance();
        char Peek() const;
        char PeekNext() const;
        bool Match(char expected);
        bool IsAtEnd() const;

        void SkipWhitespace();
        Token *SkipComments();

        Token *MakeToken(TokenType type);
        Token *MakeToken(TokenType type, const char *lexStart, size_t length);
        Token *MakeNumber();
        Token *MakeIdentifier();
};

#endif  // COMPILER_LEXER_LEXER_HPP_
