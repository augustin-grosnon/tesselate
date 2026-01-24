#include "TokenHelpers.hpp"
#include <array>
#include <utility>

const char *tokenTypeToString(TokenType type)
{
    static constexpr std::array<const char*, 67> TOKEN_STRINGS = {
        "id", "intnum", "floatnum",
        "eq", "noteq", "lt", "gt", "leq", "geq",
        "plus", "minus", "mult", "div", "assign",
        "openpar", "closepar", "opencubr", "closecubr", "opensqbr", "closesqbr",
        "semi", "comma", "dot", "colon", "coloncolon",
        "if", "then", "else", "while", "class", "integer", "float",
        "do", "end", "public", "private",
        "or", "and", "not",
        "read", "write", "return", "inherits", "local", "void", "main",
        "inlinecmt", "blockcmt",
        "eof",
        "invalidchar",
        "invalidnum", "invalidnum", "invalidnum", "invalidnum",
        "invalidnum", "invalidnum", "invalidnum", "invalidnum",
        "invalidid",
        "unterminatedblockcomment",
        "unknown"
    };

    const auto idx = static_cast<size_t>(std::to_underlying(type));
    return (idx < TOKEN_STRINGS.size()) ? TOKEN_STRINGS[idx] : "unknown";
}
