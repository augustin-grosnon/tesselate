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
    return outputDir / subdir / relativePath;
}

struct CompilerDiagnostic
{
    size_t line = 0;
    size_t column = 0;
    size_t length = 0;
    std::string severity;
    std::string message;
    bool endOfFile = false;
};

[[nodiscard]] static auto splitLines(std::string_view src) -> std::vector<std::string_view>
{
    std::vector<std::string_view> lines;
    size_t start = 0;
    while (start <= src.size())
    {
        const size_t end = src.find('\n', start);
        if (end == std::string_view::npos)
        {
            lines.push_back(src.substr(start));
            break;
        }
        lines.push_back(src.substr(start, end - start));
        start = end + 1;
    }
    if (lines.empty())
    {
        lines.push_back({});
    }
    return lines;
}

static void writeCompilerDiagnostics(FileWriter &out,
                                     const fs::path &filePath,
                                     std::string_view sourceText,
                                     std::vector<CompilerDiagnostic> diagnostics)
{
    std::ranges::sort(diagnostics,
                      [](const CompilerDiagnostic &lhs, const CompilerDiagnostic &rhs) -> bool
                      {
                          if (lhs.endOfFile != rhs.endOfFile) { return !lhs.endOfFile; }
                          if (lhs.line != rhs.line) { return lhs.line < rhs.line; }
                          if (lhs.column != rhs.column) { return lhs.column < rhs.column; }
                          return lhs.message < rhs.message;
                      });

    const auto lines = splitLines(sourceText);
    for (const CompilerDiagnostic &diag : diagnostics)
    {
        const size_t line = diag.endOfFile ? (lines.size() + 1) : std::max<size_t>(diag.line, 1);
        const size_t column = diag.endOfFile ? 1 : std::max<size_t>(diag.column, 1);
        out << std::format("{}:{}:{}: {}: {}", filePath.generic_string(), line, column, diag.severity, diag.message) << '\n';

        if (!diag.endOfFile && line <= lines.size())
        {
            const std::string_view srcLine = lines[line - 1];
            out << srcLine << '\n';
            const size_t caretPad = column > 1 ? column - 1 : 0;
            out << std::string(caretPad, ' ') << '^';
            const size_t underline = std::max<size_t>(diag.length, 1);
            if (underline > 1)
            {
                out << std::string(underline - 1, '~');
            }
            out << '\n';
        }

        out << '\n';
    }
}

static void processFile(const fs::path &filePath, std::atomic<size_t> &totalTokens, std::mutex &printMutex, bool enableTiming, bool emitMoonComments, StatsAccumulator &stats)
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

    const fs::path lexerFileDir = lexerDir / sourceName;
    fs::create_directories(lexerFileDir, ec);

    FileWriter tokensOut(lexerFileDir / (sourceName + ".outlextokens"));
    FileWriter errorsOut(lexerFileDir / (sourceName + ".outlexerrors"));
    FileWriter flaciOut(lexerFileDir / (sourceName + ".outlextokensflaci"));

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
    fs::create_directories(parserDir, ec);

    const auto parseStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    const fs::path parserFileBase = parserDir / sourceName / sourceName;
    fs::create_directories(parserFileBase.parent_path(), ec);

    Parser parser(parserLexer, arena, parserFileBase);
    parser.parse();
    const auto parserErrors = parser.parseErrors();

    auto *astRoot = parser.getASTRoot();
    if (astRoot != nullptr)
    {
        auto parserTextPath = parserFileBase;
        parserTextPath += ".outast";
        TextASTWriter textWriter(parserTextPath);
        textWriter.write(astRoot);

        auto parserDotPath = parserFileBase;
        parserDotPath += ".dot.outast";
        DotASTWriter dotWriter(parserDotPath);
        dotWriter.write(astRoot);
    }

    const auto parseEnd = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};

    const fs::path semanticDir = getOutputDirectory(filePath, "Semantic");
    fs::create_directories(semanticDir, ec);

    const auto semanticStart = enableTiming ? std::chrono::high_resolution_clock::now() : std::chrono::high_resolution_clock::time_point{};
    std::vector<SemanticError> sortedErrors;

    if (astRoot != nullptr)
    {
        SemanticAnalyzer analyzer(astRoot, arena);

        const fs::path semanticFileBase = semanticDir / sourceName / sourceName;
        fs::create_directories(semanticFileBase.parent_path(), ec);

        auto semanticSymPath = semanticFileBase;
        semanticSymPath += ".outsymboltables";
        SymbolTableWriter symWriter(semanticSymPath);
        symWriter.write(analyzer.symbolTable());

        auto semanticErrorsPath = semanticFileBase;
        semanticErrorsPath += ".outsemanticerrors";
        FileWriter semErrors(semanticErrorsPath);
        sortedErrors = std::vector<SemanticError>(analyzer.errors().begin(), analyzer.errors().end());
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
            fs::create_directories(codegenDir, ec);

            CodeGenerator generator(astRoot, analyzer.symbolTable(), emitMoonComments);
            const fs::path moonPath = codegenDir / sourceName / (sourceName + ".moon");
            fs::create_directories(moonPath.parent_path(), ec);
            generator.writeToFile(moonPath);
        }
        // TODO: add timing for codegen, stop semantic timing before starting codegen timing
    }

    const fs::path compilerDir = getOutputDirectory(filePath, "Compiler");
    fs::create_directories(compilerDir, ec);
    const fs::path compilerFileBase = compilerDir / sourceName / sourceName;
    fs::create_directories(compilerFileBase.parent_path(), ec);
    auto compilerErrorsPath = compilerFileBase;
    compilerErrorsPath += ".outdiagnostics";
    FileWriter compilerErrors(compilerErrorsPath);
    if (compilerErrors)
    {
        std::vector<CompilerDiagnostic> diagnostics;
        diagnostics.reserve(parserErrors.size() + sortedErrors.size());

        for (const ParseError &err : parserErrors)
        {
            diagnostics.push_back(CompilerDiagnostic{
                .line = err.line,
                .column = err.column,
                .length = err.length,
                .severity = "error",
                .message = std::format("syntax error: {}{}",
                                       err.message,
                                       err.endOfFile ? "" : std::format(" (found '{}')", err.found)),
                .endOfFile = err.endOfFile
            });
        }

        for (const SemanticError &err : sortedErrors)
        {
            diagnostics.push_back(CompilerDiagnostic{
                .line = err.line,
                .column = err.column,
                .length = err.length,
                .severity = std::string(enumName(err.severity)),
                .message = std::string(err.message),
                .endOfFile = false
            });
        }

        writeCompilerDiagnostics(compilerErrors, filePath, source->getData(), std::move(diagnostics));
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
    bool emitMoonComments = false;

    if (argc > 1)
    {
        for (int i = 1; i < argc; ++i)
        {
            const std::string_view arg = argv[i];
            if (arg == "--moon-comments")
            {
                emitMoonComments = true;
                continue;
            }

            fs::path inputPath(argv[i]);
            if (!fs::exists(inputPath))
            {
                std::cerr << "Error: File '" << inputPath << "' does not exist\n";
                return 1;
            }
            pathsToProcess.push_back(inputPath);
        }

        if (pathsToProcess.empty())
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
        processFile(allFiles.front(), totalTokens, printMutex, enableTiming, emitMoonComments, stats);
    }
    else
    {
        ThreadPool pool;
        std::ranges::for_each(allFiles, [&](const fs::path &filePath)
        -> void {
            pool.submit(std::bind_front(processFile, filePath, std::ref(totalTokens), std::ref(printMutex), enableTiming, emitMoonComments, std::ref(stats)));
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
