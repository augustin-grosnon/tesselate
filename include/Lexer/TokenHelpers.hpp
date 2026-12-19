#ifndef COMPILER_UTILS_TOKENTYPETOSTRING_HPP_
#define COMPILER_UTILS_TOKENTYPETOSTRING_HPP_

#include "Token.hpp"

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
    "minus"sv,      "mult"sv,       "div"sv,        "equal"sv,      "lpar"sv,
    "rpar"sv,       "lcubr"sv,      "rcubr"sv,      "lsqbr"sv,      "rsqbr"sv,
    "semi"sv,       "comma"sv,      "dot"sv,        "colon"sv,      "sr"sv,
    "if"sv,         "then"sv,       "else"sv,       "while"sv,      "class"sv,
    "integer"sv,    "float"sv,      "do"sv,         "end"sv,        "public"sv,
    "private"sv,    "or"sv,         "and"sv,        "not"sv,        "read"sv,
    "write"sv,      "return"sv,     "inherits"sv,   "local"sv,      "void"sv,
    "main"sv,       "inlinecmt"sv,  "blockcmt"sv,   "eof"sv,        "invalidchar"sv,
    "invalidnum"sv, "invalidnum"sv, "invalidnum"sv, "invalidnum"sv, "invalidnum"sv,
    "invalidnum"sv, "invalidnum"sv, "invalidnum"sv, "invalidid"sv,  "unterminatedblockcomment"sv,
    "unknown"sv,
};

} /* namespace token_literals */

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

#endif /* COMPILER_UTILS_TOKENTYPETOSTRING_HPP_ */
