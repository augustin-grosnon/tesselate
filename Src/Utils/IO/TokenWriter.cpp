#include "Lexer/LexerErrorDescriptions.hpp"
#include "Lexer/Token.hpp"
#include "Lexer/TokenHelpers.hpp"
#include "Utils/IO/FileWriter.hpp"
#include "Utils/IO/TokenWriter.hpp"
#include "Utils/Str/Str.hpp"
#include <cstring>
#include <span>
#include <string_view>

auto needsEscaping(TokenType type) noexcept -> bool
{
    return type == TokenType::BlockComment or type == TokenType::UnterminatedBlockComment;
}

void appendEscapedText(FileWriter &out, std::span<const char> text, bool escapeNeeded)
{
    if (text.empty()) { return; }

    if (escapeNeeded)
    {
        utils::str::appendEscaped(out, std::string_view{text.data(), text.size()}, utils::str::EscapeMode::Newlines);
        return;
    }

    const char *begin = text.data();
    const char *end   = begin + text.size();
    const char *it    = begin;
    while (it < end)
    {
        const char *cret = static_cast<const char*>(std::memchr(it, '\r', static_cast<size_t>(end - it)));
        if (cret == nullptr)
        {
            out.append(it, static_cast<size_t>(end - it));
            break;
        }
        if (cret > it) { out.append(it, static_cast<size_t>(cret - it)); }
        it = cret + 1;
    }
}

void writeToken(FileWriter &tokensOut, FileWriter &flaciOut, FileWriter &errorsOut, const Token *token, std::string_view filePath, size_t &currentLine, bool &firstInLineToken, bool &firstInLineFlaci)
{
    auto tokenStr = tokenTypeToStringView(token->type);
    bool escapeNeeded = needsEscaping(token->type);

    if (isErrorToken(token->type))
    {
        errorsOut.append(filePath);
        errorsOut.append(':');
        errorsOut.appendInt(token->line);
        errorsOut.append(':');
        errorsOut.appendInt(token->column);
        errorsOut.append(": Lexical error: ");

        errorsOut.append(getErrorDescription(token->type));
        errorsOut.append(": \"");

        appendEscapedText(errorsOut, {token->lexeme, token->length}, escapeNeeded);

        errorsOut.append("\"\n", 2);
    }

    if (token->line != currentLine)
    {
        if (!firstInLineToken)
        {
            tokensOut.append('\n');
        }
        currentLine = token->line;
        firstInLineToken = true;
    }

    if (!firstInLineToken)
    {
        tokensOut.append(' ');
    }

    tokensOut.append('[');
    tokensOut.append(tokenStr.data(), tokenStr.size());
    tokensOut.append(", ", 2);

    appendEscapedText(tokensOut, {token->lexeme, token->length}, escapeNeeded);

    tokensOut.append(", ", 2);
    tokensOut.appendInt(token->line);
    tokensOut.append(':');
    tokensOut.appendInt(token->column);
    tokensOut.append(']');
    firstInLineToken = false;

    if (!firstInLineFlaci)
    {
        flaciOut.append(' ');
    }
    else
    {
        firstInLineFlaci = false;
    }

    if (token->type != TokenType::BlockComment && token->type != TokenType::InlineComment)
    {
        flaciOut.append(tokenStr.data(), tokenStr.size());
    }
}
