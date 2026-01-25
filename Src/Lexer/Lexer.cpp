#include "Lexer.hpp"
#include <cctype>
#include <iostream>
#include <utility>

static inline constexpr bool isAlpha(char c) noexcept
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static inline constexpr bool isDigit(char c) noexcept
{
    return c >= '0' && c <= '9';
}

static inline constexpr bool isAlnum(char c) noexcept
{
    return isAlpha(c) || isDigit(c);
}

Lexer::Lexer(const char *source, Arena &arena, bool enableTiming)
    : start_(source), current_(source), line_(1), column_(1), startColumn_(1), arena_(arena), keywords_(),
      endToken_{TokenType::EndOfFile, nullptr, 0, 0, 0}, enableTiming_(enableTiming), accumulatedLexingTime_(0)
{
}

inline char Lexer::advance(size_t n) noexcept
{
    char c = *current_;
    current_ += n;
    column_ += n;
    return c;
}

inline constexpr char Lexer::peek() const noexcept
{
    return *current_;
}

inline constexpr char Lexer::peekNext() const noexcept
{
    return *(current_ + 1);
}

inline bool Lexer::match(char expected) noexcept
{
    if (isAtEnd() or *current_ != expected) return false;
    current_++;
    column_++;
    return true;
}

inline constexpr bool Lexer::isAtEnd() const noexcept
{
    return *current_ == '\0';
}

inline void Lexer::skipWhitespace() noexcept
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

inline Token *Lexer::skipComments()
{
    if (peek() == '/' and peekNext() == '/')
    {
        const auto [startCmt, startLine, startCol] = std::tuple{current_, line_, column_};
        advance(2);

        const char *end = current_;
        while (*end != '\n' and *end != '\0') ++end;

        const size_t length = end - startCmt - (end > startCmt and *(end - 1) == '\r' ? 1 : 0);
        auto *token = makeToken(TokenType::InlineComment, startCmt, length);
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
        const auto [startCmt, startLine, startCol] = std::tuple{current_, line_, column_};
        int depth = 1;
        advance(2);

        const auto matchDelim = [this](char c1, char c2) noexcept { return peek() == c1 and peekNext() == c2; };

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

        const TokenType type = (isAtEnd() and depth > 0) ? TokenType::UnterminatedBlockComment : TokenType::BlockComment;
        auto *token = makeToken(type, startCmt, current_ - startCmt);
        token->line = startLine;
        token->column = startCol;
        return token;
    }

    return nullptr;
}

inline Token *Lexer::makeToken(TokenType type)
{
    return makeToken(type, start_, current_ - start_);
}

inline Token *Lexer::makeToken(TokenType type, const char *lexStart, size_t length)
{
    if (not lexStart) lexStart = start_;
    if (length == 0) length = current_ - start_;
    Token *token = Token::create(arena_, type, lexStart, length, line_, startColumn_);
    start_ = current_;
    return token;
}

