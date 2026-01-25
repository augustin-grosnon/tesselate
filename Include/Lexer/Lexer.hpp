#ifndef COMPILER_LEXER_LEXER_HPP_
#define COMPILER_LEXER_LEXER_HPP_

#include <cstddef>
#include <string_view>
#include <chrono>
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

        Lexer(const char *source, Arena &arena, bool enableTiming);

        [[nodiscard]] inline Token *nextToken();

        Iterator begin();
        Iterator end();

        std::chrono::nanoseconds getLexingTime() const;

    private:
        const char *start_;
        const char *current_;
        size_t line_;
        size_t column_;
        size_t startColumn_;
        Arena &arena_;
        KeywordTable keywords_;
        Token endToken_;
        bool enableTiming_;
        std::chrono::nanoseconds accumulatedLexingTime_;

        inline char advance(size_t n = 1) noexcept;
        [[nodiscard]] constexpr inline char peek() const noexcept;
        [[nodiscard]] constexpr inline char peekNext() const noexcept;
        inline bool match(char expected) noexcept;
        [[nodiscard]] constexpr inline bool isAtEnd() const noexcept;

        inline void skipWhitespace() noexcept;
        [[nodiscard]] inline Token *skipComments();

        [[nodiscard]] inline Token *makeToken(TokenType type);
        [[nodiscard]] inline Token *makeToken(TokenType type, const char *lexStart, size_t length);
        [[nodiscard]] inline Token *makeNumber();
        [[nodiscard]] inline Token *makeIdentifier();

        inline void resetColumn() noexcept;
};

#endif /* COMPILER_LEXER_LEXER_HPP_ */
