#include "AST/DotASTWriter.hpp"
#include "AST/TextASTWriter.hpp"
#include "Codegen/CodeGenerator.hpp"
#include "Lexer/Lexer.hpp"
#include "Lexer/Token.hpp"
#include "Memory/Arena.hpp"
#include "Parser/Parser.hpp"
#include "Semantic/SemanticAnalyzer.hpp"
#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTableWriter.hpp"
#include "Utils/Concurrency/ThreadPool.hpp"
#include "Utils/Diagnostics/StatsAccumulator.hpp"
#include "Utils/IO/FileWriter.hpp"
#include "Utils/IO/MappedFile.hpp"
#include "Utils/IO/TokenWriter.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <iterator>
#include <mutex>
#include <print>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

[[nodiscard]] static auto getOutputDirectory(const fs::path &filePath, std::string_view subdir) -> fs::path
{
    fs::path outputDir = "Test/Output";
    fs::path relativePath = fs::relative(filePath.parent_path(), "Test/Src");
    return outputDir / subdir / relativePath / filePath.stem();
}

static void processFile(const fs::path &filePath, std::atomic<size_t> &totalTokens, std::mutex &printMutex, bool enableTiming, StatsAccumulator &stats)
{
    Arena arena;
    const auto fileStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    auto source = MappedFile::load(filePath);
    if (!source) [[unlikely]] { return; }

    const auto sourceName = filePath.stem().native();

    const auto lexStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    Lexer lexer(source->getData(), arena);

    const fs::path lexerDir = getOutputDirectory(filePath, "Lexer");
    std::error_code ec;
    fs::create_directories(lexerDir, ec);

    FileWriter tokensOut(lexerDir / (sourceName + ".outlextokens"));
    FileWriter errorsOut(lexerDir / (sourceName + ".outlexerrors"));
    FileWriter flaciOut(lexerDir / (sourceName + ".outlextokensflaci"));

    if (!tokensOut || !errorsOut || !flaciOut) [[unlikely]] { return; }

    size_t currentLine{};
    bool firstInLineToken{true};
    bool firstInLineFlaci{true};
    size_t tokenCount{};

    lexer.forEachToken([&](Token *token) -> void {
        writeToken(tokensOut, flaciOut, errorsOut, token, filePath.native(), currentLine, firstInLineToken, firstInLineFlaci);
        ++tokenCount;
    });

    tokensOut << '\n';
    totalTokens.fetch_add(tokenCount, std::memory_order_relaxed);

    const auto lexEnd = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    Lexer parserLexer(source->getData(), arena);

    const fs::path parserDir = getOutputDirectory(filePath, "Parser");
    fs::create_directories(parserDir.parent_path(), ec);

    const auto parseStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    Parser parser(parserLexer, arena, parserDir);
    parser.parse();

    auto *astRoot = parser.getASTRoot();
    if (astRoot != nullptr)
    {
        TextASTWriter textWriter(fs::path(parserDir) += ".outast");
        textWriter.write(astRoot);

        DotASTWriter dotWriter(fs::path(parserDir) += ".dot.outast");
        dotWriter.write(astRoot);
    }

    const auto parseEnd = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    const fs::path semanticDir = getOutputDirectory(filePath, "Semantic");
    fs::create_directories(semanticDir.parent_path(), ec);

    const auto semanticStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    if (astRoot != nullptr)
    {
        SemanticAnalyzer analyzer(astRoot, arena);

        SymbolTableWriter symWriter(fs::path(semanticDir) += ".outsymboltables");
        symWriter.write(analyzer.symbolTable());

        FileWriter semErrors(fs::path(semanticDir) += ".outsemanticerrors");
        auto sortedErrors = std::vector<SemanticError>(analyzer.errors().begin(), analyzer.errors().end());
        std::ranges::sort(sortedErrors,
                          [](const SemanticError &lhs, const SemanticError &rhs) -> bool
                          {
                              if (lhs.line     != rhs.line)     { return lhs.line     < rhs.line; }
                              if (lhs.column   != rhs.column)   { return lhs.column   < rhs.column; }
                              if (lhs.severity != rhs.severity) { return lhs.severity < rhs.severity; }
                              if (lhs.kind     != rhs.kind)     { return lhs.kind     < rhs.kind; }
                              return                                     lhs.message  < rhs.message;
                          });

        for (const SemanticError &err : sortedErrors)
        {
            semErrors << std::format("[{}:{}] {}: {}",
                                     err.line,
                                     err.column,
                                     enumName(err.severity),
                                     err.message)
                      << '\n';
        }

        if (!analyzer.hasErrors())
        {
            const fs::path codegenDir = getOutputDirectory(filePath, "Codegen");
            fs::create_directories(codegenDir.parent_path(), ec);

            CodeGenerator generator(astRoot, analyzer.symbolTable());
            auto moonPath = fs::path(codegenDir);
            moonPath += ".moon";
            generator.writeToFile(moonPath);
        }
        // TODO: add timing for codegen, stop semantic timing before starting codegen timing
    }

    const auto semanticEnd = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    if (enableTiming)
    {
        const auto fileDuration     = std::chrono::duration_cast<std::chrono::microseconds>(semanticEnd - fileStart);
        const auto lexDuration      = std::chrono::duration_cast<std::chrono::microseconds>(lexEnd - lexStart);
        const auto parseDuration    = std::chrono::duration_cast<std::chrono::microseconds>(parseEnd - parseStart);
        const auto semanticDuration = std::chrono::duration_cast<std::chrono::microseconds>(semanticEnd - semanticStart);

        std::scoped_lock lock(printMutex);
        std::print("{:>8} tokens | {:>11.3f} ms lex | {:>11.3f} ms parse | {:>11.3f} ms semantic | {:>11.3f} ms total: {}\n",
                   tokenCount,
                   static_cast<double>(lexDuration.count()) / 1000.0,
                   static_cast<double>(parseDuration.count()) / 1000.0,
                   static_cast<double>(semanticDuration.count()) / 1000.0,
                   static_cast<double>(fileDuration.count()) / 1000.0,
                   filePath.native());
    }

    stats.merge(arena);
}

