#ifndef COMPILER_LEXER_LEXER_HPP_
#define COMPILER_LEXER_LEXER_HPP_

#include "Token.hpp"
#include "KeywordTable.hpp"
#include "Memory/Arena.hpp"
#include <concepts>
#include <cstddef>
#include <iterator>
#include <string>
#include <unordered_map>

class Lexer
{
    public:
        class Iterator
        {
            public:
                using iterator_category = std::input_iterator_tag;
                using value_type        = Token *;
                using difference_type   = std::ptrdiff_t;
                using pointer           = Token **;
                using reference         = Token *;

                Iterator(Lexer *lexer, Token *token);

                auto operator*() const noexcept -> Token *;
                auto operator->() const noexcept -> Token *;

                auto operator++() -> Iterator &;
                auto operator!=(const Iterator &other) const noexcept -> bool;

            private:
                Lexer *lexer_;
                Token *current_;
        };

        Lexer(const char *source, Arena &arena);

        [[nodiscard]] auto nextToken() -> Token *;

        // ! does not include EOF
        [[nodiscard]] auto begin() -> Iterator;
        [[nodiscard]] auto end() noexcept -> Iterator;

        // * includes EOF
        template <std::invocable<Token *> Fn>
        void forEachToken(Fn callback)
        {
            for (Token *token = nextToken(); token->type != TokenType::EndOfFile; token = nextToken())
            {
                callback(token);
            }
            callback(&endToken_);
        }

        [[nodiscard]] auto getSourceComments() const -> const std::unordered_map<size_t, std::string>&
        {
            return sourceComments_;
        }

    private:
        const char *start_;
        const char *current_;
        size_t line_;
        size_t column_;
        size_t startColumn_;
        Arena &arena_;
        [[no_unique_address]] [[maybe_unused]] KeywordTable keywords_;
        Token endToken_;
        std::unordered_map<size_t, std::string> sourceComments_;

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
