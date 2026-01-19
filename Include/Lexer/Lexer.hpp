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

        Token *nextToken();

    private:
        const char *start_;
        const char *current_;
        size_t line_;
        size_t column_;
        size_t startColumn_;
        Arena &arena_;
        KeywordTable keywords_;

        char advance(size_t n = 1);
        constexpr char peek() const;
        constexpr char peekNext() const;
        bool match(char expected);
        constexpr bool isAtEnd() const;

        void skipWhitespace();
        Token *skipComments();

        Token *makeToken(TokenType type);
        Token *makeToken(TokenType type, const char *lexStart, size_t length);
        Token *makeNumber();
        Token *makeIdentifier();

        void resetColumn();
};

#endif /* COMPILER_LEXER_LEXER_HPP_ */
