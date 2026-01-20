#include "Lexer.hpp"
#include "Arena.hpp"
#include "TokenHelpers.hpp"
#include <iostream>
#include <fstream>
#include <string>
#include <utility>

static void outputJSON(const std::string &source)
{
    Arena arena;
    Lexer lexer(source.c_str(), arena);

    std::cout << "{\"tokens\":[";

    bool first = true;
    while (true)
    {
        Token *token = lexer.nextToken();
        if (token->type == TokenType::EndOfFile) break;

        if (!first) std::cout << ",";
        first = false;

        std::cout << "{";
        std::cout << "\"type\":\"" << tokenTypeToString(token->type) << "\",";
        std::cout << "\"lexeme\":\"";

        for (size_t i = 0; i < token->length; ++i)
        {
            char c = token->lexeme[i];
            switch (c)
            {
                case '"': std::cout << "\\\""; break;
                case '\\': std::cout << "\\\\"; break;
                case '\n': std::cout << "\\n"; break;
                case '\r': std::cout << "\\r"; break;
                case '\t': std::cout << "\\t"; break;
                default: std::cout << c; break;
            }
        }

        std::cout << "\",";
        std::cout << "\"line\":" << token->line << ",";
        std::cout << "\"column\":" << token->column << ",";
        std::cout << "\"length\":" << token->length;
        std::cout << "}";
    }

    std::cout << "],\"errors\":[";

    Lexer errorLexer(source.c_str(), arena);
    first = true;

    while (true)
    {
        Token *token = errorLexer.nextToken();
        if (token->type == TokenType::EndOfFile) break;

        // TODO: handle error printing in a cleaner way
        std::string errorMsg{};
        // TODO: handle string cleanup to make sure we avoid breaking chars like `'` or `"`, among others
        switch (token->type)
        {
            case TokenType::InvalidChar:
                if (token->lexeme[0] == '\\')
                {
                    errorMsg = "Invalid identifier: \\\"\\" + std::string(token->lexeme, token->length) + "\\\"";
                }
                else
                {
                    errorMsg = "Invalid character: \\\"" + std::string(token->lexeme, token->length) + "\\\"";
                }
                break;
            case TokenType::InvalidNumLeadingZeroInInteger:
                errorMsg = "Invalid number (leading zero in integer): \\\"" + std::string(token->lexeme, token->length) + "\\\"";
                break;
            case TokenType::InvalidNumLeadingZeroInFloat:
                errorMsg = "Invalid number (leading zero in float): \\\"" + std::string(token->lexeme, token->length) + "\\\"";
                break;
            case TokenType::InvalidNumTrailingZeroInFloat:
                errorMsg = "Invalid number (trailing zero in float): \\\"" + std::string(token->lexeme, token->length) + "\\\"";
                break;
            case TokenType::InvalidNumLeadingZeroInFloatExponent:
                errorMsg = "Invalid number (leading zero in float exponent): \\\"" + std::string(token->lexeme, token->length) + "\\\"";
                break;
            case TokenType::InvalidNumNoDigitAfterDecimalPoint:
                errorMsg = "Invalid number (no digit after decimal point): \\\"" + std::string(token->lexeme, token->length) + "\\\"";
                break;
            case TokenType::InvalidNumNoDigitOrSignAfterExponent:
                errorMsg = "Invalid number (no digit or sign after exponent): \\\"" + std::string(token->lexeme, token->length) + "\\\"";
                break;
            case TokenType::InvalidNumExponentRequiresFraction:
                errorMsg = "Invalid number (exponent requires fraction): \\\"" + std::string(token->lexeme, token->length) + "\\\"";
                break;
            case TokenType::InvalidNumAlphabeticCharacterInNumber:
                errorMsg = "Invalid number (alphabetic character in number): \\\"" + std::string(token->lexeme, token->length) + "\\\"";
                break;
            case TokenType::InvalidIdStartingWithUnderscore:
                errorMsg = "Invalid identifier (starting with '_'): \\\"" + std::string(token->lexeme, token->length) + "\\\"";
                break;
            case TokenType::UnterminatedBlockComment:
                errorMsg = "Unterminated block comment";
                break;
            default:
                continue;
        }

        if (!first) std::cout << ",";
        first = false;

        std::cout << "{";
        std::cout << "\"message\":\"" << errorMsg << "\",";
        std::cout << "\"line\":" << token->line << ",";
        std::cout << "\"column\":" << token->column << ",";
        std::cout << "\"length\":" << token->length;
        std::cout << "}";
    }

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
