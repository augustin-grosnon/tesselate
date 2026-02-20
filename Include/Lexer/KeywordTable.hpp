#ifndef COMPILER_LEXER_KEYWORDTABLE_HPP_
#define COMPILER_LEXER_KEYWORDTABLE_HPP_

#include "Token.hpp"
#include <cstddef>

class KeywordTable final
{
    public:
        constexpr KeywordTable() = default;

        static constexpr auto lookup(const char *text, size_t length) -> TokenType;

    private:
        static constexpr size_t maxKeywordLength_ = 8;
};

constexpr auto KeywordTable::lookup(const char *text, size_t length) -> TokenType
{
    if ((text == nullptr) || length == 0 || length > maxKeywordLength_)
    {
        return TokenType::Identifier;
    }

    switch (length)
    {
        case 2:
            if (text[0] == 'i' && text[1] == 'f')
            {
                return TokenType::If;
            }
            if (text[0] == 'd' && text[1] == 'o')
            {
                return TokenType::Do;
            }
            if (text[0] == 'o' && text[1] == 'r')
            {
                return TokenType::Or;
            }
            break;
        case 3:
            if (text[0] == 'e' && text[1] == 'n' && text[2] == 'd')
            {
                return TokenType::End;
            }
            if (text[0] == 'a' && text[1] == 'n' && text[2] == 'd')
            {
                return TokenType::And;
            }
            if (text[0] == 'n' && text[1] == 'o' && text[2] == 't')
            {
                return TokenType::Not;
            }
            break;
        case 4:
            if (__builtin_memcmp(text, "then", 4) == 0)
            {
                return TokenType::Then;
            }
            if (__builtin_memcmp(text, "else", 4) == 0)
            {
                return TokenType::Else;
            }
            if (__builtin_memcmp(text, "read", 4) == 0)
            {
                return TokenType::Read;
            }
            if (__builtin_memcmp(text, "void", 4) == 0)
            {
                return TokenType::Void;
            }
            if (__builtin_memcmp(text, "main", 4) == 0)
            {
                return TokenType::Main;
            }
            break;
        case 5:
            if (__builtin_memcmp(text, "while", 5) == 0)
            {
                return TokenType::While;
            }
            if (__builtin_memcmp(text, "class", 5) == 0)
            {
                return TokenType::Class;
            }
            if (__builtin_memcmp(text, "float", 5) == 0)
            {
                return TokenType::Float;
            }
            if (__builtin_memcmp(text, "write", 5) == 0)
            {
                return TokenType::Write;
            }
            if (__builtin_memcmp(text, "local", 5) == 0)
            {
                return TokenType::Local;
            }
            break;
        case 6:
            if (__builtin_memcmp(text, "public", 6) == 0)
            {
                return TokenType::Public;
            }
            if (__builtin_memcmp(text, "return", 6) == 0)
            {
                return TokenType::Return;
            }
            break;
        case 7:
            if (__builtin_memcmp(text, "integer", 7) == 0)
            {
                return TokenType::Integer;
            }
            if (__builtin_memcmp(text, "private", 7) == 0)
            {
                return TokenType::Private;
            }
            break;
        case 8:
            if (__builtin_memcmp(text, "inherits", 8) == 0)
            {
                return TokenType::Inherits;
            }
            break;
        default:
            break;
    }
    return TokenType::Identifier;
}

#endif /* COMPILER_LEXER_KEYWORDTABLE_HPP_ */
