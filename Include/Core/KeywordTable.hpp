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

        constexpr TokenType Lookup(std::string_view text) const;

    private:
        struct Entry
        {
            std::string_view keyword;
            TokenType type;
        };

        static constexpr std::array<Entry, 23> kKeywords =
        {{
            {"int", TokenType::Int},
            {"float", TokenType::FloatKw},
            {"void", TokenType::Void},
            {"class", TokenType::Class},
            {"self", TokenType::Self},
            {"isa", TokenType::Isa},
            {"implementation", TokenType::Implementation},
            {"while", TokenType::While},
            {"if", TokenType::If},
            {"then", TokenType::Then},
            {"else", TokenType::Else},
            {"and", TokenType::And},
            {"or", TokenType::Or},
            {"not", TokenType::Not},
            {"read", TokenType::Read},
            {"write", TokenType::Write},
            {"return", TokenType::Return},
            {"local", TokenType::Local},
            {"constructor", TokenType::Constructor},
            {"attribute", TokenType::Attribute},
            {"function", TokenType::Function},
            {"public", TokenType::Public},
            {"private", TokenType::Private},
        }};

        static constexpr size_t Hash(std::string_view text)
        {
            size_t hash = 0;
            for (char c : text)
            {
                hash = hash * 31 + static_cast<unsigned char>(c);
            }
            return hash % kKeywords.size();
        }

        static constexpr size_t ProbeStep(size_t i)
        {
            return i + 1;
        }
};

constexpr TokenType KeywordTable::Lookup(std::string_view text) const
{
    size_t index = Hash(text);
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

#endif  // COMPILER_LEXER_KEYWORDTABLE_HPP_
