#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/AST/DotASTWriter.hpp"
#include "tesselate/AST/TextASTWriter.hpp"
#include "tesselate/Codegen/CodeGenerator.hpp"
#include "tesselate/Codegen/CodegenError.hpp"
#include "tesselate/Lexer/Lexer.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Memory/Arena.hpp"
#include "tesselate/Parser/Parser.hpp"
#include "tesselate/Semantic/SemanticAnalyzer.hpp"
#include "tesselate/Semantic/SemanticError.hpp"
#include "tesselate/Semantic/SymbolTableWriter.hpp"
#include "tesselate/Utils/Concurrency/ThreadPool.hpp"
#include "tesselate/Utils/Diagnostics/StatsAccumulator.hpp"
#include "tesselate/Utils/IO/FileWriter.hpp"
#include "tesselate/Utils/IO/MappedFile.hpp"
#include "tesselate/Utils/IO/TokenWriter.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <mutex>
#include <print>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

[[nodiscard]] static auto getOutputDirectory(
    const fs::path& filePath, std::string_view subdir
) -> fs::path
{
    const fs::path outputDir = "Test/Output";
    const fs::path relativePath = fs::relative(filePath.parent_path(), "Test/Src");
    return outputDir / subdir / relativePath;
}

namespace
{

struct CompilerDiagnostic
{
    size_t line = 0;
    size_t column = 0;
    size_t length = 0;
    std::string severity;
    std::string message;
    bool endOfFile = false;
};

} // namespace

[[nodiscard]] static auto splitLines(
    std::string_view src
) -> std::vector<std::string_view>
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
        lines.emplace_back();
    }
    return lines;
}

