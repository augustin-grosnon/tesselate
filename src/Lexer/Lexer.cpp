#include "Lexer/Lexer.hpp"

#include "Lexer/KeywordTable.hpp"
#include "Lexer/Token.hpp"
#include "Memory/Arena.hpp"

#include <cassert>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>

static constexpr auto isAlpha(
    char chr
) noexcept -> bool
{
    return (chr >= 'a' && chr <= 'z') || (chr >= 'A' && chr <= 'Z');
}

static constexpr auto isDigit(
    char chr
) noexcept -> bool
{
    return chr >= '0' && chr <= '9';
}

static constexpr auto isAlnum(
    char chr
) noexcept -> bool
{
    return isAlpha(chr) || isDigit(chr);
}

Lexer::Lexer(
    const char* source, Arena& arena
)
    : start_(source)
    , current_(source)
    , line_(1)
    , column_(1)
    , startColumn_(1)
    , arena_(arena)
    , keywords_()
    , endToken_{.type = TokenType::EndOfFile, .lexeme = std::string_view{}, .line = 0, .column = 0}
{
    assert(source != nullptr && "Lexer source buffer must not be null");
}

inline auto Lexer::advance(
    size_t n
) noexcept -> char
{
    assert(current_ != nullptr && "Lexer current pointer must not be null");
    assert(!isAtEnd() && "Lexer::advance must not be called at end of input");
    const char chr = *current_;
    current_ += n;
    column_ += n;
    return chr;
}

constexpr auto Lexer::peek() const noexcept -> char
{
    return *current_;
}

constexpr auto Lexer::peekNext() const noexcept -> char
{
    return *(current_ + 1);
}

inline auto Lexer::match(
    char expected
) noexcept -> bool
{
    assert(current_ != nullptr && "Lexer current pointer must not be null");
    if (isAtEnd() or *current_ != expected)
    {
        return false;
    }
    current_++;
    column_++;
    return true;
}

constexpr auto Lexer::isAtEnd() const noexcept -> bool
{
    return *current_ == '\0';
}

