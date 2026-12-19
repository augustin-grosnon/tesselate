#include "tesselate/Utils/IO/TokenWriter.hpp"

#include "tesselate/Lexer/LexerErrorDescriptions.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Lexer/TokenHelpers.hpp" // IWYU pragma: keep
#include "tesselate/Utils/Enum/Enum.hpp"
#include "tesselate/Utils/IO/FileWriter.hpp"
#include "tesselate/Utils/Str/Str.hpp"

#include <cstring>
#include <span>
#include <string_view>

auto needsEscaping(
    TokenType type
) noexcept -> bool
{
    return type == TokenType::BlockComment or type == TokenType::UnterminatedBlockComment;
}

void appendEscapedText(
    FileWriter& out, std::span<const char> text, bool escapeNeeded
)
{
    if (text.empty())
    {
        return;
    }

    if (escapeNeeded)
    {
        utils::str::appendEscaped(
            out, std::string_view{text.data(), text.size()}, utils::str::EscapeMode::Newlines
        );
        return;
    }

    const char* begin = text.data();
    const char* end = begin + text.size();
    const char* it = begin;
    while (it < end)
    {
        const char* cret =
            static_cast<const char*>(std::memchr(it, '\r', static_cast<size_t>(end - it)));
        if (cret == nullptr)
        {
            out << std::string_view{it, static_cast<size_t>(end - it)};
            break;
        }
        if (cret > it)
        {
            out << std::string_view{it, static_cast<size_t>(cret - it)};
        }
        it = cret + 1;
    }
}

void writeToken(
    FileWriter& tokensOut,
    FileWriter& flaciOut,
    FileWriter& errorsOut,
    const Token* token,
    std::string_view filePath,
    size_t& currentLine,
    bool& firstInLineToken,
    bool& firstInLineFlaci
)
{
    auto tokenStr = utils::enums::name(token->type);
    const bool escapeNeeded = needsEscaping(token->type);

    if (isErrorToken(token->type))
    {
        errorsOut << filePath << ':' << token->line << ':' << token->column
                  << ": Lexical error: " << getErrorDescription(token->type) << ": \"";
        appendEscapedText(errorsOut, {token->lexeme}, escapeNeeded);
        errorsOut << "\"\n";
    }

    if (token->line != currentLine)
    {
        if (!firstInLineToken)
        {
            tokensOut << '\n';
        }
        currentLine = token->line;
        firstInLineToken = true;
    }

    if (!firstInLineToken)
    {
        tokensOut << ' ';
    }

    tokensOut << '[' << tokenStr << ", ";
    appendEscapedText(tokensOut, {token->lexeme}, escapeNeeded);
    tokensOut << ", " << token->line << ':' << token->column << ']';
    firstInLineToken = false;

    if (!firstInLineFlaci)
    {
        flaciOut << ' ';
    }
    else
    {
        firstInLineFlaci = false;
    }

    if (token->type != TokenType::BlockComment && token->type != TokenType::InlineComment)
    {
        flaciOut << tokenStr;
    }
}
