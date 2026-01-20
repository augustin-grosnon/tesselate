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

namespace fs = std::filesystem;

template<typename Predicate, typename Func>
void forEachFile(const fs::path &dir, Predicate &&pred, Func &&func)
{
    for (const auto &entry : fs::directory_iterator(dir))
    {
        if (entry.is_regular_file() and pred(entry))
            func(entry.path());
    }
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

    errorsOut << std::format("{}:{}:{}: Lexical error: {}: \"{}\"\n",
        filePath.string(), token->line, token->column, getErrorDescription(token->type), lexeme);
}

static std::string formatTokenOutput(const Token *token)
{
    auto lexeme = removeCarriageReturns(token->lexeme, token->length);
    if (needsEscaping(token->type)) lexeme = escapeString(lexeme.c_str(), lexeme.size());

    return std::format("[{}, {}, {}:{}]",
        tokenTypeToString(token->type), lexeme, token->line, token->column);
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

void processFile(const fs::path &filePath, Arena &arena, bool hasParent = false)
{
    auto source = readSourceFile(filePath);
    if (source.empty()) return;

    Lexer lexer(source.c_str(), arena);

    const fs::path baseDir = getOutputDirectory(filePath, hasParent);
    fs::create_directories(baseDir);

    const auto sourceName = filePath.stem().string();
    std::ofstream tokensOut(baseDir / (sourceName + ".outlextokens"), std::ios::trunc);
    std::ofstream errorsOut(baseDir / (sourceName + ".outlexerrors"), std::ios::trunc);
    std::ofstream flaciOut(baseDir / (sourceName + ".outlextokensflaci"), std::ios::trunc);

    size_t currentLine{};
    bool firstInLine{true};

    for (Token *token = lexer.nextToken(); token->type != TokenType::EndOfFile; token = lexer.nextToken())
    {
        writeErrorToFile(errorsOut, filePath, token);
        writeTokenToFile(tokensOut, token, currentLine, firstInLine);
        writeFlaciToken(flaciOut, token);
    }

    tokensOut << "\n";
}

int main()
{
    Arena arena;
    const fs::path testDir = "Test/Src";

    auto isSrcFile = [](const auto &entry) { return entry.path().extension() == ".src"; };

    forEachFile(testDir, isSrcFile, [&](const auto &path) { processFile(path, arena); });

    for (const auto &entry : fs::directory_iterator(testDir))
    {
        if (entry.is_directory())
            forEachFile(entry.path(), isSrcFile, [&](const auto &path) { processFile(path, arena, true); });
    }

    return 0;
}
