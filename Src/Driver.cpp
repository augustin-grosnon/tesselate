#include "Lexer.hpp"
#include "Arena.hpp"
#include "TokenHelpers.hpp"
#include "ErrorDescriptions.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <iostream>
#include <array>
#include <algorithm>
#include <format>
#include <span>
#include <ranges>
#include <chrono>
#include <cstring>

namespace fs = std::filesystem;

static inline void appendInt(std::string &buffer, size_t value)
{
    if (value == 0)
    {
        buffer += '0';
        return;
    }

    size_t temp = value;
    int numDigits = 0;
    while (temp > 0)
    {
        ++numDigits;
        temp /= 10;
    }

    size_t oldSize = buffer.size();
    buffer.resize(oldSize + numDigits);
    char *ptr = &buffer[oldSize + numDigits - 1];

    while (value > 0)
    {
        *ptr-- = '0' + (value % 10);
        value /= 10;
    }
}

template<typename Predicate, typename Func>
void forEachFile(const fs::path &dir, Predicate &&pred, Func &&func)
{
    for (const auto &entry : fs::directory_iterator(dir))
    {
        if (entry.is_regular_file() and pred(entry))
            func(entry.path());
    }
}

static inline std::string escapeString(const char *text, size_t length)
{
    std::string out;
    out.reserve(length * 2);

    for (size_t i = 0; i < length; ++i)
    {
        switch (text[i])
        {
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            default: out += text[i]; break;
        }
    }
    return out;
}

