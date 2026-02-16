#include "TokenWriter.hpp"
#include "TokenHelpers.hpp"
#include "LexerErrorDescriptions.hpp"
#include <cstring>

bool needsEscaping(TokenType type)
{
    return type == TokenType::BlockComment or type == TokenType::UnterminatedBlockComment;
}

void appendEscapedText(FileWriter &out, const char *text, size_t length, bool escapeNeeded)
{
    if (!text || length == 0) return;

    if (!escapeNeeded)
    {
        const char *cr = static_cast<const char*>(std::memchr(text, '\r', length));
        if (!cr)
        {
            out.append(text, length);
        }
        else
        {
            const char *it = text;
            const char *end = text + length;
            while (it < end)
            {
                cr = static_cast<const char*>(std::memchr(it, '\r', end - it));
                if (!cr)
                {
                    out.append(it, end - it);
                    break;
                }
                if (cr > it) out.append(it, cr - it);
                it = cr + 1;
            }
        }
    }
    else
    {
        const char *it = text;
        const char *end = text + length;
        while (it < end)
        {
            const char *special = it;
            while (special < end)
            {
                char c = *special;
                if (c == '\n' || c == '\r' || c == '\t' || c == '\\' || c == '"')
                    break;
                ++special;
            }

            if (special > it)
                out.append(it, special - it);

            if (special >= end) break;

            char c = *special;
            switch (c)
            {
                case '\n': out.append("\\n", 2); break;
                case '\r': break;
                case '\t': out.append("\\t", 2); break;
                case '\\': out.append("\\\\", 2); break;
                case '"':  out.append("\\\"", 2); break;
            }
            it = special + 1;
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
        if (!firstInLineToken) tokensOut.append('\n');
        currentLine = token->line;
        firstInLineToken = true;
    }

    if (!firstInLineToken) tokensOut.append(' ');

    tokensOut.append('[');
    tokensOut.append(tokenStr.str, tokenStr.len);
    tokensOut.append(", ", 2);

    appendEscapedText(tokensOut, token->lexeme, token->length, escapeNeeded);

    tokensOut.append(", ", 2);
    tokensOut.appendInt(token->line);
    tokensOut.append(':');
    tokensOut.appendInt(token->column);
    tokensOut.append(']');
    firstInLineToken = false;

    if (!firstInLineFlaci)
        flaciOut.append(' ');
    else
        firstInLineFlaci = false;

    if (token->type != TokenType::BlockComment && token->type != TokenType::InlineComment)
    {
        flaciOut.append(tokenStr.str, tokenStr.len);
    }
}
