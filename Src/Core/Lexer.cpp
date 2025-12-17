#include "Lexer.hpp"
#include <cctype>

Lexer::Lexer(const char *source, Arena &arena)
    : start_(source), current_(source), line_(1), arena_(arena), keywords_()
{
}

char Lexer::Advance()
{
    return *current_++;
}

char Lexer::Peek() const
{
    return *current_;
}

char Lexer::PeekNext() const
{
    return *(current_ + 1);
}

bool Lexer::Match(char expected)
{
    if (IsAtEnd() || *current_ != expected) return false;
    current_++;
    return true;
}

bool Lexer::IsAtEnd() const
{
    return *current_ == '\0';
}

void Lexer::SkipWhitespace()
{
    while (!IsAtEnd())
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
    if (Peek() == '/' && PeekNext() == '/')
    {
        const char *startCmt = current_;
        size_t startLine = line_;
        Advance(); Advance();

        const char *c = current_;
        while (*c != '\n' && *c != '\0') c++;
        size_t length = c - startCmt;

        if (length > 0 && startCmt[length - 1] == '\r') length--;

        Token *token = MakeToken(TokenType::InlineComment, startCmt, length);
        token->line = startLine;

        if (*c == '\n') { current_ = c + 1; line_++; }

        return token;
    }

    if (Peek() == '/' && PeekNext() == '*')
    {
        const char *startCmt = current_;
        size_t startLine = line_;
        int depth = 1;
        Advance(); Advance();

        while (depth > 0 && !IsAtEnd())
        {
            if (Peek() == '/' && PeekNext() == '*') { depth++; Advance(); Advance(); continue; }
            if (Peek() == '*' && PeekNext() == '/') { depth--; Advance(); Advance(); continue; }
            if (Peek() == '\n') line_++;
            Advance();
        }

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
    if (!lexStart) lexStart = start_;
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

    if (*start_ == '0' && isdigit(PeekNext()) && PeekNext() != '.')
        invalid = true;

    while (!IsAtEnd())
    {
        char c = Peek();

        if (isdigit(c))
        {
            Advance();
        }
        else if (c == '.' && !hasDot)
        {
            hasDot = true;
            Advance();
            if (!isdigit(Peek()))
            {
                invalid = true;
                break;
            }

            const char *fracStart = current_;
            while (isdigit(Peek())) Advance();
            size_t fracLen = current_ - fracStart;

            if (numStart[0] == '0' && (current_ - numStart) > 1 && numStart[1] != '.')
                invalid = true;

            if (fracLen > 1 && *(current_ - 1) == '0')
                invalid = true;
        }
        else if ((c == 'e' || c == 'E') && !hasExp)
        {
            hasExp = true;
            Advance();

            if (Peek() == '+' || Peek() == '-') Advance();

            if (!isdigit(Peek()))
            {
                invalid = true;
                break;
            }

            const char *expStart = current_;
            while (isdigit(Peek())) Advance();
            size_t expLen = current_ - expStart;

            if (expLen > 1 && expStart[0] == '0')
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

    if (!hasDot && !hasExp && length > 1 && numStart[0] == '0')
        invalid = true;

    if (invalid)
        return MakeToken(TokenType::InvalidNum, numStart, length);

    if (hasDot || hasExp)
        return MakeToken(TokenType::Float, numStart, length);

    return MakeToken(TokenType::Integer, numStart, length);
}

Token *Lexer::MakeIdentifier()
{
    const char *idStart = start_;
    if (*start_ == '_')
    {
        while (isalnum(Peek()) || Peek() == '_') Advance();
        return MakeToken(TokenType::InvalidId, idStart, current_ - idStart);
    }

    while (isalnum(Peek()) || Peek() == '_') Advance();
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
        if (isalpha(c) || c == '_') return MakeIdentifier();
        if (isdigit(c)) return MakeNumber();

        switch (c)
        {
            case '+': return MakeToken(TokenType::Plus);
            case '-': return MakeToken(TokenType::Minus);
            case '*': return MakeToken(TokenType::Mult);
            case '/': return MakeToken(TokenType::Div);
            case '=':
                if (Match('>')) return MakeToken(TokenType::Arrow);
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
                if (Match('=')) return MakeToken(TokenType::Assign);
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
