#include "TokenWriter.hpp"
#include "FileWriter.hpp"
#include "LexerErrorDescriptions.hpp"
#include "Token.hpp"
#include "TokenHelpers.hpp"
#include <cstring>
#include <string>

auto needsEscaping(TokenType type) -> bool
{
    return type == TokenType::BlockComment or type == TokenType::UnterminatedBlockComment;
}

void appendEscapedText(FileWriter &out, const char *text, size_t length, bool escapeNeeded)
{
    if ((text == nullptr) || length == 0) { return; }

    if (!escapeNeeded)
    {
        const char *cret = static_cast<const char*>(std::memchr(text, '\r', length));
        if (cret == nullptr)
        {
            out.append(text, length);
        }
        else
        {
            const char *it = text;
            const char *end = text + length;
            while (it < end)
            {
                cret = static_cast<const char*>(std::memchr(it, '\r', static_cast<size_t>(end - it)));
                if (cret == nullptr)
                {
                    out.append(it, static_cast<size_t>(end - it));
                    break;
                }
                if (cret > it) { out.append(it, static_cast<size_t>(cret - it)); }
                it = cret + 1;
            }
        }
    }
    else
    {
        const char *iter = text;
        const char *end = text + length;
        while (iter < end)
        {
            const char *special = iter;
            while (special < end)
            {
                char chr = *special;
                if (chr == '\n' || chr == '\r' || chr == '\t' || chr == '\\' || chr == '"')
                {
                    break;
                }
                ++special;
            }

            if (special > iter)
            {
                out.append(iter, static_cast<size_t>(special - iter));
            }

            if (special >= end) { break; }

            char chr = *special;
            switch (chr)
            {
                case '\n': out.append("\\n", 2); break;
                case '\r': break;
                case '\t': out.append("\\t", 2); break;
                case '\\': out.append("\\\\", 2); break;
                case '"':  out.append("\\\"", 2); break;
                default: break;
            }
            iter = special + 1;
        }
    }
}

void writeToken(FileWriter &tokensOut, FileWriter &flaciOut, FileWriter &errorsOut, const Token *token, const std::string &filePath, size_t &currentLine, bool &firstInLineToken, bool &firstInLineFlaci)
{
    auto tokenStr = tokenTypeToStringView(token->type);
    bool escapeNeeded = needsEscaping(token->type);

    if (isErrorToken(token->type))
    {
        errorsOut.append(filePath.c_str(), filePath.size());
        errorsOut.append(':');
        errorsOut.appendInt(token->line);
        errorsOut.append(':');
        errorsOut.appendInt(token->column);
        errorsOut.append(": Lexical error: ", 17);

        const char *desc = getErrorDescription(token->type);
        errorsOut.append(desc, std::strlen(desc));
        errorsOut.append(": \"", 3);

        appendEscapedText(errorsOut, token->lexeme, token->length, escapeNeeded);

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

    appendEscapedText(tokensOut, token->lexeme, token->length, escapeNeeded);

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