inline Token *Lexer::makeNumber()
{
    const char *numStart = start_;
    bool hasDot = false;
    bool hasExp = false;
    bool invalid = false;
    TokenType type = TokenType::Unknown;
    const char *intEnd{};
    const char *fracStart{};
    const char *fracEnd{};

    auto hasLeadingZero = [](const char *start, const char *end) constexpr -> bool
    {
        return end - start > 1 and start[0] == '0';
    };

    auto hasTrailingZero = [](const char *start, const char *end) constexpr -> bool
    {
        return end - start > 1 and *(end - 1) == '0';
    };

    if (*start_ == '0' and isDigit(peek()) and peek() != '.')
    {
        invalid = true;
        type = TokenType::InvalidNumLeadingZeroInInteger;
    }

    while (isDigit(peek()))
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

            if (not isDigit(peek()))
            {
                invalid = true;
                type = TokenType::InvalidNumNoDigitAfterDecimalPoint;
                break;
            }

            fracStart = current_;
            while (isDigit(peek())) advance();
            fracEnd = current_;

            if (hasLeadingZero(numStart, intEnd))
            {
                invalid = true;
                type = TokenType::InvalidNumLeadingZeroInFloat;
            }
            else if (hasTrailingZero(fracStart, fracEnd))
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

            if (not isDigit(peek()))
            {
                invalid = true;
                type = TokenType::InvalidNumNoDigitOrSignAfterExponent;
                break;
            }

            const char *expStart = current_;
            while (isDigit(peek())) advance();

            if (hasLeadingZero(expStart, current_))
            {
                invalid = true;
                type = TokenType::InvalidNumLeadingZeroInFloatExponent;
            }

            if (hasDot and fracStart and fracEnd and hasTrailingZero(fracStart, fracEnd))
            {
                invalid = true;
                type = TokenType::InvalidNumTrailingZeroInFloat;
            }
        }
        else if (isAlpha(c))
        {
            while (isAlnum(peek())) advance();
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

inline Token *Lexer::makeIdentifier()
{
    const char *idStart = start_;

    const char *p = current_;

    while (true)
    {
        unsigned char c = *p;
        if (!isAlnum(c) && c != '_') break;
        ++p;
    }

    size_t length = p - idStart;
    column_ += (p - current_);
    current_ = p;

    TokenType type = (*idStart == '_')
        ? TokenType::InvalidIdStartingWithUnderscore
        : keywords_.lookup(idStart, length);

    return makeToken(type, idStart, length);
}

inline void Lexer::resetColumn() noexcept
{
    column_ = 1;
}

inline Token *Lexer::nextToken()
{
    auto start = enableTiming_ ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    Token *token = nullptr;
    while (true)
    {
        skipWhitespace();
        Token *comment = skipComments();
        if (comment)
        {
            token = comment;
            break;
        }
        start_ = current_;
        if (isAtEnd())
        {
            token = makeToken(TokenType::EndOfFile);
            break;
        }

        startColumn_ = column_;
        char c = advance();
        if (isAlpha(c) or c == '_')
        {
            token = makeIdentifier();
            break;
        }
        if (isDigit(c))
        {
            token = makeNumber();
            break;
        }

        switch (c)
        {
            case '+':
                token = makeToken(TokenType::Plus);
                break;
            case '-':
                token = makeToken(TokenType::Minus);
                break;
            case '*':
                token = makeToken(TokenType::Mult);
                break;
            case '/':
                token = makeToken(TokenType::Div);
                break;
            case '=':
                if (match('='))
                    token = makeToken(TokenType::Eq);
                else
                    token = makeToken(TokenType::Assign);
                break;
            case '<':
                if (match('='))
                    token = makeToken(TokenType::Leq);
                else if (match('>'))
                    token = makeToken(TokenType::NotEq);
                else
                    token = makeToken(TokenType::Lt);
                break;
            case '>':
                if (match('='))
                    token = makeToken(TokenType::Geq);
                else
                    token = makeToken(TokenType::Gt);
                break;
            case ':':
                if (match(':')) token = makeToken(TokenType::ColonColon);
                else token = makeToken(TokenType::Colon);
                break;
            case '(':
                token = makeToken(TokenType::OpenPar);
                break;
            case ')':
                token = makeToken(TokenType::ClosePar);
                break;
            case '{':
                token = makeToken(TokenType::OpenCubr);
                break;
            case '}':
                token = makeToken(TokenType::CloseCubr);
                break;
            case '[':
                token = makeToken(TokenType::OpenSqBr);
                break;
            case ']':
                token = makeToken(TokenType::CloseSqBr);
                break;
            case ';':
                token = makeToken(TokenType::Semi);
                break;
            case ',':
                token = makeToken(TokenType::Comma);
                break;
            case '.':
                token = makeToken(TokenType::Dot);
                break;
            default:
                token = makeToken(TokenType::InvalidChar, current_ - 1, 1);
                break;
        }
        break;
    }

    if (enableTiming_)
    {
        auto end = std::chrono::high_resolution_clock::now();
        accumulatedLexingTime_ += std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);
    }

    return token;
}

Lexer::Iterator::Iterator(Lexer *lexer, Token *token)
    : lexer_(lexer), current_(token)
{
}

Token *Lexer::Iterator::operator*() const
{
    return current_;
}

Token *Lexer::Iterator::operator->() const
{
    return current_;
}

Lexer::Iterator &Lexer::Iterator::operator++()
{
    if (current_ && current_->type != TokenType::EndOfFile)
        current_ = lexer_->nextToken();
    return *this;
}

bool Lexer::Iterator::operator!=(const Iterator &other) const
{
    return current_->type != other.current_->type;
}

Lexer::Iterator Lexer::begin()
{
    return Iterator(this, nextToken());
}

Lexer::Iterator Lexer::end()
{
    return Iterator(this, &endToken_);
}

std::chrono::nanoseconds Lexer::getLexingTime() const
{
    return accumulatedLexingTime_;
}
