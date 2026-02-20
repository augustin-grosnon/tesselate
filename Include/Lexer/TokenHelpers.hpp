#ifndef COMPILER_UTILS_TOKENTYPETOSTRING_HPP_
#define COMPILER_UTILS_TOKENTYPETOSTRING_HPP_

#include "Token.hpp"
#include <array>
#include <cstddef>
#include <utility>

struct TokenStringView
{
    const char *str;
    size_t len;
} __attribute__((aligned(16)));

constexpr auto tokenTypeToStringView(TokenType type) -> TokenStringView
{
    static constexpr std::array<TokenStringView, 67> TOKEN_STRINGS = {{
        {.str="id", .len=2}, {.str="intlit", .len=6}, {.str="floatlit", .len=8},
        {.str="eq", .len=2}, {.str="neq", .len=3}, {.str="lt", .len=2}, {.str="gt", .len=2}, {.str="leq", .len=3}, {.str="geq", .len=3},
        {.str="plus", .len=4}, {.str="minus", .len=5}, {.str="mult", .len=4}, {.str="div", .len=3}, {.str="equal", .len=5},
        {.str="lpar", .len=4}, {.str="rpar", .len=4}, {.str="lcubr", .len=5}, {.str="rcubr", .len=5}, {.str="lsqbr", .len=5}, {.str="rsqbr", .len=5},
        {.str="semi", .len=4}, {.str="comma", .len=5}, {.str="dot", .len=3}, {.str="colon", .len=5}, {.str="sr", .len=2},
        {.str="if", .len=2}, {.str="then", .len=4}, {.str="else", .len=4}, {.str="while", .len=5}, {.str="class", .len=5}, {.str="integer", .len=7}, {.str="float", .len=5},
        {.str="do", .len=2}, {.str="end", .len=3}, {.str="public", .len=6}, {.str="private", .len=7},
        {.str="or", .len=2}, {.str="and", .len=3}, {.str="not", .len=3},
        {.str="read", .len=4}, {.str="write", .len=5}, {.str="return", .len=6}, {.str="inherits", .len=8}, {.str="local", .len=5}, {.str="void", .len=4}, {.str="main", .len=4},
        {.str="inlinecmt", .len=9}, {.str="blockcmt", .len=8},
        {.str="eof", .len=3},
        {.str="invalidchar", .len=11},
        {.str="invalidnum", .len=10}, {.str="invalidnum", .len=10}, {.str="invalidnum", .len=10}, {.str="invalidnum", .len=10},
        {.str="invalidnum", .len=10}, {.str="invalidnum", .len=10}, {.str="invalidnum", .len=10}, {.str="invalidnum", .len=10},
        {.str="invalidid", .len=9},
        {.str="unterminatedblockcomment", .len=25},
        {.str="unknown", .len=7}
    }};

    const auto idx = static_cast<size_t>(std::to_underlying(type));
    return (idx < TOKEN_STRINGS.size()) ? TOKEN_STRINGS[idx] : TokenStringView{.str="unknown", .len=7};
}

#endif /* COMPILER_UTILS_TOKENTYPETOSTRING_HPP_ */
