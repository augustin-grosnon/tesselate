#ifndef COMPILER_LEXER_KEYWORDTABLE_HPP_
#define COMPILER_LEXER_KEYWORDTABLE_HPP_

#include "Token.hpp"
#include <cstddef>
#include <array>
#include <string_view>

class KeywordTable final
{
    public:
        constexpr KeywordTable() = default;

        constexpr TokenType lookup(std::string_view text) const;

    private:
        struct Entry
        {
            std::string_view keyword;
            TokenType type;
        };

        // TODO: remove the now useless parts
        static constexpr std::array<Entry, 21> kKeywords =
        {{
            {"if", TokenType::If},
            {"then", TokenType::Then},
            {"else", TokenType::Else},
            {"while", TokenType::While},
            {"class", TokenType::Class},
            {"integer", TokenType::Integer},
            {"float", TokenType::Float},
            {"do", TokenType::Do},
            {"end", TokenType::End},
            {"public", TokenType::Public},
            {"private", TokenType::Private},
            {"or", TokenType::Or},
            {"and", TokenType::And},
            {"not", TokenType::Not},
            {"read", TokenType::Read},
            {"write", TokenType::Write},
            {"return", TokenType::Return},
            {"inherits", TokenType::Inherits},
            {"local", TokenType::Local},
            {"void", TokenType::Void},
            {"main", TokenType::Main},
        }};

        static constexpr size_t hash(std::string_view text);

        static constexpr size_t probeStep(size_t i);
};

constexpr TokenType KeywordTable::lookup(std::string_view text) const
{
    if (text.empty() || text.length() > 8) return TokenType::Identifier;

    switch (text.length())
    {
        case 2:
            if (text == "if") return TokenType::If;
            if (text == "do") return TokenType::Do;
            if (text == "or") return TokenType::Or;
            break;
        case 3:
            if (text == "end") return TokenType::End;
            if (text == "and") return TokenType::And;
            if (text == "not") return TokenType::Not;
            break;
        case 4:
            if (text == "then") return TokenType::Then;
            if (text == "else") return TokenType::Else;
            if (text == "read") return TokenType::Read;
            if (text == "void") return TokenType::Void;
            if (text == "main") return TokenType::Main;
            break;
        case 5:
            if (text == "while") return TokenType::While;
            if (text == "class") return TokenType::Class;
            if (text == "float") return TokenType::Float;
            if (text == "write") return TokenType::Write;
            if (text == "local") return TokenType::Local;
            break;
        case 6:
            if (text == "public") return TokenType::Public;
            if (text == "return") return TokenType::Return;
            break;
        case 7:
            if (text == "integer") return TokenType::Integer;
            if (text == "private") return TokenType::Private;
            break;
        case 8:
            if (text == "inherits") return TokenType::Inherits;
            break;
    }
    return TokenType::Identifier;
}

constexpr size_t KeywordTable::hash(std::string_view text)
{
    size_t hash = 0;
    for (char c : text)
    {
        hash = hash * 31 + static_cast<unsigned char>(c);
    }
    return hash % kKeywords.size();
}

constexpr size_t KeywordTable::probeStep(size_t i)
{
    return i + 1;
}

#endif /* COMPILER_LEXER_KEYWORDTABLE_HPP_ */
