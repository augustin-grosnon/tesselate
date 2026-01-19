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
    size_t index = hash(text);
    size_t startIndex = index;
    do
    {
        const auto &entry = kKeywords[index];
        if (entry.keyword == text)
        {
            return entry.type;
        }
        index = (index + 1) % kKeywords.size();
    } while (index != startIndex);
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
