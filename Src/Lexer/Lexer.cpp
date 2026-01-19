#include "Lexer.hpp"
#include <cctype>
#include <iostream>

Lexer::Lexer(const char *source, Arena &arena)
    : start_(source), current_(source), line_(1), column_(1), startColumn_(1), arena_(arena), keywords_()
{
}

char Lexer::advance(size_t n)
{
    char c = *current_;
    current_ += n;
    column_ += n;
    return c;
}

constexpr char Lexer::peek() const
{
    return *current_;
}

constexpr char Lexer::peekNext() const
{
    return *(current_ + 1);
}

bool Lexer::match(char expected)
{
    if (isAtEnd() or *current_ != expected) return false;
    current_++;
    column_++;
    return true;
}

constexpr bool Lexer::isAtEnd() const
{
    return *current_ == '\0';
}

void Lexer::skipWhitespace()
{
    while (not isAtEnd())
    {
        char c = peek();
        switch (c)
        {
            case ' ':
            case '\r':
            case '\t':
                advance();
                break;
            case '\n':
                line_++;
                advance();
                resetColumn();
                break;
            default:
                return;
        }
    }
}

Token *Lexer::skipComments()
{
    if (peek() == '/' and peekNext() == '/')
    {
        const char *startCmt = current_;
        size_t startLine = line_;
        size_t startCol = column_;
        advance(2);

        const char *c = current_;
        while (*c != '\n' and *c != '\0') c++;
        size_t length = c - startCmt;

        if (length > 0 and startCmt[length - 1] == '\r') length--;

        Token *token = makeToken(TokenType::InlineComment, startCmt, length);
        token->line = startLine;
        token->column = startCol;

        if (*c == '\n')
        {
            current_ = c + 1;
            line_++;
            resetColumn();
        }

        return token;
    }

    if (peek() == '/' and peekNext() == '*')
    {
        const char *startCmt = current_;
        size_t startLine = line_;
        size_t startCol = column_;
        int depth = 1;
        advance(2);

        while (depth > 0 and !isAtEnd())
        {
            if (peek() == '/' and peekNext() == '*')
            {
                depth++;
                advance(2);
                continue;
            }
            if (peek() == '*' and peekNext() == '/')
            {
                depth--;
                advance(2);
                continue;
            }
            if (peek() == '\n')
            {
                line_++;
                advance();
                resetColumn();
                continue;
            }
            advance();
        }

        if (isAtEnd() and depth > 0)
        {
            Token *token = makeToken(TokenType::UnterminatedBlockComment, startCmt, current_ - startCmt);
            token->line = startLine;
            token->column = startCol;
            return token;
        }

        Token *token = makeToken(TokenType::BlockComment, startCmt, current_ - startCmt);
        token->line = startLine;
        token->column = startCol;

        return token;
    }

    return nullptr;
}

Token *Lexer::makeToken(TokenType type)
{
    return makeToken(type, start_, current_ - start_);
}

Token *Lexer::makeToken(TokenType type, const char *lexStart, size_t length)
{
    if (not lexStart) lexStart = start_;
    if (length == 0) length = current_ - start_;
    Token *token = Token::create(arena_, type, lexStart, length, line_, startColumn_);
    start_ = current_;
    return token;
}