[[nodiscard]] static auto collectFiles(const fs::path &dirPath) -> std::vector<fs::path>
{
    return fs::recursive_directory_iterator(dirPath)
        | std::views::filter([](const fs::directory_entry &e) -> bool {
            return e.is_regular_file() && e.path().extension() == ".src";
          })
        | std::views::transform([](const fs::directory_entry &e) -> fs::path { return e.path(); })
        | std::ranges::to<std::vector>();
}

static void sortByFileSizeDesc(std::vector<fs::path> &files)
{
    std::ranges::sort(files, [](const fs::path &a, const fs::path &b) {
        std::error_code eca;
        std::error_code ecb;
        return fs::file_size(a, eca) > fs::file_size(b, ecb);
    });
}

auto main(int argc, char *argv[]) -> int
{
    std::atomic<size_t> totalTokens{};
    std::mutex printMutex;
    StatsAccumulator stats;
    constexpr bool enableTiming = true;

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

    std::vector<fs::path> allFiles;
    for (const auto &path : pathsToProcess)
    {
        if (fs::is_directory(path))
        {
            auto files = collectFiles(path);
            std::ranges::copy(files, std::back_inserter(allFiles));
        }
        else if (fs::is_regular_file(path))
        {
            allFiles.push_back(path);
        }
        else
        {
            std::cerr << "Error: '" << path << "' is not a regular file or directory\n";
            return 1;
        }
    }

    sortByFileSizeDesc(allFiles);

    const auto start = (enableTiming && processingBatch) ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    if (allFiles.size() == 1)
    {
        processFile(allFiles.front(), totalTokens, printMutex, enableTiming, stats);
    }
    else
    {
        ThreadPool pool;
        std::ranges::for_each(allFiles, [&](const fs::path &filePath)
        -> void {
            pool.submit(std::bind_front(processFile, filePath, std::ref(totalTokens), std::ref(printMutex), enableTiming, std::ref(stats)));
        });
    }

    if (enableTiming && processingBatch)
    {
        const auto end = std::chrono::high_resolution_clock::now();
        const auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        std::print("\nTotal: {} tokens in {:.2f} seconds\n",
                   totalTokens.load(), static_cast<double>(duration.count()) / 1000.0);
    }

#ifdef ARENA_STATS
    std::cout << '\n';
    stats.print(std::cout);
#endif

    return 0;
}

// TODO: add flag to disable batch mode
