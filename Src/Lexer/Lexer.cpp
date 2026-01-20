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
        auto [startCmt, startLine, startCol] = std::tuple{current_, line_, column_};
        advance(2);

        const char *end = current_;
        while (*end != '\n' and *end != '\0') ++end;

        size_t length = end - startCmt - (end > startCmt and *(end - 1) == '\r' ? 1 : 0);
        Token *token = makeToken(TokenType::InlineComment, startCmt, length);
        token->line = startLine;
        token->column = startCol;

        if (*end == '\n')
        {
            current_ = end + 1;
            line_++;
            resetColumn();
        }

        return token;
    }

    if (peek() == '/' and peekNext() == '*')
    {
        auto [startCmt, startLine, startCol] = std::tuple{current_, line_, column_};
        int depth = 1;
        advance(2);

        auto matchDelim = [this](char c1, char c2) { return peek() == c1 and peekNext() == c2; };

        while (depth > 0 and not isAtEnd())
        {
            if (matchDelim('/', '*'))
            {
                depth++;
                advance(2);
            }
            else if (matchDelim('*', '/'))
            {
                depth--;
                advance(2);
            }
            else if (peek() == '\n')
            {
                line_++;
                advance();
                resetColumn();
            }
            else
            {
                advance();
            }
        }

        TokenType type = (isAtEnd() and depth > 0) ? TokenType::UnterminatedBlockComment : TokenType::BlockComment;
        Token *token = makeToken(type, startCmt, current_ - startCmt);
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
    const char *intEnd{};
    const char *fracStart{};
    const char *fracEnd{};

    if (*start_ == '0' and isdigit(peek()) and peek() != '.')
    {
        invalid = true;
        type = TokenType::InvalidNumLeadingZeroInInteger;
    }

    while (isdigit(peek()))
    {
        advance();
    }
    intEnd = current_;

    while (not isAtEnd())
    {
        char c = peek();

        if (c == '.' and not hasDot)
        {
            hasDot = true;
            advance();

            if (not isdigit(peek()))
            {
                invalid = true;
                type = TokenType::InvalidNumNoDigitAfterDecimalPoint;
                break;
            }

            fracStart = current_;
            while (isdigit(peek())) advance();
            fracEnd = current_;

            if (numStart[0] == '0' and intEnd - numStart > 1)
            {
                invalid = true;
                type = TokenType::InvalidNumLeadingZeroInFloat;
            }
            else if (size_t fracLen = fracEnd - fracStart; fracLen > 1 and *(fracEnd - 1) == '0')
            {
                invalid = true;
                type = TokenType::InvalidNumTrailingZeroInFloat;
            }
        }
        else if ((c == 'e' or c == 'E') and not hasExp)
        {
            if (not hasDot)
            {
                invalid = true;
                type = TokenType::InvalidNumExponentRequiresFraction;
            }

            hasExp = true;
            advance();

            if (peek() == '+' or peek() == '-') advance();

            if (not isdigit(peek()))
            {
                invalid = true;
                type = TokenType::InvalidNumNoDigitOrSignAfterExponent;
                break;
            }

            if (const char *expStart = current_; true) // TODO: fix, bad
            {
                while (isdigit(peek())) advance();
                if (size_t expLen = current_ - expStart; expLen > 1 and expStart[0] == '0')
                {
                    invalid = true;
                    type = TokenType::InvalidNumLeadingZeroInFloatExponent;
                }
            }

            if (hasDot and fracStart and fracEnd)
            {
                if (size_t fracLen = fracEnd - fracStart; fracLen > 1 and *(fracEnd - 1) == '0')
                {
                    invalid = true;
                    type = TokenType::InvalidNumTrailingZeroInFloat;
                }
            }
        }
        else if (isalpha(c))
        {
            while (isalnum(peek())) advance();
            type = TokenType::InvalidNumAlphabeticCharacterInNumber;
            invalid = true;
            break;
        }
        else
        {
            break;
        }
    }

    size_t length = current_ - numStart;

    if (invalid) return makeToken(type, numStart, length);

    type = (hasDot or hasExp) ? TokenType::FloatNum : TokenType::IntNum;
    return makeToken(type, numStart, length);
}

Token *Lexer::makeIdentifier()
{
    const char *idStart = start_;
    while (isalnum(peek()) or peek() == '_') advance();

    const std::string_view lexeme{idStart, static_cast<size_t>(current_ - idStart)};
    return makeToken(
        (*idStart == '_') ? TokenType::InvalidIdStartingWithUnderscore : keywords_.lookup(lexeme),
        idStart, lexeme.size()
    );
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
