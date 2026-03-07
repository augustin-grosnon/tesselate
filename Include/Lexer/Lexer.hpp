#ifndef COMPILER_LEXER_LEXER_HPP_
#define COMPILER_LEXER_LEXER_HPP_

#include "Token.hpp"
#include "Arena.hpp"
#include "KeywordTable.hpp"
#include <cstddef>

class Lexer
{
    public:
        class Iterator
        {
            public:
                Iterator(Lexer *lexer, Token *token);

                auto operator*() const -> Token *;
                auto operator->() const -> Token *;

                auto operator++() -> Iterator &;
                auto operator!=(const Iterator &other) const -> bool;

            private:
                Lexer *lexer_;
                Token *current_;
        };

        Lexer(const char *source, Arena &arena);

        [[nodiscard]] auto nextToken() -> Token *;

        // ! does not include EOF
        auto begin() -> Iterator;
        auto end() -> Iterator;

        // * includes EOF
        template <typename Fn>
        void forEachToken(const Fn &callback)
        {
            for (Token *token = nextToken(); token->type != TokenType::EndOfFile; token = nextToken())
            {
                callback(token);
            }
            callback(&endToken_);
        }

    private:
        const char *start_;
        const char *current_;
        size_t line_;
        size_t column_;
        size_t startColumn_;
        Arena &arena_;
        KeywordTable keywords_;
        Token endToken_;

        inline auto advance(size_t n = 1) noexcept -> char;
        [[nodiscard]] constexpr auto peek() const noexcept -> char;
        [[nodiscard]] constexpr auto peekNext() const noexcept -> char;
        inline auto match(char expected) noexcept -> bool;
        [[nodiscard]] constexpr auto isAtEnd() const noexcept -> bool;

        inline void skipWhitespace() noexcept;
        [[nodiscard]] inline auto skipComments() -> Token *;

        [[nodiscard]] inline auto makeToken(TokenType type) -> Token *;
        [[nodiscard]] inline auto makeToken(TokenType type, const char *lexStart, size_t length) -> Token *;
        [[nodiscard]] inline auto makeNumber() -> Token *;
        [[nodiscard]] inline auto makeIdentifier() -> Token *;

        inline void resetColumn() noexcept;
};

#endif /* COMPILER_LEXER_LEXER_HPP_ */
