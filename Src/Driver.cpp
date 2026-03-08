#include "Lexer.hpp"
#include "ASTWriter.hpp"
#include "Arena.hpp"
#include "FileIO.hpp"
#include "Parser.hpp"
#include "ThreadPool.hpp"
#include "Token.hpp"
#include "TokenWriter.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <print>
#include <string>
#include <system_error>
#include <vector>

#ifdef ARENA_STATS
#include <iomanip>
#endif

namespace fs = std::filesystem;

struct StatsAccumulator // TODO: move to a separate file
{
#ifdef ARENA_STATS
    std::mutex   mutex;
    Arena::Stats total{};

    void merge(const Arena &arena) noexcept
    {
        const Arena::Stats s = arena.getStats();
        std::scoped_lock lock(mutex);
        total.totalBytesRequested += s.totalBytesRequested;
        total.totalBytesConsumed += s.totalBytesConsumed;
        total.allocationCount += s.allocationCount;
        total.blockAllocCount += s.blockAllocCount;
        total.dtorCount += s.dtorCount;
        total.blockCount += s.blockCount;
        total.peakBytesAllocated = std::max(total.peakBytesAllocated, s.peakBytesAllocated);
    }

    void print(std::ostream &out) const
    {
        auto row = [&](const char *label, size_t value)
        {
            out << "│  " << std::left << std::setw(35) << label
                << "│ " << std::right << std::setw(9) << value << " │\n";
        };

        out << "┌─────────────────────────────────────────────────┐\n"
            << "│        Aggregated Arena Memory Statistics       │\n"
            << "├─────────────────────────────────────┬───────────┤\n";
        row("Total bytes requested",    total.totalBytesRequested);
        row("Total bytes consumed",     total.totalBytesConsumed);
        row("Allocation count",         total.allocationCount);
        row("Block alloc count",        total.blockAllocCount);
        row("Total block count",        total.blockCount);
        row("Total dtor count",         total.dtorCount);
        row("Peak bytes allocated",     total.peakBytesAllocated);
        out << "└─────────────────────────────────────┴───────────┘\n";
    }
#else
    void merge([[maybe_unused]] const Arena & /*TODO: add name for clarity*/) noexcept {}
#endif
};

static auto getOutputDirectory(const fs::path &filePath, const std::string &subdir) -> fs::path
{
    fs::path outputDir = "Test/Output";
    fs::path relativePath = fs::relative(filePath.parent_path(), "Test/Src");
    return outputDir / subdir / relativePath / filePath.stem();
}

static void processFile(const fs::path &filePath, std::atomic<size_t> &totalTokens, std::mutex &printMutex, bool enableTiming, StatsAccumulator &stats)
{
    Arena arena;
    const auto fileStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    auto source = mmapSourceFile(filePath);
    if (!source) { return; }

    const std::string filePathStr = filePath.string();
    const auto sourceName = filePath.stem().string();

    const auto lexStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    Lexer lexer(source.getData(), arena);

    const fs::path lexerDir = getOutputDirectory(filePath, "Lexer");
    std::error_code ec;
    fs::create_directories(lexerDir, ec);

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
    totalTokens.fetch_add(tokenCount, std::memory_order_relaxed);

    const auto lexEnd = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    Lexer parserLexer(source.getData(), arena);

    const fs::path parserDir = getOutputDirectory(filePath, "Parser");
    fs::create_directories(parserDir.parent_path(), ec);

    const auto parseStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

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

    const auto parseEnd = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    if (enableTiming)
    {
        auto fileDuration = std::chrono::duration_cast<std::chrono::microseconds>(parseEnd - fileStart);
        auto lexDuration = std::chrono::duration_cast<std::chrono::microseconds>(lexEnd - lexStart);
        auto parseDuration = std::chrono::duration_cast<std::chrono::microseconds>(parseEnd - parseStart);

        std::scoped_lock lock(printMutex);
        std::print("{:>8} tokens | {:>11.3f} ms lex | {:>11.3f} ms parse | {:>11.3f} ms total: {}\n",
                   tokenCount,
                   static_cast<double>(lexDuration.count()) / 1000.0,
                   static_cast<double>(parseDuration.count()) / 1000.0,
                   static_cast<double>(fileDuration.count()) / 1000.0,
                   filePath.string());
    }

    stats.merge(arena);
}

static auto collectFiles(const fs::path &dirPath) -> std::vector<fs::path>
{
    std::vector<fs::path> files;
    for (const auto &entry : fs::recursive_directory_iterator(dirPath))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".src")
        {
            files.push_back(entry.path());
        }
    }
    return files;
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
            allFiles.insert(allFiles.end(), files.begin(), files.end());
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

    {
        ThreadPool pool;
        for (const auto &filePath : allFiles)
        {
            pool.submit([&, filePath] -> void { processFile(filePath, totalTokens, printMutex, enableTiming, stats); });
        }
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
