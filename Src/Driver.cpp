#include "Lexer.hpp"
#include "Arena.hpp"
#include "TokenHelpers.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <iostream>
#include <array>
#include <algorithm>

namespace fs = std::filesystem;

struct ErrorDescriptionEntry
{
    TokenType type;
    const char *description;
};

static constexpr std::array ERROR_DESCRIPTIONS
{
    ErrorDescriptionEntry{TokenType::InvalidChar, "Invalid character"},
    ErrorDescriptionEntry{TokenType::InvalidNumLeadingZeroInInteger, "Invalid number (leading zero in integer)"},
    ErrorDescriptionEntry{TokenType::InvalidNumLeadingZeroInFloat, "Invalid number (leading zero in float)"},
    ErrorDescriptionEntry{TokenType::InvalidNumTrailingZeroInFloat, "Invalid number (trailing zero in float)"},
    ErrorDescriptionEntry{TokenType::InvalidNumLeadingZeroInFloatExponent, "Invalid number (leading zero in float exponent)"},
    ErrorDescriptionEntry{TokenType::InvalidNumNoDigitAfterDecimalPoint, "Invalid number (no digit after decimal point)"},
    ErrorDescriptionEntry{TokenType::InvalidNumNoDigitOrSignAfterExponent, "Invalid number (no digit or sign after exponent)"},
    ErrorDescriptionEntry{TokenType::InvalidNumExponentRequiresFraction, "Invalid number (exponent requires fraction)"},
    ErrorDescriptionEntry{TokenType::InvalidNumAlphabeticCharacterInNumber, "Invalid number (alphabetic character in number)"},
    ErrorDescriptionEntry{TokenType::InvalidIdStartingWithUnderscore, "Invalid identifier (starting with '_')"},
    ErrorDescriptionEntry{TokenType::UnterminatedBlockComment, "Unterminated block comment"}
};

static constexpr bool isErrorToken(TokenType type)
{
    return std::ranges::any_of(ERROR_DESCRIPTIONS, [type](const auto& e) { return e.type == type; });
}

static const char* getErrorDescription(TokenType type)
{
    auto it = std::ranges::find_if(ERROR_DESCRIPTIONS, [type](const auto& e) { return e.type == type; });
    return (it != ERROR_DESCRIPTIONS.end()) ? it->description : "Unknown error";
}

static std::string escapeString(const char *text, size_t length)
{
    std::string out;
    out.reserve(length * 2);

    constexpr std::array<std::pair<char, const char*>, 5> escapes{{
        {'\n', "\\n"}, {'\r', "\\r"}, {'\t', "\\t"}, {'\\', "\\\\"}, {'"', "\\\""}
    }};

    for (size_t i{}; i < length; ++i)
    {
        if (auto it = std::ranges::find_if(escapes, [c = text[i]](auto p) { return p.first == c; });
            it != escapes.end())
            out += it->second;
        else
            out += text[i];
    }
    return out;
}

static std::string removeCarriageReturns(const char *text, size_t length)
{
    std::string result;
    result.reserve(length);
    std::ranges::copy_if(text, text + length, std::back_inserter(result), [](char c) { return c != '\r'; });
    return result;
}

static constexpr bool isValidTokenForFlaci(TokenType type)
{
    return not isErrorToken(type) and
           type != TokenType::InlineComment and
           type != TokenType::BlockComment and
           type != TokenType::EndOfFile and
           type != TokenType::Unknown;
}

static constexpr bool needsEscaping(TokenType type)
{
    return type == TokenType::BlockComment or type == TokenType::UnterminatedBlockComment;
}

static void writeErrorToFile(std::ofstream &errorsOut, const fs::path &filePath, const Token *token)
{
    if (not isErrorToken(token->type)) return;

    auto lexeme = removeCarriageReturns(token->lexeme, token->length);
    if (needsEscaping(token->type)) lexeme = escapeString(lexeme.c_str(), lexeme.size());

    errorsOut << filePath.string() << ":" << token->line << ":" << token->column << ": "
              << "Lexical error: " << getErrorDescription(token->type) << ": \""
              << lexeme << "\"\n";
}

static std::string formatTokenOutput(const Token *token)
{
    auto lexeme = removeCarriageReturns(token->lexeme, token->length);
    if (needsEscaping(token->type)) lexeme = escapeString(lexeme.c_str(), lexeme.size());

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
    flaciOut << removeCarriageReturns(token->lexeme, token->length) << "\n";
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
