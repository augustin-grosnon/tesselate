#ifndef COMPILER_UTILS_TOKENTYPETOSTRING_HPP_
#define COMPILER_UTILS_TOKENTYPETOSTRING_HPP_

#include "Token.hpp"
#include <cstddef>
#include <array>
#include <utility>

struct TokenStringView
{
    const char *str;
    size_t len;
};

constexpr TokenStringView tokenTypeToStringView(TokenType type)
{
    static constexpr std::array<TokenStringView, 67> TOKEN_STRINGS = {{
        {"id", 2}, {"intnum", 6}, {"floatnum", 8},
        {"eq", 2}, {"noteq", 5}, {"lt", 2}, {"gt", 2}, {"leq", 3}, {"geq", 3},
        {"plus", 4}, {"minus", 5}, {"mult", 4}, {"div", 3}, {"assign", 6},
        {"openpar", 7}, {"closepar", 8}, {"opencubr", 8}, {"closecubr", 9}, {"opensqbr", 8}, {"closesqbr", 9},
        {"semi", 4}, {"comma", 5}, {"dot", 3}, {"colon", 5}, {"coloncolon", 10},
        {"if", 2}, {"then", 4}, {"else", 4}, {"while", 5}, {"class", 5}, {"integer", 7}, {"float", 5},
        {"do", 2}, {"end", 3}, {"public", 6}, {"private", 7},
        {"or", 2}, {"and", 3}, {"not", 3},
        {"read", 4}, {"write", 5}, {"return", 6}, {"inherits", 8}, {"local", 5}, {"void", 4}, {"main", 4},
        {"inlinecmt", 9}, {"blockcmt", 8},
        {"eof", 3},
        {"invalidchar", 11},
        {"invalidnum", 10}, {"invalidnum", 10}, {"invalidnum", 10}, {"invalidnum", 10},
        {"invalidnum", 10}, {"invalidnum", 10}, {"invalidnum", 10}, {"invalidnum", 10},
        {"invalidid", 9},
        {"unterminatedblockcomment", 25},
        {"unknown", 7}
    }};

    const auto idx = static_cast<size_t>(std::to_underlying(type));
    return (idx < TOKEN_STRINGS.size()) ? TOKEN_STRINGS[idx] : TokenStringView{"unknown", 7};
}

#endif /* COMPILER_UTILS_TOKENTYPETOSTRING_HPP_ */