static void writeCompilerDiagnostics(
    FileWriter& out,
    const fs::path& filePath,
    std::string_view sourceText,
    std::vector<CompilerDiagnostic> diagnostics
)
{
    std::ranges::sort(
        diagnostics, [](const CompilerDiagnostic& lhs, const CompilerDiagnostic& rhs) -> bool {
            if (lhs.endOfFile != rhs.endOfFile)
            {
                return !lhs.endOfFile;
            }
            if (lhs.line != rhs.line)
            {
                return lhs.line < rhs.line;
            }
            if (lhs.column != rhs.column)
            {
                return lhs.column < rhs.column;
            }
            return lhs.message < rhs.message;
        }
    );

    const auto lines = splitLines(sourceText);
    for (const CompilerDiagnostic& diag : diagnostics)
    {
        const size_t line = diag.endOfFile ? (lines.size() + 1) : std::max<size_t>(diag.line, 1);
        const size_t column = diag.endOfFile ? 1 : std::max<size_t>(diag.column, 1);
        out << std::format(
                   "{}:{}:{}: {}: {}",
                   filePath.generic_string(),
                   line,
                   column,
                   diag.severity,
                   diag.message
               )
            << '\n';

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

static void processFile(
    const fs::path& filePath,
    std::atomic<size_t>& totalTokens,
    std::mutex& printMutex,
    bool enableTiming,
    bool emitMoonComments,
    StatsAccumulator& stats
)
{
    Arena arena;
    const auto fileStart = std::chrono::high_resolution_clock::now();

    auto source = MappedFile::load(filePath);
    if (!source) [[unlikely]]
    {
        return;
    }

    const auto sourceName = filePath.stem().native();
    std::error_code ec;

    auto timeit = [](auto&& fn) -> auto {
        auto start = std::chrono::high_resolution_clock::now();
        fn();
        auto end = std::chrono::high_resolution_clock::now();
        return std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    };

    size_t tokenCount{};
    auto lexDuration = timeit([&]() -> void {
        Lexer lexer(source->getData(), arena);

        const fs::path lexerDir = getOutputDirectory(filePath, "Lexer");
        fs::create_directories(lexerDir, ec);
        const fs::path lexerFileDir = lexerDir / sourceName;
        fs::create_directories(lexerFileDir, ec);

        FileWriter tokensOut(lexerFileDir / (sourceName + ".outlextokens"));
        FileWriter errorsOut(lexerFileDir / (sourceName + ".outlexerrors"));
        FileWriter flaciOut(lexerFileDir / (sourceName + ".outlextokensflaci"));
        if (!tokensOut || !errorsOut || !flaciOut)
        {
            return;
        }

        size_t currentLine{};
        bool firstInLineToken{true};
        bool firstInLineFlaci{true};
        lexer.forEachToken([&](Token* token) -> void {
            writeToken(
                tokensOut,
                flaciOut,
                errorsOut,
                token,
                filePath.native(),
                currentLine,
                firstInLineToken,
                firstInLineFlaci
            );
            ++tokenCount;
        });
        tokensOut << '\n';
    });
    totalTokens.fetch_add(tokenCount, std::memory_order_relaxed);

    ASTNode* astRoot = nullptr;
    std::vector<ParseError> parserErrors;
    std::unordered_map<size_t, std::string> sourceComments;
    auto parseDuration = timeit([&]() -> void {
        Lexer parserLexer(source->getData(), arena);
        const fs::path parserDir = getOutputDirectory(filePath, "Parser");
        fs::create_directories(parserDir, ec);
        const fs::path parserFileBase = parserDir / sourceName / sourceName;
        fs::create_directories(parserFileBase.parent_path(), ec);

        std::vector<std::string> syntaxErrors;
        Parser parser(parserLexer, arena, &syntaxErrors);
        parser.parse();
        {
            auto syntaxErrorsPath = parserFileBase;
            syntaxErrorsPath += ".outsyntaxerrors";
            std::ofstream syntaxErrorsOut(syntaxErrorsPath);
            for (const std::string& error : syntaxErrors)
            {
                syntaxErrorsOut << error << '\n';
            }
        }
        parserErrors = parser.parseErrors();
        astRoot = parser.getASTRoot();
        sourceComments = parser.getSourceComments();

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
    });

    std::vector<SemanticError> sortedErrors;
    std::vector<CodegenError> codegenErrors;
    auto semanticDuration = std::chrono::microseconds{0};
    auto codegenDuration = std::chrono::microseconds{0};
    auto diagsDuration = std::chrono::microseconds{0};

    if (astRoot != nullptr)
    {
        SemanticAnalyzer analyzer(astRoot, arena);

        semanticDuration = timeit([&]() -> void {
            const fs::path semanticFileBase =
                getOutputDirectory(filePath, "Semantic") / sourceName / sourceName;
            fs::create_directories(semanticFileBase.parent_path(), ec);

            auto symPath = semanticFileBase;
            symPath += ".outsymboltables";
            SymbolTableWriter symWriter(symPath);
            symWriter.write(analyzer.symbolTable());

            sortedErrors =
                std::vector<SemanticError>(analyzer.errors().begin(), analyzer.errors().end());
            std::ranges::sort(
                sortedErrors, [](const SemanticError& lhs, const SemanticError& rhs) -> bool {
                    if (lhs.line != rhs.line)
                    {
                        return lhs.line < rhs.line;
                    }
                    if (lhs.column != rhs.column)
                    {
                        return lhs.column < rhs.column;
                    }
                    if (lhs.severity != rhs.severity)
                    {
                        return lhs.severity < rhs.severity;
                    }
                    if (lhs.kind != rhs.kind)
                    {
                        return lhs.kind < rhs.kind;
                    }
                    return lhs.message < rhs.message;
                }
            );

            auto errPath = semanticFileBase;
            errPath += ".outsemanticerrors";
            FileWriter semErrors(errPath);
            for (const SemanticError& err : sortedErrors)
            {
                semErrors << std::format(
                                 "[{}:{}] {}: {}",
                                 err.line,
                                 err.column,
                                 enumName(err.severity),
                                 err.message
                             )
                          << '\n';
            }
        });

        if (!analyzer.hasErrors())
        {
            codegenDuration = timeit([&]() -> void {
                const fs::path codegenFileBase =
                    getOutputDirectory(filePath, "Codegen") / sourceName / sourceName;
                fs::create_directories(codegenFileBase.parent_path(), ec);

                CodeGenerator generator(
                    astRoot, analyzer.symbolTable(), emitMoonComments, sourceComments
                );
                auto moonPath = codegenFileBase.parent_path() / (sourceName + ".moon");
                generator.writeToFile(moonPath);
                codegenErrors =
                    std::vector<CodegenError>(generator.errors().begin(), generator.errors().end());

                auto codegenErrPath = codegenFileBase;
                codegenErrPath += ".outcodegenerrors";
                FileWriter codegenErrsFile(codegenErrPath);
                if (codegenErrsFile)
                {
                    for (const CodegenError& err : codegenErrors)
                    {
                        codegenErrsFile << std::format(
                                               "{}: {}",
                                               codegen_error_literals::enumName(err.severity),
                                               err.message
                                           )
                                        << '\n';
                    }
                }
            });
        }
    }

    const fs::path compilerFileBase =
        getOutputDirectory(filePath, "Compiler") / sourceName / sourceName;
    fs::create_directories(compilerFileBase.parent_path(), ec);
    auto diagPath = compilerFileBase;
    diagPath += ".outdiagnostics";

    diagsDuration = timeit([&]() -> void {
        FileWriter compilerErrors(diagPath);
        if (compilerErrors)
        {
            std::vector<CompilerDiagnostic> diagnostics;
            diagnostics.reserve(parserErrors.size() + sortedErrors.size() + codegenErrors.size());

            for (const ParseError& err : parserErrors)
            {
                diagnostics.push_back(
                    CompilerDiagnostic{
                        .line = err.line,
                        .column = err.column,
                        .length = err.length,
                        .severity = "error",
                        .message = std::format(
                            "syntax error: {}{}",
                            err.message,
                            err.endOfFile ? "" : std::format(" (found '{}')", err.found)
                        ),
                        .endOfFile = err.endOfFile}
                );
            }

            for (const SemanticError& err : sortedErrors)
            {
                diagnostics.push_back(
                    CompilerDiagnostic{
                        .line = err.line,
                        .column = err.column,
                        .length = err.length,
                        .severity = std::string(enumName(err.severity)),
                        .message = std::string(err.message),
                        .endOfFile = false}
                );
            }

            for (const CodegenError& err : codegenErrors)
            {
                diagnostics.push_back(
                    CompilerDiagnostic{
                        .line = 0,
                        .column = 1,
                        .length = 0,
                        .severity = std::string(codegen_error_literals::enumName(err.severity)),
                        .message = std::string(err.message),
                        .endOfFile = true}
                );
            }

            writeCompilerDiagnostics(
                compilerErrors, filePath, source->getData(), std::move(diagnostics)
            );
        }
    });

    if (enableTiming)
    {
        const auto fileEnd = std::chrono::high_resolution_clock::now();
        const auto totalDuration =
            std::chrono::duration_cast<std::chrono::microseconds>(fileEnd - fileStart);

        const auto lexMs = static_cast<double>(lexDuration.count()) / 1000.0;
        const auto parseMs = static_cast<double>(parseDuration.count()) / 1000.0;
        const auto semMs = static_cast<double>(semanticDuration.count()) / 1000.0;
        const auto genMs = static_cast<double>(codegenDuration.count()) / 1000.0;
        const auto diagsMs = static_cast<double>(diagsDuration.count()) / 1000.0;
        const auto totalMs = static_cast<double>(totalDuration.count()) / 1000.0;

        const std::scoped_lock lock(printMutex);
        std::print(
            "[{:7.2f}ms] {:>7} tok | lex {:6.2f}ms | parse {:6.2f}ms | sem {:6.2f}ms | gen "
            "{:6.2f}ms | diag {:6.2f}ms -> {}\n",
            totalMs,
            tokenCount,
            lexMs,
            parseMs,
            semMs,
            genMs,
            diagsMs,
            filePath.stem().native()
        );
    }

    stats.merge(arena);
}

[[nodiscard]] static auto collectFiles(
    const fs::path& dirPath
) -> std::vector<fs::path>
{
    return fs::recursive_directory_iterator(dirPath) |
           std::views::filter([](const fs::directory_entry& e) -> bool {
               return e.is_regular_file() && e.path().extension() == ".tsl";
           }) |
           std::views::transform([](const fs::directory_entry& e) -> fs::path {
               return e.path();
           }) |
           std::ranges::to<std::vector>();
}

static void sortByFileSizeDesc(
    std::vector<fs::path>& files
)
{
    std::ranges::sort(files, [](const fs::path& a, const fs::path& b) -> bool {
        std::error_code eca;
        std::error_code ecb;
        return fs::file_size(a, eca) > fs::file_size(b, ecb);
    });
}

namespace
{

auto run(
    int argc, char* argv[]
) -> int
{
    std::atomic<size_t> totalTokens{};
    std::mutex printMutex;
    StatsAccumulator stats;
    constexpr bool enableTiming = true;

    std::vector<fs::path> pathsToProcess;
    bool processingBatch = false;
    bool emitMoonComments = false;
    bool overrideProcessingBatchMode = false;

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
            if (arg == "--no-batch")
            {
                overrideProcessingBatchMode = true;
                continue;
            }

            const fs::path inputPath(argv[i]);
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
            processingBatch = !overrideProcessingBatchMode;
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
        processingBatch = !overrideProcessingBatchMode;
    }

    std::vector<fs::path> allFiles;
    for (const auto& path : pathsToProcess)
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

    const auto start = (enableTiming && processingBatch)
                           ? std::chrono::high_resolution_clock::now()
                           : std::chrono::high_resolution_clock::time_point{};

    if (allFiles.size() == 1)
    {
        processFile(
            allFiles.front(), totalTokens, printMutex, enableTiming, emitMoonComments, stats
        );
    }
    else
    {
        ThreadPool pool;
        std::ranges::for_each(allFiles, [&](const fs::path& filePath) -> void {
            pool.submit(
                std::bind_front(
                    processFile,
                    filePath,
                    std::ref(totalTokens),
                    std::ref(printMutex),
                    enableTiming,
                    emitMoonComments,
                    std::ref(stats)
                )
            );
        });
    }

    if (enableTiming && processingBatch)
    {
        const auto end = std::chrono::high_resolution_clock::now();
        const auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        std::print(
            "\nTotal: {} tokens in {:.2f} seconds\n",
            totalTokens.load(),
            static_cast<double>(duration.count()) / 1000.0
        );
    }

#ifdef ARENA_STATS
    std::cout << '\n';
    stats.print(std::cout);
#endif

    return 0;
}

} // namespace

auto main(
    int argc, char* argv[]
) -> int
{
    try
    {
        return run(argc, argv);
    }
    catch (const std::exception& error)
    {
        std::fputs("error: ", stderr);
        std::fputs(error.what(), stderr);
        std::fputs("\n", stderr);
    }
    catch (...)
    {
        std::fputs("error: unknown exception\n", stderr);
    }
    return 1;
}