inline void Lexer::skipWhitespace() noexcept
{
    while (not isAtEnd())
    {
        const char chr = peek();
        switch (chr)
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

inline auto Lexer::skipComments() -> Token*
{
    if (isAtEnd())
    {
        return nullptr;
    }

    if (peek() == '/' and peekNext() == '/')
    {
        const auto [startCmt, startLine, startCol] = std::tuple{current_, line_, column_};
        advance(2);

        const char* end = current_;
        while (*end != '\n' and *end != '\0')
        {
            ++end;
        }

        const size_t length =
            static_cast<size_t>(end - startCmt) - (end > startCmt and *(end - 1) == '\r' ? 1 : 0);

        const std::string commentText(current_, end);
        sourceComments_[startLine] = commentText;

        auto* token = makeToken(TokenType::InlineComment, startCmt, length);
        token->line = startLine;
        token->column = startCol;

        if (*end == '\n')
        {
            current_ = end + 1;
            line_++;
            resetColumn();
        }
        else
        {
            current_ = end;
        }

        return token;
    }

    if (peek() == '/' and peekNext() == '*')
    {
        const auto [startCmt, startLine, startCol] = std::tuple{current_, line_, column_};
        int depth = 1;
        advance(2);
        const char* contentStart = current_;

        const auto matchDelim = [this](char chr1, char chr2) noexcept -> bool {
            return peek() == chr1 and peekNext() == chr2;
        };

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

        const std::string commentText(contentStart, current_ - 2);
        sourceComments_[startLine] = commentText;

        const TokenType type = (isAtEnd() and depth > 0) ? TokenType::UnterminatedBlockComment
                                                         : TokenType::BlockComment;
        auto* token = makeToken(type, startCmt, static_cast<size_t>(current_ - startCmt));
        token->line = startLine;
        token->column = startCol;
        return token;
    }

    return nullptr;
}

inline auto Lexer::makeToken(
    TokenType type
) -> Token*
{
    return makeToken(type, start_, static_cast<size_t>(current_ - start_));
}

inline auto Lexer::makeToken(
    TokenType type, const char* lexStart, size_t length
) -> Token*
{
    if (lexStart == nullptr)
    {
        lexStart = start_;
    }
    if (length == 0)
    {
        length = static_cast<size_t>(current_ - start_);
    }
    Token* token = Token::create(arena_, type, lexStart, length, line_, startColumn_);
    start_ = current_;
    return token;
}

inline auto Lexer::makeNumber() -> Token*
{
    const char* numStart = start_;
    bool hasDot = false;
    bool hasExp = false;
    bool invalid = false;
    TokenType type = TokenType::Unknown;
    const char* intEnd{};
    const char* fracStart{};
    const char* fracEnd{};

    auto hasLeadingZero = [](const char* start, const char* end) constexpr -> bool {
        return end - start > 1 and start[0] == '0';
    };

    auto hasTrailingZero = [](const char* start, const char* end) constexpr -> bool {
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
        const char chr = peek();

        if (chr == '.' and not hasDot)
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
            while (isDigit(peek()))
            {
                advance();
            }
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
        else if ((chr == 'e' or chr == 'E') and not hasExp)
        {
            if (not hasDot)
            {
                invalid = true;
                type = TokenType::InvalidNumExponentRequiresFraction;
            }

            hasExp = true;
            advance();

            if (peek() == '+' or peek() == '-')
            {
                advance();
            }

            if (not isDigit(peek()))
            {
                invalid = true;
                type = TokenType::InvalidNumNoDigitOrSignAfterExponent;
                break;
            }

            const char* expStart = current_;
            while (isDigit(peek()))
            {
                advance();
            }

            if (hasLeadingZero(expStart, current_))
            {
                invalid = true;
                type = TokenType::InvalidNumLeadingZeroInFloatExponent;
            }

            if (hasDot and (fracStart != nullptr) and (fracEnd != nullptr) and
                hasTrailingZero(fracStart, fracEnd))
            {
                invalid = true;
                type = TokenType::InvalidNumTrailingZeroInFloat;
            }
        }
        else if (isAlpha(chr))
        {
            while (isAlnum(peek()))
            {
                advance();
            }
            type = TokenType::InvalidNumAlphabeticCharacterInNumber;
            invalid = true;
            break;
        }
        else
        {
            break;
        }
    }

    auto length = static_cast<size_t>(current_ - numStart);

    if (invalid)
    {
        return makeToken(type, numStart, length);
    }

    type = (hasDot or hasExp) ? TokenType::FloatNum : TokenType::IntNum;
    return makeToken(type, numStart, length);
}

inline auto Lexer::makeIdentifier() -> Token*
{
    const char* idStart = start_;

    const char* ptr = current_;

    while (true)
    {
        const char chr = *ptr;
        if (!isAlnum(chr) && chr != '_')
        {
            break;
        }
        ++ptr;
    }

    auto length = static_cast<size_t>(ptr - idStart);
    column_ += static_cast<size_t>(ptr - current_);
    current_ = ptr;

    const TokenType type = (*idStart == '_')
                               ? TokenType::InvalidIdStartingWithUnderscore
                               : KeywordTable::lookup(std::string_view{idStart, length});

    return makeToken(type, idStart, length);
}

inline void Lexer::resetColumn() noexcept
{
    column_ = 1;
}

auto Lexer::nextToken() -> Token*
{
    assert(current_ != nullptr && "Lexer current pointer must not be null");
    while (true)
    {
        skipWhitespace();
        Token* comment = skipComments();
        if (comment != nullptr) [[unlikely]]
        {
            return comment;
        }
        start_ = current_;
        if (isAtEnd()) [[unlikely]]
        {
            return makeToken(TokenType::EndOfFile);
        }

        startColumn_ = column_;
        const char chr = advance();
        if (isAlpha(chr) or chr == '_') [[likely]]
        {
            return makeIdentifier();
        }
        if (isDigit(chr)) [[likely]]
        {
            return makeNumber();
        }

        switch (chr)
        {
        case '+':
            return makeToken(TokenType::Plus);
        case '-':
            return makeToken(TokenType::Minus);
        case '*':
            return makeToken(TokenType::Mult);
        case '/':
            return makeToken(TokenType::Div);
        case '=':
            if (match('='))
            {
                return makeToken(TokenType::Eq);
            }
            return makeToken(TokenType::Assign);
        case '<':
            if (match('='))
            {
                return makeToken(TokenType::Leq);
            }
            if (match('>'))
            {
                return makeToken(TokenType::NotEq);
            }
            return makeToken(TokenType::Lt);
        case '>':
            if (match('='))
            {
                return makeToken(TokenType::Geq);
            }
            return makeToken(TokenType::Gt);
        case ':':
            if (match(':'))
            {
                return makeToken(TokenType::ColonColon);
            }
            return makeToken(TokenType::Colon);
        case '(':
            return makeToken(TokenType::OpenPar);
        case ')':
            return makeToken(TokenType::ClosePar);
        case '{':
            return makeToken(TokenType::OpenCubr);
        case '}':
            return makeToken(TokenType::CloseCubr);
        case '[':
            return makeToken(TokenType::OpenSqBr);
        case ']':
            return makeToken(TokenType::CloseSqBr);
        case ';':
            return makeToken(TokenType::Semi);
        case ',':
            return makeToken(TokenType::Comma);
        case '.':
            return makeToken(TokenType::Dot);
        default:
            return makeToken(TokenType::InvalidChar, current_ - 1, 1);
        }
    }
}

Lexer::Iterator::Iterator(
    Lexer* lexer, Token* token
)
    : lexer_(lexer)
    , current_(token)
{
}

auto Lexer::Iterator::operator*() const noexcept -> Token*
{
    return current_;
}

auto Lexer::Iterator::operator->() const noexcept -> Token*
{
    return current_;
}

auto Lexer::Iterator::operator++() -> Lexer::Iterator&
{
    assert(current_ != nullptr && "Lexer iterator must always reference a token");
    if ((current_ != nullptr) && current_->type != TokenType::EndOfFile)
    {
        assert(lexer_ != nullptr && "Lexer iterator requires a valid lexer before increment");
        current_ = lexer_->nextToken();
    }
    return *this;
}

auto Lexer::Iterator::operator!=(
    const Iterator& other
) const noexcept -> bool
{
    assert(current_ != nullptr && "Lexer iterator lhs token must not be null");
    assert(other.current_ != nullptr && "Lexer iterator rhs token must not be null");
    return current_->type != other.current_->type;
}

auto Lexer::begin() -> Lexer::Iterator
{
    return {this, nextToken()};
}

auto Lexer::end() noexcept -> Lexer::Iterator
{
    return {this, &endToken_};
}
