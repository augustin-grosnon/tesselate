#ifndef TESSELATE_LEXER_KEYWORDTABLE_HPP
#define TESSELATE_LEXER_KEYWORDTABLE_HPP

#include "tesselate/Lexer/Token.hpp"

#include <cstddef>
#include <string_view>

class KeywordTable final
{
public:

    constexpr KeywordTable() = default;

    [[nodiscard]] static constexpr auto lookup(std::string_view sv) noexcept -> TokenType;

private:

    static constexpr std::size_t maxKeywordLength_ = 6;
    static_assert(
        maxKeywordLength_ == std::string_view{"return"}.size(),
        "maxKeywordLength_ must equal the length of the longest keyword"
    );
};

constexpr auto KeywordTable::lookup(
    std::string_view sv
) noexcept -> TokenType
{
    if (sv.empty() || sv.size() > maxKeywordLength_)
    {
        return TokenType::Identifier;
    }

    switch (sv.size())
    {
    case 2:
        if (sv == "if")
        {
            return TokenType::If;
        }
        if (sv == "fn")
        {
            return TokenType::Fn;
        }
        break;
    case 3:
        if (sv == "int")
        {
            return TokenType::Int;
        }
        if (sv == "pub")
        {
            return TokenType::Pub;
        }
        if (sv == "let")
        {
            return TokenType::Let;
        }
        break;
    case 4:
        if (sv == "else")
        {
            return TokenType::Else;
        }
        if (sv == "read")
        {
            return TokenType::Read;
        }
        break;
    case 5:
        if (sv == "while")
        {
            return TokenType::While;
        }
        if (sv == "class")
        {
            return TokenType::Class;
        }
        if (sv == "float")
        {
            return TokenType::Float;
        }
        if (sv == "print")
        {
            return TokenType::Print;
        }
        break;
    case 6:
        if (sv == "return")
        {
            return TokenType::Return;
        }
        if (sv == "import")
        {
            return TokenType::Import;
        }
        break;
    default:
        break;
    }
    return TokenType::Identifier;
}

#endif // TESSELATE_LEXER_KEYWORDTABLE_HPP
