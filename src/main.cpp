#include "tesselate/AST/DotASTWriter.hpp"
#include "tesselate/AST/TextASTWriter.hpp"
#include "tesselate/Backend/Emitter.hpp"
#include "tesselate/Backend/Lowering.hpp"
#include "tesselate/Backend/MLIRGen.hpp"
#include "tesselate/Lexer/Lexer.hpp"
#include "tesselate/Lexer/LexerErrorDescriptions.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Lexer/TokenHelpers.hpp"
#include "tesselate/Memory/Arena.hpp"
#include "tesselate/Parser/Parser.hpp"
#include "tesselate/Semantic/SemanticAnalyzer.hpp"
#include "tesselate/Semantic/SemanticError.hpp"
#include "tesselate/Semantic/SymbolTableWriter.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <llvm/IR/LLVMContext.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <memory>
#include <mlir/IR/BuiltinOps.h>
#include <mlir/IR/MLIRContext.h>
#include <mlir/IR/OwningOpRef.h>
#include <mlir/Support/LLVM.h>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace
{

constexpr int failureExitCode = 84;

enum class Emit : unsigned char
{
    Tokens,
    Ast,
    AstDot,
    Symbols,
    Mlir,
    LowMlir,
    Llvm,
    Object,
    Executable
};

enum class Parsed : unsigned char
{
    Run,
    Help,
    Invalid
};

struct Options
{
    fs::path compiler;
    fs::path input;
    fs::path output;
    Emit emit = Emit::Executable;
    int optimization = 2;
    bool warnings = true;
    bool advisory = false;
};

struct Diagnostic
{
    size_t line = 0;
    size_t column = 0;
    std::string severity;
    std::string message;
};

void usage()
{
    std::println(
        "Usage: tesselate [options] <file.tsl>\n\n"
        "Options:\n"
        "  -o <path>          Output file (default: the input name without extension)\n"
        "  --emit=<kind>      exe, obj, llvm (LLVM IR), mlir (Tesselate dialect),\n"
        "                     llvm-mlir (LLVM dialect), tokens, ast, ast-dot or symbols\n"
        "  -O0, -O1, -O2, -O3 Optimization level (default: -O2)\n"
        "  -w                 Hide warnings\n"
        "  -Wall              Also warn about overloading, overriding and shadowing\n"
        "  -h, --help         Show this help"
    );
}

auto parseOptions(
    int argc, char** argv, Options& options
) -> Parsed
{
    const std::vector<std::string_view> arguments(argv + 1, argv + argc);
    for (size_t i = 0; i < arguments.size(); ++i)
    {
        const std::string_view argument = arguments[i];
        if (argument == "-h" || argument == "--help")
        {
            usage();
            return Parsed::Help;
        }
        if (argument == "-o" && i + 1 < arguments.size())
        {
            options.output = arguments[++i];
        }
        else if (argument.starts_with("--emit="))
        {
            const std::string_view kind = argument.substr(7);
            if (kind == "tokens")
            {
                options.emit = Emit::Tokens;
            }
            else if (kind == "ast")
            {
                options.emit = Emit::Ast;
            }
            else if (kind == "ast-dot")
            {
                options.emit = Emit::AstDot;
            }
            else if (kind == "symbols")
            {
                options.emit = Emit::Symbols;
            }
            else if (kind == "mlir")
            {
                options.emit = Emit::Mlir;
            }
            else if (kind == "llvm-mlir")
            {
                options.emit = Emit::LowMlir;
            }
            else if (kind == "llvm")
            {
                options.emit = Emit::Llvm;
            }
            else if (kind == "obj")
            {
                options.emit = Emit::Object;
            }
            else if (kind == "exe")
            {
                options.emit = Emit::Executable;
            }
            else
            {
                std::println(stderr, "tesselate: unknown output kind '{}'", kind);
                return Parsed::Invalid;
            }
        }
        else if (
            argument.size() == 3 && argument.starts_with("-O") && argument[2] >= '0' &&
            argument[2] <= '3')
        {
            options.optimization = argument[2] - '0';
        }
        else if (argument == "-w")
        {
            options.warnings = false;
        }
        else if (argument == "-Wall")
        {
            options.advisory = true;
        }
        else if (argument.starts_with("-"))
        {
            std::println(stderr, "tesselate: unknown option '{}'", argument);
            return Parsed::Invalid;
        }
        else if (options.input.empty())
        {
            options.input = argument;
        }
        else
        {
            std::println(stderr, "tesselate: only one input file is supported");
            return Parsed::Invalid;
        }
    }
    if (options.input.empty())
    {
        usage();
        return Parsed::Invalid;
    }
    if (options.output.empty() && options.emit < Emit::Object)
    {
        options.output = "/dev/stdout";
    }
    if (options.output.empty())
    {
        options.output = options.input.stem();
        if (options.emit == Emit::Object)
        {
            options.output += ".o";
        }
    }
    return Parsed::Run;
}

void writeTokens(
    const std::string& source, Arena& arena, const fs::path& output
)
{
    std::ofstream out(output);
    Lexer lexer(source.c_str(), arena);
    for (Token* token = lexer.nextToken(); token->type != TokenType::EndOfFile;
         token = lexer.nextToken())
    {
        std::println(
            out,
            "{}:{} {} '{}'",
            token->line,
            token->column,
            token_literals::TOKEN_STRINGS.at(std::to_underlying(token->type)),
            token->lexeme
        );
    }
}

auto lexicalErrors(
    const std::string& source, Arena& arena
) -> std::vector<Diagnostic>
{
    std::vector<Diagnostic> diagnostics;
    Lexer lexer(source.c_str(), arena);
    for (Token* token = lexer.nextToken(); token->type != TokenType::EndOfFile;
         token = lexer.nextToken())
    {
        if (isErrorToken(token->type))
        {
            diagnostics.push_back(
                Diagnostic{
                    .line = token->line,
                    .column = token->column,
                    .severity = "error",
                    .message = token->type == TokenType::UnterminatedBlockComment
                                   ? std::string(getErrorDescription(token->type))
                                   : std::format(
                                         "{} '{}'", getErrorDescription(token->type), token->lexeme
                                     )}
            );
        }
    }
    return diagnostics;
}

auto compile(
    const Options& options
) -> int
{
    std::ifstream file(options.input);
    if (!file)
    {
        std::println(stderr, "tesselate: cannot open '{}'", options.input.string());
        return failureExitCode;
    }
    const std::string source(
        (std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>()
    );

    Arena arena;
    if (options.emit == Emit::Tokens)
    {
        writeTokens(source, arena, options.output);
        return 0;
    }
    std::vector<Diagnostic> diagnostics = lexicalErrors(source, arena);

    Lexer lexer(source.c_str(), arena);
    Parser parser(lexer, arena);
    parser.parse();
    for (const ParseError& error : parser.parseErrors())
    {
        diagnostics.push_back(
            Diagnostic{
                .line = error.line,
                .column = error.column,
                .severity = "error",
                .message = error.endOfFile
                               ? error.message
                               : std::format("{} (found '{}')", error.message, error.found)}
        );
    }

    if (options.emit == Emit::Ast)
    {
        TextASTWriter(options.output).write(parser.getASTRoot());
    }
    if (options.emit == Emit::AstDot)
    {
        DotASTWriter(options.output).write(parser.getASTRoot());
    }

    std::optional<SemanticAnalyzer> analyzer;
    if (diagnostics.empty())
    {
        analyzer.emplace(parser.getASTRoot(), arena);
        if (options.emit == Emit::Symbols)
        {
            SymbolTableWriter(options.output).write(analyzer->symbolTable());
        }
        for (const SemanticError& error : analyzer->errors())
        {
            const bool warning = error.severity != SemanticErrorSeverity::Error;
            if (warning && (!options.warnings || (isAdvisory(error.kind) && !options.advisory)))
            {
                continue;
            }
            diagnostics.push_back(
                Diagnostic{
                    .line = error.line,
                    .column = error.column,
                    .severity = warning ? "warning" : "error",
                    .message = std::string(error.message)}
            );
        }
    }

    std::ranges::stable_sort(
        diagnostics, {}, [](const Diagnostic& d) -> std::tuple<size_t, size_t> {
            return {d.line, d.column};
        }
    );
    const auto repeated = std::ranges::unique(diagnostics, {}, [](const Diagnostic& d) -> auto {
        return std::tie(d.line, d.column, d.severity, d.message);
    });
    diagnostics.erase(repeated.begin(), repeated.end());

    bool failed = false;
    for (const Diagnostic& diagnostic : diagnostics)
    {
        failed = failed || diagnostic.severity == "error";
        const std::string position =
            diagnostic.line == 0 ? "" : std::format("{}:{}:", diagnostic.line, diagnostic.column);
        std::println(
            stderr,
            "{}:{} {}: {}",
            options.input.string(),
            position,
            diagnostic.severity,
            diagnostic.message
        );
    }
    if (failed)
    {
        return failureExitCode;
    }
    if (options.emit < Emit::Mlir)
    {
        return 0;
    }

    mlir::MLIRContext context;
    mlir::OwningOpRef<mlir::ModuleOp> module = tesselate::generateModule(
        context, *parser.getASTRoot(), analyzer->callTargets(), options.input.string()
    );
    if (!module)
    {
        std::println(stderr, "tesselate: internal error while generating code");
        return failureExitCode;
    }
    if (options.emit == Emit::Mlir)
    {
        module->print(llvm::outs());
        return 0;
    }
    if (mlir::failed(tesselate::lowerToLLVMDialect(*module)))
    {
        std::println(stderr, "tesselate: internal error while lowering to LLVM");
        return failureExitCode;
    }
    if (options.emit == Emit::LowMlir)
    {
        module->print(llvm::outs());
        return 0;
    }

    std::string error;
    const std::unique_ptr<tesselate::HostTarget> target = tesselate::HostTarget::create(error);
    if (target == nullptr)
    {
        std::println(stderr, "tesselate: {}", error);
        return failureExitCode;
    }

    llvm::LLVMContext llvmContext;
    std::unique_ptr<llvm::Module> llvmModule = tesselate::translateToLLVMIR(*module, llvmContext);
    if (llvmModule == nullptr)
    {
        std::println(stderr, "tesselate: internal error while translating to LLVM IR");
        return failureExitCode;
    }
    target->configure(*llvmModule);
    target->optimize(*llvmModule, options.optimization);
    if (options.emit == Emit::Llvm)
    {
        llvmModule->print(llvm::outs(), nullptr);
        return 0;
    }

    std::optional<fs::path> runtime;
    if (options.emit == Emit::Executable)
    {
        runtime = tesselate::findRuntimeLibrary(options.compiler);
        if (!runtime)
        {
            std::println(
                stderr,
                "tesselate: cannot find libtesselate_runtime.a next to the compiler or in ../lib"
            );
            return failureExitCode;
        }
    }
    const fs::path object =
        options.emit == Emit::Object ? options.output : fs::path(options.output).concat(".o");
    if (!target->writeObjectFile(*llvmModule, object, error))
    {
        std::println(stderr, "tesselate: {}", error);
        return failureExitCode;
    }
    if (options.emit == Emit::Object)
    {
        return 0;
    }
    const bool linked = tesselate::linkExecutable(object, *runtime, options.output, error);
    std::error_code ignored;
    fs::remove(object, ignored);
    if (!linked)
    {
        std::println(stderr, "tesselate: {}", error);
        return failureExitCode;
    }
    return 0;
}

} // namespace

auto main(
    int argc, char** argv
) -> int
{
    try
    {
        Options options;
        options.compiler =
            llvm::sys::fs::getMainExecutable(argv[0], reinterpret_cast<void*>(&usage));
        switch (parseOptions(argc, argv, options))
        {
        case Parsed::Run:
            return compile(options);
        case Parsed::Help:
            return 0;
        case Parsed::Invalid:
            return failureExitCode;
        }
    }
    catch (const std::exception& error)
    {
        std::fputs("tesselate: ", stderr);
        std::fputs(error.what(), stderr);
        std::fputs("\n", stderr);
    }
    catch (...)
    {
        std::fputs("tesselate: unknown error\n", stderr);
    }
    return failureExitCode;
}