static inline std::string removeCarriageReturns(const char *text, size_t length)
{
    const char *firstCR = static_cast<const char*>(std::memchr(text, '\r', length));
    if (!firstCR)
    {
        return std::string(text, length);
    }

    std::string result;
    result.reserve(length);
    for (size_t i = 0; i < length; ++i)
    {
        if (text[i] != '\r')
            result.push_back(text[i]);
    }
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

__attribute__((always_inline)) static inline constexpr bool needsEscaping(TokenType type)
{
    return type == TokenType::BlockComment or type == TokenType::UnterminatedBlockComment;
}

static void writeErrorToBuffer(std::string &errorsBuffer, const std::string &filePath, const Token *token)
{
    if (not isErrorToken(token->type)) return;

    auto lexeme = removeCarriageReturns(token->lexeme, token->length);
    if (needsEscaping(token->type)) lexeme = escapeString(lexeme.c_str(), lexeme.size());

    errorsBuffer += filePath;
    errorsBuffer += ':';
    appendInt(errorsBuffer, token->line);
    errorsBuffer += ':';
    appendInt(errorsBuffer, token->column);
    errorsBuffer += ": Lexical error: ";
    errorsBuffer += getErrorDescription(token->type);
    errorsBuffer += ": \"";
    errorsBuffer += lexeme;
    errorsBuffer += "\"\n";
}

static void writeTokenToBuffer(std::string &tokensBuffer, const Token *token, size_t &currentLine, bool &firstInLine)
{
    if (token->line != currentLine)
    {
        if (not firstInLine) tokensBuffer += '\n';
        currentLine = token->line;
        firstInLine = true;
    }

    if (not firstInLine) tokensBuffer += ' ';

    tokensBuffer += '[';
    tokensBuffer += tokenTypeToString(token->type);
    tokensBuffer += ", ";

    if (needsEscaping(token->type))
    {
        auto lexeme = removeCarriageReturns(token->lexeme, token->length);
        lexeme = escapeString(lexeme.c_str(), lexeme.size());
        tokensBuffer += lexeme;
    }
    else if (std::memchr(token->lexeme, '\r', token->length))
    {
        tokensBuffer += removeCarriageReturns(token->lexeme, token->length);
    }
    else
    {
        tokensBuffer.append(token->lexeme, token->length);
    }

    tokensBuffer += ", ";
    appendInt(tokensBuffer, token->line);
    tokensBuffer += ':';
    appendInt(tokensBuffer, token->column);
    tokensBuffer += ']';
    firstInLine = false;
}

static void writeFlaciToken(std::string &flaciBuffer, const Token *token, bool &firstInLine)
{
    // if (not isValidTokenForFlaci(token->type)) return; // * we want all tokens including errors
    // flaciBuffer += removeCarriageReturns(token->lexeme, token->length) + "\n";

    if (firstInLine)
        firstInLine = false;
    else
        flaciBuffer += ' ';

    flaciBuffer += tokenTypeToString(token->type);
}

static fs::path getOutputDirectory(const fs::path &filePath, bool hasParent)
{
    return fs::path("Test/Output/Lexer") /
           (hasParent ? filePath.parent_path().filename().string() : "") /
           filePath.stem().string();
}

static std::string readSourceFile(const fs::path &filePath)
{
    if (std::ifstream input{filePath}; input)
        return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    return {};
}

void processFile(const fs::path &filePath, Arena &arena, size_t &totalTokens, bool hasParent = false)
{
    auto source = readSourceFile(filePath);
    if (source.empty()) return;

    auto start = std::chrono::high_resolution_clock::now();
    Lexer lexer(source.c_str(), arena);

    std::string tokensBuffer;
    std::string errorsBuffer;
    std::string flaciBuffer;
    tokensBuffer.reserve(source.size() * 2);
    errorsBuffer.reserve(1024);
    flaciBuffer.reserve(source.size() / 2);

    const std::string filePathStr = filePath.string();
    size_t currentLine{};
    bool firstInLineToken{true};
    bool firstInLineFlaci{true};
    size_t tokenCount{};

    for (Token *token : lexer)
    {
        writeErrorToBuffer(errorsBuffer, filePathStr, token);
        writeTokenToBuffer(tokensBuffer, token, currentLine, firstInLineToken);
        writeFlaciToken(flaciBuffer, token, firstInLineFlaci);
        ++tokenCount;
    }

    tokensBuffer += '\n';

    const fs::path baseDir = getOutputDirectory(filePath, hasParent);
    fs::create_directories(baseDir);
    const auto sourceName = filePath.stem().string();

    std::ofstream(baseDir / (sourceName + ".outlextokens"), std::ios::trunc).write(tokensBuffer.data(), tokensBuffer.size());
    std::ofstream(baseDir / (sourceName + ".outlexerrors"), std::ios::trunc).write(errorsBuffer.data(), errorsBuffer.size());
    std::ofstream(baseDir / (sourceName + ".outlextokensflaci"), std::ios::trunc).write(flaciBuffer.data(), flaciBuffer.size());

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    totalTokens += tokenCount;
    std::cout.width(8);
    std::cout << std::right << tokenCount << " tokens in ";
    std::cout.width(7);
    std::cout.precision(2);
    std::cout << std::fixed << std::right << (duration.count() / 1000.0) << " ms: " << filePath.string() << '\n';
}

int main(int argc, char *argv[])
{
    Arena arena;
    size_t totalTokens{};
    auto start = std::chrono::high_resolution_clock::now();

    if (argc > 1)
    {
        fs::path inputFile(argv[1]);

        if (!fs::exists(inputFile))
        {
            std::cerr << "Error: File '" << inputFile << "' does not exist\n";
            return 1;
        }

        if (!fs::is_regular_file(inputFile))
        {
            std::cerr << "Error: '" << inputFile << "' is not a regular file\n";
            return 1;
        }

        processFile(inputFile, arena, totalTokens);
    }
    else
    {
        const fs::path testDir = "Test/Src";
        auto isSrcFile = [](const auto &entry) { return entry.path().extension() == ".src"; };

        forEachFile(testDir, isSrcFile, [&](const auto &path) { processFile(path, arena, totalTokens); });

        for (const auto &entry : fs::directory_iterator(testDir))
        {
            if (entry.is_directory())
                forEachFile(entry.path(), isSrcFile, [&](const auto &path) { processFile(path, arena, totalTokens, true); });
        }
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << "\nTotal: " << totalTokens << " tokens in ";
    std::cout.precision(2);
    std::cout << std::fixed << (duration.count() / 1000.0) << " seconds\n";

    return 0;
}
