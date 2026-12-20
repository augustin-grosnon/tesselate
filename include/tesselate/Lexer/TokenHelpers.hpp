#ifndef TESSELATE_LEXER_TOKENHELPERS_HPP
#define TESSELATE_LEXER_TOKENHELPERS_HPP

#include "tesselate/Lexer/Token.hpp"

#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

namespace token_literals
{

using std::literals::string_view_literals::operator""sv;

inline constexpr auto TOKEN_STRINGS = std::array{
    "id"sv,         "intlit"sv,     "floatlit"sv,   "eq"sv,         "neq"sv,
    "lt"sv,         "gt"sv,         "leq"sv,        "geq"sv,        "plus"sv,
    "minus"sv,      "mult"sv,       "div"sv,        "assign"sv,     "and"sv,
    "or"sv,         "not"sv,        "arrow"sv,      "lpar"sv,       "rpar"sv,
    "lcubr"sv,      "rcubr"sv,      "lsqbr"sv,      "rsqbr"sv,      "semi"sv,
    "comma"sv,      "dot"sv,        "colon"sv,      "if"sv,         "else"sv,
    "while"sv,      "class"sv,      "int"sv,        "float"sv,      "pub"sv,
    "fn"sv,         "let"sv,        "read"sv,       "print"sv,      "return"sv,
    "import"sv,     "inlinecmt"sv,  "blockcmt"sv,   "eof"sv,        "invalidchar"sv,
    "invalidnum"sv, "invalidnum"sv, "invalidnum"sv, "invalidnum"sv, "unterminatedblockcomment"sv,
    "unknown"sv,
};

} // namespace token_literals

static_assert(
    token_literals::TOKEN_STRINGS.size() ==
        static_cast<std::size_t>(std::to_underlying(TokenType::Unknown)) + 1,
    "TOKEN_STRINGS size mismatch with TokenType enum"
);
static_assert(
    std::to_underlying(TokenType::Identifier) == 0,
    "TokenType must start at 0 for direct array indexing"
);
static_assert(
    token_literals::TOKEN_STRINGS[std::to_underlying(TokenType::Unknown)] ==
        std::string_view{"unknown"},
    "TOKEN_STRINGS[Unknown] entry mismatch"
);

[[nodiscard]] constexpr auto enumName(
    TokenType type
) noexcept -> std::string_view
{
    using std::literals::string_view_literals::operator""sv;
    const auto idx = static_cast<std::size_t>(std::to_underlying(type));
    return (idx < token_literals::TOKEN_STRINGS.size()) ? token_literals::TOKEN_STRINGS[idx]
                                                        : "unknown"sv;
}

#endif // TESSELATE_LEXER_TOKENHELPERS_HPP
