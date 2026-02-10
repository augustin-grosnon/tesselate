#include "Lexer.hpp"
#include "Parser.hpp"
#include "Arena.hpp"
#include "TokenHelpers.hpp"
#include "FileIO.hpp"
#include "TokenWriter.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <iostream>
#include <chrono>
#include <algorithm>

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

static fs::path getLexerOutputDirectory(const fs::path &filePath, bool hasParent)
{
    return fs::path("Test/Output/Lexer") /
           (hasParent ? filePath.parent_path().filename().string() : "") /
           filePath.stem().string();
}

static fs::path getParserOutputDirectory(const fs::path &filePath)
{
    fs::path outputDir = "Test/Output/Parser";
    fs::path relativePath = fs::relative(filePath.parent_path(), "Test/Src");
    return outputDir / relativePath / filePath.stem();
}

void processFileLexerMode(const fs::path &filePath, Arena &arena, size_t &totalTokens, bool hasParent = false, bool enableTiming = true)
{
    auto totalStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    auto source = mmapSourceFile(filePath);
    if (!source) return;

    Lexer lexer(source.getData(), arena);

    const fs::path baseDir = getLexerOutputDirectory(filePath, hasParent);
    fs::create_directories(baseDir);
    const auto sourceName = filePath.stem().string();

    FileWriter tokensOut(baseDir / (sourceName + ".outlextokens"));
    FileWriter errorsOut(baseDir / (sourceName + ".outlexerrors"));
    FileWriter flaciOut(baseDir / (sourceName + ".outlextokensflaci"));

    if (!tokensOut || !errorsOut || !flaciOut) return;

    const std::string filePathStr = filePath.string();
    size_t currentLine{};
    bool firstInLineToken{true};
    bool firstInLineFlaci{true};
    size_t tokenCount{};

    for (Token *token : lexer)
    {
        writeToken(tokensOut, flaciOut, errorsOut, token, filePathStr, currentLine, firstInLineToken, firstInLineFlaci);
        ++tokenCount;
    }

    flaciOut.append(" eof", 4);

    tokensOut.append('\n');

    totalTokens += tokenCount;

    if (enableTiming)
    {
        auto totalEnd = std::chrono::high_resolution_clock::now();
        auto totalDuration = std::chrono::duration_cast<std::chrono::microseconds>(totalEnd - totalStart);

        std::cout.width(8);
        std::cout << std::right << tokenCount << " tokens in ";
        std::cout.width(7);
        std::cout.precision(3);
        std::cout << std::fixed << std::right << (totalDuration.count() / 1000.0) << " ms";

        Lexer timingLexer(source.getData(), arena);
        auto timingStart = std::chrono::high_resolution_clock::now();
        size_t count = 0;
        for (auto _ : timingLexer)
        {
            ++count;
        }
        auto timingEnd = std::chrono::high_resolution_clock::now();
        auto pureLexingDuration = std::chrono::duration_cast<std::chrono::microseconds>(timingEnd - timingStart);

        std::cout << " (lexing: ";
        std::cout.width(7);
        std::cout << std::fixed << std::right << (pureLexingDuration.count() / 1000.0) << " ms)";
        std::cout << ": " << filePath.string() << '\n';
    }
}

void processFileParserMode(const fs::path &filePath, Arena &arena)
{
    std::ifstream input(filePath);
    if (not input)
    {
        std::cerr << "Error: Could not open file: " << filePath << '\n';
        return;
    }

    std::cout << "Processing: " << filePath << '\n';

    std::string source((std::istreambuf_iterator<char>(input)),
                        std::istreambuf_iterator<char>());

    Lexer lexer(source.c_str(), arena);

    fs::path outDir = getParserOutputDirectory(filePath);
    fs::create_directories(outDir.parent_path());

    Parser parser(lexer, outDir.string());
    parser.Parse();

    std::cout << "Output written to: " << outDir.string() << ".outderivation and .outsyntaxerrors\n\n";
}

// TODO: keep track of directories to properly put the file in the output directory, and also to create the output directories if they don't exist
void processDirectoryLexerMode(const fs::path &dirPath, Arena &arena, size_t &totalTokens, bool enableTiming)
{
    for (const auto &entry : fs::recursive_directory_iterator(dirPath))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".src")
        {
            processFileLexerMode(entry.path(), arena, totalTokens, false, enableTiming);
        }
    }
}

void processDirectoryParserMode(const fs::path &dirPath, Arena &arena)
{
    for (const auto &entry : fs::recursive_directory_iterator(dirPath))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".src")
        {
            processFileParserMode(entry.path(), arena);
        }
    }
}

int main(int argc, char *argv[])
{
    Arena arena;
    size_t totalTokens{};

    bool enableTiming = true;

    if (argc > 1)
    {
        for (int i = 1; i < argc; ++i)
        {
            fs::path inputFile(argv[i]);

            if (!fs::exists(inputFile))
            {
                std::cerr << "Error: File '" << inputFile << "' does not exist\n";
                return 1;
            }

            if (fs::is_directory(inputFile))
            {
                processDirectoryLexerMode(inputFile, arena, totalTokens, enableTiming);

                processDirectoryParserMode(inputFile, arena);
            }
            else if (fs::is_regular_file(inputFile))
            {
                processFileLexerMode(inputFile, arena, totalTokens, false, enableTiming);

                processFileParserMode(inputFile, arena);
            }
            else
            {
                std::cerr << "Error: '" << inputFile << "' is not a regular file\n";
                return 1;
            }
        }
    }
    else
    {
        auto lexerStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

        const fs::path lexerTestDir = "Test/Src";
        processDirectoryLexerMode(lexerTestDir, arena, totalTokens, enableTiming);

        if (enableTiming)
        {
            auto lexerEnd = std::chrono::high_resolution_clock::now();
            auto lexerDuration = std::chrono::duration_cast<std::chrono::milliseconds>(lexerEnd - lexerStart);
            std::cout << "\nTotal: " << totalTokens << " tokens in ";
            std::cout.precision(2);
            std::cout << std::fixed << (lexerDuration.count() / 1000.0) << " seconds\n";
        }

        const fs::path parserTestDir = "Test/Src";
        if (fs::exists(parserTestDir) && fs::is_directory(parserTestDir))
        {
            processDirectoryParserMode(parserTestDir, arena);
        }
        else
        {
            std::cerr << "Error: Test directory not found: " << parserTestDir << '\n';
            return 1;
        }
    }

    return 0;
}

// TODO: find why executing alone doesn't work for the lexer
