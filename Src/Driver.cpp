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
    out.reserve(length * 2);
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

static std::string removeCarriageReturns(const char *text, size_t length)
{
    std::string result;
    result.reserve(length);
    for (size_t i = 0; i < length; ++i)
    {
        if (text[i] != '\r')
        {
            result += text[i];
        }
    }
    return result;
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

static bool isValidTokenForFlaci(TokenType type)
{
    if (isErrorToken(type)) return false;

    switch (type)
    {
        case TokenType::InlineComment:
        case TokenType::BlockComment:
        case TokenType::EndOfFile:
        case TokenType::Unknown:
            return false;
        default:
            return true;
    }
}

static bool needsEscaping(TokenType type)
{
    return type == TokenType::BlockComment or type == TokenType::UnterminatedBlockComment;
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

static void writeErrorToFile(std::ofstream &errorsOut, const fs::path &filePath, const Token *token)
{
    if (not isErrorToken(token->type)) return;

    std::string lexeme = removeCarriageReturns(token->lexeme, token->length);

    if (needsEscaping(token->type))
    {
        lexeme = escapeString(lexeme.c_str(), lexeme.size());
    }

    errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
              << "Lexical error: " << getErrorDescription(token->type) << ": \""
              << lexeme << "\"\n";
}

static std::string formatTokenOutput(const Token *token)
{
    std::string lexeme = removeCarriageReturns(token->lexeme, token->length);

    if (needsEscaping(token->type))
    {
        lexeme = escapeString(lexeme.c_str(), lexeme.size());
    }

    return "[" + tokenTypeToString(token->type) + ", " + lexeme + ", "
            + std::to_string(token->line) + ":" + std::to_string(token->column) + "]";
}

static void writeTokenToFile(std::ofstream &tokensOut, const Token *token, size_t &currentLine, bool &firstInLine)
{
    if (token->line != currentLine)
    {
        if (not firstInLine) tokensOut << "\n";
        currentLine = token->line;
        firstInLine = true;
    }

    if (not firstInLine) tokensOut << " ";

    tokensOut << formatTokenOutput(token);
    firstInLine = false;
}

static void writeFlaciToken(std::ofstream &flaciOut, const Token *token)
{
    if (not isValidTokenForFlaci(token->type)) return;

    std::string lexeme = removeCarriageReturns(token->lexeme, token->length);
    flaciOut << lexeme << "\n";
}

static fs::path getOutputDirectory(const fs::path &filePath, bool hasParent)
{
    std::string sourceName = filePath.stem().string();
    std::string parentDirName = hasParent ? filePath.parent_path().filename().string() : "";
    return fs::path("Test/Output/Lexer") / parentDirName / sourceName;
}

static std::string readSourceFile(const fs::path &filePath)
{
    std::ifstream input(filePath);
    if (not input) return "";
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

void processFile(const fs::path &filePath, Arena &arena, bool hasParent = false)
{
    std::string source = readSourceFile(filePath);
    if (source.empty()) return;

    Lexer lexer(source.c_str(), arena);

    fs::path baseDir = getOutputDirectory(filePath, hasParent);
    fs::create_directories(baseDir);

    std::string sourceName = filePath.stem().string();
    std::ofstream tokensOut(baseDir / (sourceName + ".outlextokens"), std::ios::trunc);
    std::ofstream errorsOut(baseDir / (sourceName + ".outlexerrors"), std::ios::trunc);
    std::ofstream flaciOut(baseDir / (sourceName + ".outlextokensflaci"), std::ios::trunc);

    size_t currentLine = 0;
    bool firstInLine = true;

    while (true)
    {
        Token *token = lexer.nextToken();
        if (token->type == TokenType::EndOfFile) break;

        writeErrorToFile(errorsOut, filePath, token);
        writeTokenToFile(tokensOut, token, currentLine, firstInLine);
        writeFlaciToken(flaciOut, token);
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
