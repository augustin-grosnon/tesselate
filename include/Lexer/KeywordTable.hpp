#ifndef COMPILER_LEXER_KEYWORDTABLE_HPP_
#define COMPILER_LEXER_KEYWORDTABLE_HPP_

#include "Lexer/Token.hpp"

#include <cstddef>
#include <string_view>

class KeywordTable final
{
public:

    constexpr KeywordTable() = default;

    [[nodiscard]] static constexpr auto lookup(std::string_view sv) noexcept -> TokenType;

private:

    static constexpr std::size_t maxKeywordLength_ = 8;
    static_assert(
        maxKeywordLength_ == std::string_view{"inherits"}.size(),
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
        if (sv == "do")
        {
            return TokenType::Do;
        }
        if (sv == "or")
        {
            return TokenType::Or;
        }
        break;
    case 3:
        if (sv == "end")
        {
            return TokenType::End;
        }
        if (sv == "and")
        {
            return TokenType::And;
        }
        if (sv == "not")
        {
            return TokenType::Not;
        }
        break;
    case 4:
        if (sv == "then")
        {
            return TokenType::Then;
        }
        if (sv == "else")
        {
            return TokenType::Else;
        }
        if (sv == "read")
        {
            return TokenType::Read;
        }
        if (sv == "void")
        {
            return TokenType::Void;
        }
        if (sv == "main")
        {
            return TokenType::Main;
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
        if (sv == "write")
        {
            return TokenType::Write;
        }
        if (sv == "local")
        {
            return TokenType::Local;
        }
        break;
    case 6:
        if (sv == "public")
        {
            return TokenType::Public;
        }
        if (sv == "return")
        {
            return TokenType::Return;
        }
        break;
    case 7:
        if (sv == "integer")
        {
            return TokenType::Integer;
        }
        if (sv == "private")
        {
            return TokenType::Private;
        }
        break;
    case 8:
        if (sv == "inherits")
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
