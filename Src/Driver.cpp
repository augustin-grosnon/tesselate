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

template<size_t N>
static std::string transformString(std::span<const char> text, const std::array<std::pair<char, const char*>, N> &mappings)
{
    std::string out;
    out.reserve(text.size() * 2);

    for (const char c : text)
    {
        if (auto it = std::ranges::find_if(mappings, [c](const auto& p) { return p.first == c; });
            it != mappings.end())
            out += it->second;
        else
            out += c;
    }
    return out;
}

static std::string escapeString(const char *text, size_t length)
{
    constexpr std::array<std::pair<char, const char*>, 5> escapes{{
        {'\n', "\\n"}, {'\r', "\\r"}, {'\t', "\\t"}, {'\\', "\\\\"}, {'"', "\\\""}
    }};
    return transformString(std::span{text, length}, escapes);
}

static std::string removeCarriageReturns(const char *text, size_t length)
{
    std::string result;
    result.reserve(length);
    auto view = std::span{text, length} | std::views::filter([](char c) { return c != '\r'; });
    std::ranges::copy(view, std::back_inserter(result));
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

static void writeFlaciToken(std::ofstream &flaciOut, const Token *token, bool &firstInLine)
{
    // if (not isValidTokenForFlaci(token->type)) return; // * we want all tokens including errors
    // flaciOut << removeCarriageReturns(token->lexeme, token->length) << "\n";

    if (firstInLine)
        firstInLine = false;
    else
        flaciOut << " ";

    flaciOut << tokenTypeToString(token->type);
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

    const fs::path baseDir = getOutputDirectory(filePath, hasParent);
    fs::create_directories(baseDir);

    const auto sourceName = filePath.stem().string();
    std::ofstream tokensOut(baseDir / (sourceName + ".outlextokens"), std::ios::trunc);
    std::ofstream errorsOut(baseDir / (sourceName + ".outlexerrors"), std::ios::trunc);
    std::ofstream flaciOut(baseDir / (sourceName + ".outlextokensflaci"), std::ios::trunc);

    size_t currentLine{};
    bool firstInLineToken{true};
    bool firstInLineFlaci{true};
    size_t tokenCount{};

    for (Token *token : lexer)
    {
        writeErrorToFile(errorsOut, filePath, token);
        writeTokenToFile(tokensOut, token, currentLine, firstInLineToken);
        writeFlaciToken(flaciOut, token, firstInLineFlaci);
        ++tokenCount;
    }

    tokensOut << "\n";

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    totalTokens += tokenCount;
    std::cout << std::format("{:>8} tokens in {:>7.2f} ms: {}\n",
        tokenCount, duration.count() / 1000.0, filePath.string());
}

int main()
{
    Arena arena;
    const fs::path testDir = "Test/Src";
    size_t totalTokens{};

    auto start = std::chrono::high_resolution_clock::now();
    auto isSrcFile = [](const auto &entry) { return entry.path().extension() == ".src"; };

    forEachFile(testDir, isSrcFile, [&](const auto &path) { processFile(path, arena, totalTokens); });

    for (const auto &entry : fs::directory_iterator(testDir))
    {
        if (entry.is_directory())
            forEachFile(entry.path(), isSrcFile, [&](const auto &path) { processFile(path, arena, totalTokens, true); });
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << std::format("\nTotal: {} tokens in {:.2f} seconds\n",
        totalTokens, duration.count() / 1000.0);

    return 0;
}
