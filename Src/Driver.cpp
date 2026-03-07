#include "Lexer.hpp"
#include "ASTWriter.hpp"
#include "Arena.hpp"
#include "FileIO.hpp"
#include "Parser.hpp"
#include "Token.hpp"
#include "TokenWriter.hpp"
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static auto getOutputDirectory(const fs::path &filePath, const std::string &subdir) -> fs::path
{
    fs::path outputDir = "Test/Output";
    fs::path relativePath = fs::relative(filePath.parent_path(), "Test/Src");
    return outputDir / subdir / relativePath / filePath.stem();
}

static void processFile(const fs::path &filePath, Arena &arena, size_t &totalTokens, bool enableTiming)
{
    auto fileStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    auto source = mmapSourceFile(filePath);
    if (!source) { return; }

    const std::string filePathStr = filePath.string();
    const auto sourceName = filePath.stem().string();

    auto lexStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    Lexer lexer(source.getData(), arena);

    const fs::path lexerDir = getOutputDirectory(filePath, "Lexer");
    fs::create_directories(lexerDir);

    FileWriter tokensOut(lexerDir / (sourceName + ".outlextokens"));
    FileWriter errorsOut(lexerDir / (sourceName + ".outlexerrors"));
    FileWriter flaciOut(lexerDir / (sourceName + ".outlextokensflaci"));

    if (!tokensOut || !errorsOut || !flaciOut) { return; }

    size_t currentLine{};
    bool firstInLineToken{true};
    bool firstInLineFlaci{true};
    size_t tokenCount{};

    lexer.forEachToken([&](Token *token) -> void {
        writeToken(tokensOut, flaciOut, errorsOut, token, filePathStr, currentLine, firstInLineToken, firstInLineFlaci);
        ++tokenCount;
    });

    tokensOut.append('\n');
    totalTokens += tokenCount;

    auto lexEnd = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    Lexer parserLexer(source.getData(), arena);

    const fs::path parserDir = getOutputDirectory(filePath, "Parser");
    fs::create_directories(parserDir.parent_path());

    auto parseStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    Parser parser(parserLexer, arena, parserDir.string());
    parser.parse();

    auto *astRoot = parser.getASTRoot();
    if (astRoot != nullptr)
    {
        TextASTWriter textWriter(parserDir.string() + ".outast");
        textWriter.write(astRoot);

        DotASTWriter dotWriter(parserDir.string() + ".dot.outast");
        dotWriter.write(astRoot);
    }

    auto parseEnd = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    if (enableTiming)
    {
        auto fileDuration = std::chrono::duration_cast<std::chrono::microseconds>(parseEnd - fileStart);
        auto lexDuration = std::chrono::duration_cast<std::chrono::microseconds>(lexEnd - lexStart);
        auto parseDuration = std::chrono::duration_cast<std::chrono::microseconds>(parseEnd - parseStart);

        std::cout.width(8);
        std::cout << std::right << tokenCount << " tokens | ";
        std::cout.width(8);
        std::cout.precision(3);
        std::cout << std::fixed << (static_cast<double>(lexDuration.count()) / 1000.0) << " ms lex | ";
        std::cout.width(8);
        std::cout << std::fixed << (static_cast<double>(parseDuration.count()) / 1000.0) << " ms parse | ";
        std::cout.width(8);
        std::cout << std::fixed << (static_cast<double>(fileDuration.count()) / 1000.0) << " ms total: ";
        std::cout << filePath.string() << '\n';
    }
}

static void processDirectory(const fs::path &dirPath, Arena &arena, size_t &totalTokens, bool enableTiming)
{
    for (const auto &entry : fs::recursive_directory_iterator(dirPath))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".src")
        {
            processFile(entry.path(), arena, totalTokens, enableTiming);
        }
    }
}

auto main(int argc, char *argv[]) -> int
{
    Arena arena;
    size_t totalTokens{};
    bool enableTiming = true;

    std::vector<fs::path> pathsToProcess;
    bool processingBatch = false;

    if (argc > 1)
    {
        for (int i = 1; i < argc; ++i)
        {
            fs::path inputPath(argv[i]);
            if (!fs::exists(inputPath))
            {
                std::cerr << "Error: File '" << inputPath << "' does not exist\n";
                return 1;
            }
            pathsToProcess.push_back(inputPath);
        }
    }
    else
    {
        const fs::path testDir = "Test/Src";
        if (!fs::exists(testDir) || !fs::is_directory(testDir))
        {
            std::cerr << "Error: Test directory not found: " << testDir << '\n';
            return 1;
        }
        pathsToProcess.push_back(testDir);
        processingBatch = true;
    }

    auto start = (enableTiming && processingBatch) ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    for (const auto &path : pathsToProcess)
    {
        if (fs::is_directory(path))
        {
            processDirectory(path, arena, totalTokens, enableTiming);
        }
        else if (fs::is_regular_file(path))
        {
            processFile(path, arena, totalTokens, enableTiming);
        }
        else
        {
            std::cerr << "Error: '" << path << "' is not a regular file or directory\n";
            return 1;
        }
    }

    if (enableTiming && processingBatch)
    {
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        std::cout << "\nTotal: " << totalTokens << " tokens in ";
        std::cout.precision(2);
        std::cout << std::fixed << (static_cast<double>(duration.count()) / 1000.0) << " seconds\n";
    }

#ifdef ARENA_STATS
    std::cout << '\n';
    arena.printStats(std::cout);
#endif

    return 0;
}