Token *Lexer::makeNumber()
{
    const char *numStart = start_;
    bool hasDot = false;
    bool hasExp = false;
    bool invalid = false;
    TokenType type = TokenType::Unknown;
    const char *fracEnd = nullptr;

    // TODO: check why we check both isdigit and peek, might be redundant
    if (*start_ == '0' and isdigit(peek()) and peek() != '.')
    {
        invalid = true;
        type = TokenType::InvalidNumLeadingZeroInInteger;
    }

    while (not isAtEnd())
    {
        char c = peek();

        if (isdigit(c))
        {
            advance();
        }
        else if (c == '.' and not hasDot)
        {
            hasDot = true;
            advance();
            if (not isdigit(peek()))
            {
                invalid = true;
                type = TokenType::InvalidNumNoDigitAfterDecimalPoint;
                break;
            }

            while (isdigit(peek())) advance();
            fracEnd = current_;

            // TODO: check why this case is necessary and what error should be triggered
            if (numStart[0] == '0' and (current_ - numStart) > 1 and numStart[1] != '.')
            {
                invalid = true;
                type = TokenType::InvalidNumLeadingZeroInInteger;
            }
        }
        else if ((c == 'e' or c == 'E') and not hasExp)
        {
            hasExp = true;
            advance();

            if (peek() == '+' or peek() == '-') advance();

            if (not isdigit(peek()))
            {
                invalid = true;
                type = TokenType::InvalidNumNoDigitOrSignAfterExponent;
                break;
            }

            const char *expStart = current_;
            while (isdigit(peek())) advance();
            size_t expLen = current_ - expStart;

            if (expLen > 1 and expStart[0] == '0')
            {
                invalid = true;
                type = TokenType::InvalidNumLeadingZeroInFloatExponent;
            }
        }
        else if (isalpha(c))
        {
            advance();
            type = TokenType::InvalidNumAlphabeticCharacterInNumber;
            invalid = true;
        }
        else
        {
            break;
        }
    }

    size_t length = current_ - numStart;

    if (length > 1 and numStart[0] == '0')
    {
        invalid = true;
        if (not hasDot and not hasExp)
        {
            type = TokenType::InvalidNumLeadingZeroInInteger;
        }
        else
        {
            type = TokenType::InvalidNumLeadingZeroInFloat;
        }
    }

    if (hasDot and not hasExp and fracEnd)
    {
        size_t fracLen = fracEnd - (fracEnd - (current_ - numStart - (hasExp ? 0 : 0)));
        const char *dotPos = numStart;
        while (*dotPos != '.') dotPos++;
        const char *fracStart = dotPos + 1;
        fracLen = fracEnd - fracStart;
        if (fracLen > 1 and *(fracEnd - 1) == '0')
        {
            invalid = true;
            type = TokenType::InvalidNumTrailingZeroInFloat;
        }
    }

    if (invalid)
    {
        return makeToken(type, numStart, length);
    }

    if (hasDot or hasExp)
    {
        type = TokenType::FloatNum;
        return makeToken(type, numStart, length);
    }

    type = TokenType::IntNum;
    return makeToken(type, numStart, length);
}

Token *Lexer::makeIdentifier()
{
    const char *idStart = start_;
    if (*start_ == '_')
    {
        while (isalnum(peek()) or peek() == '_') advance();
        return makeToken(TokenType::InvalidIdStartingWithUnderscore, idStart, current_ - idStart);
    }

    while (isalnum(peek()) or peek() == '_') advance();
    size_t length = current_ - idStart;
    std::string_view text(idStart, length);
    TokenType type = keywords_.lookup(text);
    return makeToken(type, idStart, length);
}

void Lexer::resetColumn()
{
    column_ = 1;
}

Token *Lexer::nextToken()
{
    while (true)
    {
        skipWhitespace();
        Token *comment = skipComments();
        if (comment) return comment;
        start_ = current_;
        if (isAtEnd()) return makeToken(TokenType::EndOfFile);

        startColumn_ = column_;
        char c = advance();
        if (isalpha(c) or c == '_') return makeIdentifier();
        if (isdigit(c)) return makeNumber();

        switch (c)
        {
            case '+': return makeToken(TokenType::Plus);
            case '-': return makeToken(TokenType::Minus);
            case '*': return makeToken(TokenType::Mult);
            case '/': return makeToken(TokenType::Div);
            case '=':
                if (match('=')) return makeToken(TokenType::Eq);
                return makeToken(TokenType::Assign);
            case '<':
                if (match('=')) return makeToken(TokenType::Leq);
                if (match('>')) return makeToken(TokenType::NotEq);
                return makeToken(TokenType::Lt);
            case '>':
                if (match('=')) return makeToken(TokenType::Geq);
                return makeToken(TokenType::Gt);
            case ':':
                if (match(':')) return makeToken(TokenType::ColonColon);
                return makeToken(TokenType::Colon);
            case '(': return makeToken(TokenType::OpenPar);
            case ')': return makeToken(TokenType::ClosePar);
            case '{': return makeToken(TokenType::OpenCubr);
            case '}': return makeToken(TokenType::CloseCubr);
            case '[': return makeToken(TokenType::OpenSqBr);
            case ']': return makeToken(TokenType::CloseSqBr);
            case ';': return makeToken(TokenType::Semi);
            case ',': return makeToken(TokenType::Comma);
            case '.': return makeToken(TokenType::Dot);
            default:
                return makeToken(TokenType::InvalidChar, current_ - 1, 1);
        }
    }
}
