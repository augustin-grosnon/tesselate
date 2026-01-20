#include "Lexer.hpp"
#include "Arena.hpp"
#include "TokenHelpers.hpp"
#include <filesystem>
#include <fstream>
#include <string>

#include <iostream>

namespace fs = std::filesystem;

static std::string escapeString(const char *text, size_t length)
{
    std::string out;
    for (size_t i = 0; i < length; ++i)
    {
        switch (text[i])
        {
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '"':
                out += "\\\"";
                break;
            default:
                out += text[i];
                break;
        }
    }
    return out;
}

static bool isValidTokenForFlaci(TokenType type)
{
    switch (type)
    {
        case TokenType::InlineComment:
        case TokenType::BlockComment:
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
        case TokenType::EndOfFile:
        case TokenType::Unknown:
            return false;
        default:
            return true;
    }
}

void processFile(const fs::path &filePath, Arena &arena, bool hasParent = false)
{
    std::ifstream input(filePath);
    if (not input) return;

    std::string source((std::istreambuf_iterator<char>(input)),
                        std::istreambuf_iterator<char>());

    Lexer lexer(source.c_str(), arena);

    std::string sourceName = filePath.stem().string();
    std::string parentDirName = hasParent ? filePath.parent_path().filename().string() : "";

    fs::path baseDir = fs::path("Test/Output/Lexer") / parentDirName / sourceName;
    fs::create_directories(baseDir);

    fs::path tokensFile = baseDir / (sourceName + ".outlextokens");
    fs::path errorsFile = baseDir / (sourceName + ".outlexerrors");
    fs::path flaciFile = baseDir / (sourceName + ".outlextokensflaci");

    std::ofstream tokensOut(tokensFile, std::ios::trunc);
    std::ofstream errorsOut(errorsFile, std::ios::trunc);
    std::ofstream flaciOut(flaciFile, std::ios::trunc);

    size_t currentLine = 0;
    bool firstInLine = true;

    while (true)
    {
        Token *token = lexer.nextToken();
        if (token->type == TokenType::EndOfFile) break;

        // TODO: cleanup error output handling
        if (token->type == TokenType::InvalidChar)
            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Invalid character: \""
                      << std::string(token->lexeme, token->length) << "\"\n";
        else if (token->type == TokenType::InvalidNumLeadingZeroInInteger)
            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Invalid number (leading zero in integer): \""
                      << std::string(token->lexeme, token->length) << "\"\n";
        else if (token->type == TokenType::InvalidNumLeadingZeroInFloat)
            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Invalid number (leading zero in float): \""
                      << std::string(token->lexeme, token->length) << "\"\n";
        else if (token->type == TokenType::InvalidNumTrailingZeroInFloat)
            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Invalid number (trailing zero in float): \""
                      << std::string(token->lexeme, token->length) << "\"\n";
        else if (token->type == TokenType::InvalidNumLeadingZeroInFloatExponent)
            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Invalid number (leading zero in float exponent): \""
                      << std::string(token->lexeme, token->length) << "\"\n";
        else if (token->type == TokenType::InvalidNumNoDigitAfterDecimalPoint)
            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Invalid number (no digit after decimal point): \""
                      << std::string(token->lexeme, token->length) << "\"\n";
        else if (token->type == TokenType::InvalidNumNoDigitOrSignAfterExponent)
            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Invalid number (no digit or sign after exponent): \""
                      << std::string(token->lexeme, token->length) << "\"\n";
        else if (token->type == TokenType::InvalidNumExponentRequiresFraction)
            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Invalid number (exponent requires fraction): \""
                      << std::string(token->lexeme, token->length) << "\"\n";
        else if (token->type == TokenType::InvalidNumAlphabeticCharacterInNumber)
            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Invalid number (alphabetic character in number): \""
                      << std::string(token->lexeme, token->length) << "\"\n";
        else if (token->type == TokenType::InvalidIdStartingWithUnderscore)
            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Invalid identifier (starting with '_'): \""
                      << std::string(token->lexeme, token->length) << "\"\n";
        else if (token->type == TokenType::UnterminatedBlockComment)
        {
            std::string lex;
            lex.reserve(token->length);
            for (size_t i = 0; i < token->length; ++i)
            {
                if (token->lexeme[i] != '\r')
                    lex += token->lexeme[i];
            }

            lex = escapeString(lex.c_str(), lex.size());

            errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
                      << "Lexical error: Unterminated block comment: \""
                      << lex << "\"\n";
        }

        if (token->line != currentLine)
        {
            if (not firstInLine) tokensOut << "\n";
            currentLine = token->line;
            firstInLine = true;
        }

        if (not firstInLine) tokensOut << " ";

        std::string lex;
        lex.reserve(token->length);
        for (size_t i = 0; i < token->length; ++i)
        {
            if (token->lexeme[i] != '\r')
                lex += token->lexeme[i];
        }

        if (token->type == TokenType::BlockComment || token->type == TokenType::UnterminatedBlockComment)
            lex = escapeString(lex.c_str(), lex.size());

        std::string tokenOutput = "[" + tokenTypeToString(token->type) + ", " + lex + ", " + std::to_string(token->line) + ":" + std::to_string(token->column) + "]";

        tokensOut << tokenOutput;

        if (isValidTokenForFlaci(token->type))
        {
            flaciOut << lex << "\n";
        }

        firstInLine = false;
    }

    tokensOut << "\n";
}

int main()
{
    Arena arena;
    fs::path testDir = "Test/Src";

    for (const auto &entry : fs::directory_iterator(testDir))
    {
        if (entry.is_regular_file() and entry.path().extension() == ".src")
        {
            processFile(entry.path(), arena);
        }
        else if (entry.is_directory())
        {
            for (const auto &subEntry : fs::directory_iterator(entry.path()))
            {
                if (subEntry.is_regular_file() and subEntry.path().extension() == ".src")
                {
                    processFile(subEntry.path(), arena, true);
                }
            }
        }
    }

    return 0;
}
