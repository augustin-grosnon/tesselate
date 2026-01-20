#include "Lexer.hpp"
#include "Arena.hpp"
#include "TokenHelpers.hpp"
#include <iostream>
#include <fstream>
#include <string>
#include <sstream>

static void escapeJsonString(std::ostream &out, const char *text, size_t length)
{
    for (size_t i = 0; i < length; ++i)
    {
        char c = text[i];
        switch (c)
        {
            case '"':
                out << "\\\"";
                break;
            case '\\':
                out << "\\\\";
                break;
            case '\b':
                out << "\\b";
                break;
            case '\f':
                out << "\\f";
                break;
            case '\n':
                out << "\\n";
                break;
            case '\r':
                out << "\\r";
                break;
            case '\t':
                out << "\\t";
                break;
            default:
                if (static_cast<unsigned char>(c) < 0x20)
                {
                    out << "\\u00" << "0123456789abcdef"[c >> 4] << "0123456789abcdef"[c & 0x0F];
                }
                else
                {
                    out << c;
                }
                break;
        }
    }
}

static std::string escapeJsonString(const std::string &text)
{
    std::ostringstream out;
    escapeJsonString(out, text.c_str(), text.size());
    return out.str();
}

static bool isErrorToken(TokenType type)
{
    switch (type)
    {
        case TokenType::InvalidChar:
        case TokenType::InvalidNumLeadingZeroInInteger:
        case TokenType::InvalidNumLeadingZeroInFloat:
        case TokenType::InvalidNumTrailingZeroInFloat:
        case TokenType::InvalidNumLeadingZeroInFloatExponent:
        case TokenType::InvalidNumNoDigitAfterDecimalPoint:
        case TokenType::InvalidNumNoDigitOrSignAfterExponent:
        case TokenType::InvalidNumExponentRequiresFraction:
        case TokenType::InvalidNumAlphabeticCharacterInNumber:
        case TokenType::InvalidIdStartingWithUnderscore:
        case TokenType::UnterminatedBlockComment:
            return true;
        default:
            return false;
    }
}

static const struct ErrorDescriptionEntry
{
    TokenType type;
    const char *description;
} ERROR_DESCRIPTIONS[] =
{
    {TokenType::InvalidChar, "Invalid character"},
    {TokenType::InvalidNumLeadingZeroInInteger, "Invalid number (leading zero in integer)"},
    {TokenType::InvalidNumLeadingZeroInFloat, "Invalid number (leading zero in float)"},
    {TokenType::InvalidNumTrailingZeroInFloat, "Invalid number (trailing zero in float)"},
    {TokenType::InvalidNumLeadingZeroInFloatExponent, "Invalid number (leading zero in float exponent)"},
    {TokenType::InvalidNumNoDigitAfterDecimalPoint, "Invalid number (no digit after decimal point)"},
    {TokenType::InvalidNumNoDigitOrSignAfterExponent, "Invalid number (no digit or sign after exponent)"},
    {TokenType::InvalidNumExponentRequiresFraction, "Invalid number (exponent requires fraction)"},
    {TokenType::InvalidNumAlphabeticCharacterInNumber, "Invalid number (alphabetic character in number)"},
    {TokenType::InvalidIdStartingWithUnderscore, "Invalid identifier (starting with '_')"},
    {TokenType::UnterminatedBlockComment, "Unterminated block comment"}
};

static std::string getErrorDescription(TokenType type)
{
    for (const auto& entry : ERROR_DESCRIPTIONS)
    {
        if (entry.type == type)
            return entry.description;
    }
    return "Unknown error";
}

static std::string formatErrorMessage(const Token *token)
{
    std::string lexeme(token->lexeme, token->length);
    std::string description = getErrorDescription(token->type);

    if (token->type == TokenType::InvalidChar and token->lexeme[0] == '\\')
    {
        return "Invalid identifier: \\\"" + escapeJsonString(lexeme) + "\\\"";
    }

    if (token->type == TokenType::UnterminatedBlockComment)
    {
        return description;
    }

    return description + ": \\\"" + escapeJsonString(lexeme) + "\\\"";
}

static void outputTokensArray(std::ostream &out, Lexer &lexer)
{
    bool first = true;

    while (true)
    {
        Token *token = lexer.nextToken();
        if (token->type == TokenType::EndOfFile) break;

        if (not first) out << ",";
        first = false;

        out << "{"
            << "\"type\":\"" << tokenTypeToString(token->type) << "\","
            << "\"lexeme\":\"";

        escapeJsonString(out, token->lexeme, token->length);

        out << "\","
            << "\"line\":" << token->line << ","
            << "\"column\":" << token->column << ","
            << "\"length\":" << token->length
            << "}";
    }
}

static void outputErrorsArray(std::ostream &out, Lexer &lexer)
{
    bool first = true;

    while (true)
    {
        Token *token = lexer.nextToken();
        if (token->type == TokenType::EndOfFile) break;

        if (not isErrorToken(token->type)) continue;

        if (not first) out << ",";
        first = false;

        out << "{"
            << "\"message\":\"" << formatErrorMessage(token) << "\","
            << "\"line\":" << token->line << ","
            << "\"column\":" << token->column << ","
            << "\"length\":" << token->length
            << "}";
    }
}

static void outputJSON(const std::string &source)
{
    Arena arena;

    std::cout << "{\"tokens\":[";

    Lexer tokenLexer(source.c_str(), arena);
    outputTokensArray(std::cout, tokenLexer);

    std::cout << "],\"errors\":[";

    Lexer errorLexer(source.c_str(), arena);
    outputErrorsArray(std::cout, errorLexer);

    std::cout << "]}" << std::endl;
}

int main(int argc, char **argv)
{
    if (argc != 2)
    {
        std::cerr << "{\"error\":\"Usage: " << argv[0] << " <file.src>\"}" << std::endl;
        return 1;
    }

    std::ifstream input(argv[1]);
    if (!input)
    {
        std::cerr << "{\"error\":\"Cannot open file: " << argv[1] << "\"}" << std::endl;
        return 1;
    }

    std::string source((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());

    outputJSON(source);
    return 0;
}
