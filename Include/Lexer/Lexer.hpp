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
        class Iterator
        {
            public:
                Iterator(Lexer *lexer, Token *token);

                Token *operator*() const;
                Token *operator->() const;

                Iterator &operator++();
                bool operator!=(const Iterator &other) const;

            private:
                Lexer *lexer_;
                Token *current_;
        };

        Lexer(const char *source, Arena &arena);

        [[nodiscard]] Token *nextToken();

        Iterator begin();
        Iterator end();

    private:
        const char *start_;
        const char *current_;
        size_t line_;
        size_t column_;
        size_t startColumn_;
        Arena &arena_;
        KeywordTable keywords_;
        Token endToken_;

        char advance(size_t n = 1) noexcept;
        [[nodiscard]] constexpr char peek() const noexcept;
        [[nodiscard]] constexpr char peekNext() const noexcept;
        bool match(char expected) noexcept;
        [[nodiscard]] constexpr bool isAtEnd() const noexcept;

        void skipWhitespace() noexcept;
        [[nodiscard]] Token *skipComments();

        [[nodiscard]] Token *makeToken(TokenType type);
        [[nodiscard]] Token *makeToken(TokenType type, const char *lexStart, size_t length);
        [[nodiscard]] Token *makeNumber();
        [[nodiscard]] Token *makeIdentifier();

        void resetColumn() noexcept;
};

#endif /* COMPILER_LEXER_LEXER_HPP_ */
