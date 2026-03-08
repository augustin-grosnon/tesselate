#ifndef COMPILER_UTILS_TOKENTYPETOSTRING_HPP_
#define COMPILER_UTILS_TOKENTYPETOSTRING_HPP_

#include "Token.hpp"
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

using namespace std::string_view_literals;
// TODO: avoid this using namespace if possible but find a way to be able to use sv

inline constexpr auto TOKEN_STRINGS = std::array{
    "id"sv, "intlit"sv, "floatlit"sv,
    "eq"sv, "neq"sv, "lt"sv, "gt"sv, "leq"sv, "geq"sv,
    "plus"sv, "minus"sv, "mult"sv, "div"sv, "equal"sv,
    "lpar"sv, "rpar"sv, "lcubr"sv, "rcubr"sv, "lsqbr"sv, "rsqbr"sv,
    "semi"sv, "comma"sv, "dot"sv, "colon"sv, "sr"sv,
    "if"sv, "then"sv, "else"sv, "while"sv, "class"sv, "integer"sv, "float"sv,
    "do"sv, "end"sv, "public"sv, "private"sv,
    "or"sv, "and"sv, "not"sv,
    "read"sv, "write"sv, "return"sv, "inherits"sv, "local"sv, "void"sv, "main"sv,
    "inlinecmt"sv, "blockcmt"sv,
    "eof"sv,
    "invalidchar"sv,
    "invalidnum"sv, "invalidnum"sv, "invalidnum"sv, "invalidnum"sv,
    "invalidnum"sv, "invalidnum"sv, "invalidnum"sv, "invalidnum"sv,
    "invalidid"sv,
    "unterminatedblockcomment"sv,
    "unknown"sv,
};

static_assert(TOKEN_STRINGS.size() == static_cast<std::size_t>(std::to_underlying(TokenType::Unknown)) + 1, "TOKEN_STRINGS size mismatch with TokenType enum");

[[nodiscard]] constexpr auto tokenTypeToStringView(TokenType type) noexcept -> std::string_view
{
    const auto idx = static_cast<std::size_t>(std::to_underlying(type));
    return (idx < TOKEN_STRINGS.size()) ? TOKEN_STRINGS[idx] : "unknown"sv;
}

#endif /* COMPILER_UTILS_TOKENTYPETOSTRING_HPP_ */
