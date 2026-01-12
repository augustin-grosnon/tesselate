#include "Lexer.hpp"
#include <cctype>
#include <iostream>

Lexer::Lexer(const char *source, Arena &arena)
    : start_(source), current_(source), line_(1), arena_(arena), keywords_()
{
}

char Lexer::Advance(size_t n)
{
    char c = *current_;
    current_ += n;
    return c;
}

constexpr char Lexer::Peek() const
{
    return *current_;
}

constexpr char Lexer::PeekNext() const
{
    return *(current_ + 1);
}

bool Lexer::Match(char expected)
{
    if (IsAtEnd() or *current_ != expected) return false;
    current_++;
    return true;
}

constexpr bool Lexer::IsAtEnd() const
{
    return *current_ == '\0';
}

void Lexer::SkipWhitespace()
{
    while (not IsAtEnd())
    {
        char c = Peek();
        switch (c)
        {
            case ' ':
            case '\r':
            case '\t':
                Advance();
                break;
            case '\n':
                line_++;
                Advance();
                break;
            default:
                return;
        }
    }
}

Token *Lexer::SkipComments()
{
    if (Peek() == '/' and PeekNext() == '/')
    {
        const char *startCmt = current_;
        size_t startLine = line_;
        Advance(2);

        const char *c = current_;
        while (*c != '\n' and *c != '\0') c++;
        size_t length = c - startCmt;

        if (length > 0 and startCmt[length - 1] == '\r') length--;

        Token *token = MakeToken(TokenType::InlineComment, startCmt, length);
        token->line = startLine;

        if (*c == '\n') { current_ = c + 1; line_++; }

        return token;
    }

    if (Peek() == '/' and PeekNext() == '*')
    {
        const char *startCmt = current_;
        size_t startLine = line_;
        int depth = 1;
        Advance(2);

        while (depth > 0 and !IsAtEnd())
        {
            if (Peek() == '/' and PeekNext() == '*')
            {
                depth++;
                Advance(2);
                continue;
            }
            if (Peek() == '*' and PeekNext() == '/')
            {
                depth--;
                Advance(2);
                continue;
            }
            if (Peek() == '\n') line_++;
            Advance();
        }

        if (IsAtEnd() and depth > 0)
            return MakeToken(TokenType::UnterminatedBlockComment, startCmt, current_ - startCmt);

        Token *token = MakeToken(TokenType::BlockComment, startCmt, current_ - startCmt);
        token->line = startLine;

        return token;
    }

    return nullptr;
}

Token *Lexer::MakeToken(TokenType type)
{
    return MakeToken(type, start_, current_ - start_);
}

Token *Lexer::MakeToken(TokenType type, const char *lexStart, size_t length)
{
    if (not lexStart) lexStart = start_;
    if (length == 0) length = current_ - start_;
    Token *token = Token::Create(arena_, type, lexStart, length, line_);
    start_ = current_;
    return token;
}

Token *Lexer::MakeNumber()
{
    const char *numStart = start_;
    bool hasDot = false;
    bool hasExp = false;
    bool invalid = false;
    const char *fracEnd = nullptr;

    if (*start_ == '0' and isdigit(Peek()) and Peek() != '.')
        invalid = true;

    while (not IsAtEnd())
    {
        char c = Peek();

        if (isdigit(c))
        {
            Advance();
        }
        else if (c == '.' and not hasDot)
        {
            hasDot = true;
            Advance();
            if (not isdigit(Peek()))
            {
                invalid = true;
                break;
            }

            while (isdigit(Peek())) Advance();
            fracEnd = current_;

            if (numStart[0] == '0' and (current_ - numStart) > 1 and numStart[1] != '.')
                invalid = true;
        }
        else if ((c == 'e' or c == 'E') and not hasExp)
        {
            hasExp = true;
            Advance();

            if (Peek() == '+' or Peek() == '-') Advance();

            if (not isdigit(Peek()))
            {
                invalid = true;
                break;
            }

            const char *expStart = current_;
            while (isdigit(Peek())) Advance();
            size_t expLen = current_ - expStart;

            if (expLen > 1 and expStart[0] == '0')
                invalid = true;
        }
        else if (isalpha(c))
        {
            Advance();
            invalid = true;
        }
        else
        {
            break;
        }
    }

    size_t length = current_ - numStart;

    if (not hasDot and not hasExp and length > 1 and numStart[0] == '0')
        invalid = true;

    if (hasDot and not hasExp and fracEnd)
    {
        size_t fracLen = fracEnd - (fracEnd - (current_ - numStart - (hasExp ? 0 : 0)));
        const char *dotPos = numStart;
        while (*dotPos != '.') dotPos++;
        const char *fracStart = dotPos + 1;
        fracLen = fracEnd - fracStart;
        if (fracLen > 1 and *(fracEnd - 1) == '0')
            invalid = true;
    }

    if (invalid)
        return MakeToken(TokenType::InvalidNum, numStart, length);

    if (hasDot or hasExp)
        return MakeToken(TokenType::FloatNum, numStart, length);

    return MakeToken(TokenType::IntNum, numStart, length);
}

Token *Lexer::MakeIdentifier()
{
    const char *idStart = start_;
    if (*start_ == '_')
    {
        while (isalnum(Peek()) or Peek() == '_') Advance();
        return MakeToken(TokenType::InvalidId, idStart, current_ - idStart);
    }

    while (isalnum(Peek()) or Peek() == '_') Advance();
    size_t length = current_ - idStart;
    std::string_view text(idStart, length);
    TokenType type = keywords_.Lookup(text);
    return MakeToken(type, idStart, length);
}

Token *Lexer::NextToken()
{
    while (true)
    {
        SkipWhitespace();
        Token *comment = SkipComments();
        if (comment) return comment;
        start_ = current_;
        if (IsAtEnd()) return MakeToken(TokenType::EndOfFile);

        char c = Advance();
        if (isalpha(c) or c == '_') return MakeIdentifier();
        if (isdigit(c)) return MakeNumber();

        switch (c)
        {
            case '+': return MakeToken(TokenType::Plus);
            case '-': return MakeToken(TokenType::Minus);
            case '*': return MakeToken(TokenType::Mult);
            case '/': return MakeToken(TokenType::Div);
            case '=':
                if (Match('=')) return MakeToken(TokenType::Eq);
                return MakeToken(TokenType::Assign);
            case '<':
                if (Match('=')) return MakeToken(TokenType::Leq);
                if (Match('>')) return MakeToken(TokenType::NotEq);
                return MakeToken(TokenType::Lt);
            case '>':
                if (Match('=')) return MakeToken(TokenType::Geq);
                return MakeToken(TokenType::Gt);
            case ':':
                if (Match(':')) return MakeToken(TokenType::ColonColon);
                return MakeToken(TokenType::Colon);
            case '(': return MakeToken(TokenType::OpenPar);
            case ')': return MakeToken(TokenType::ClosePar);
            case '{': return MakeToken(TokenType::OpenCubr);
            case '}': return MakeToken(TokenType::CloseCubr);
            case '[': return MakeToken(TokenType::OpenSqBr);
            case ']': return MakeToken(TokenType::CloseSqBr);
            case ';': return MakeToken(TokenType::Semi);
            case ',': return MakeToken(TokenType::Comma);
            case '.': return MakeToken(TokenType::Dot);
            default:
                return MakeToken(TokenType::InvalidChar, current_ - 1, 1);
        }
    }
}
