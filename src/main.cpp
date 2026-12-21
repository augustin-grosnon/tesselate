#include "tesselate/AST/DotASTWriter.hpp"
#include "tesselate/AST/TextASTWriter.hpp"
#include "tesselate/Backend/Emitter.hpp"
#include "tesselate/Backend/Linker.hpp"
#include "tesselate/Backend/Lowering.hpp"
#include "tesselate/Backend/MLIRGen.hpp"
#include "tesselate/Frontend/Frontend.hpp"
#include "tesselate/Lexer/Lexer.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Lexer/TokenHelpers.hpp"
#include "tesselate/Memory/Arena.hpp"
#include "tesselate/Semantic/SymbolTableWriter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <deque>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <llvm/IR/LLVMContext.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <memory>
#include <mlir/IR/BuiltinAttributes.h>
#include <mlir/IR/BuiltinOps.h>
#include <mlir/IR/MLIRContext.h>
#include <mlir/IR/OwningOpRef.h>
#include <mlir/Support/LLVM.h>
#include <optional>
#include <print>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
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
    Module,
    Mlir,
    LowMlir,
    Llvm,
    Object,
    Executable,
    All,
};

enum class Parsed : unsigned char
{
    Run,
    Help,
    Invalid,
};

struct Options
{
    fs::path compiler;
    std::vector<fs::path> inputs;
    fs::path output;
    Emit emit = Emit::Executable;
    int optimization = 2;
    bool warnings = true;
    bool advisory = false;
    bool debugInfo = false;
};

void usage()
{
    std::println(
        "Usage: tesselate [options] <file.tsl | module.tslo>...\n\n"
        "Builds a program from source files and compiled modules. Imported\n"
        "source files are compiled too, unless a compiled module gives them.\n\n"
        "Options:\n"
        "  -o <path>          Output file (default: the first input name without extension)\n"
        "  -c                 Compile each source file to a module (.tslo) without linking\n"
        "  --emit=<kind>      exe, obj, llvm (LLVM IR), mlir (Tesselate dialect),\n"
        "                     llvm-mlir (LLVM dialect), tokens, ast, ast-dot, symbols,\n"
        "                     or all to keep every stage in files next to the output\n"
        "  -O0, -O1, -O2, -O3 Optimization level (default: -O2)\n"
        "  -g                 Keep source locations in the MLIR and LLVM IR stages and\n"
        "                     debug info for gdb or lldb in the program\n"
        "  -w                 Hide warnings\n"
        "  -Wall              Also warn about overloading, overriding and shadowing\n"
        "  -h, --help         Show this help"
    );
}

auto parseEmit(
    std::string_view kind
) -> std::optional<Emit>
{
    static constexpr std::array<std::pair<std::string_view, Emit>, 10> kinds{
        {
            {"tokens", Emit::Tokens},
            {"ast", Emit::Ast},
            {"ast-dot", Emit::AstDot},
            {"symbols", Emit::Symbols},
            {"mlir", Emit::Mlir},
            {"llvm-mlir", Emit::LowMlir},
            {"llvm", Emit::Llvm},
            {"obj", Emit::Object},
            {"exe", Emit::Executable},
            {"all", Emit::All},
        },
    };
    for (const auto& [name, emit] : kinds)
    {
        if (name == kind)
        {
            return emit;
        }
    }
    return std::nullopt;
}

auto isModuleFile(
    const fs::path& path
) -> bool
{
    return path.extension() == ".tslo";
}

auto checkInputs(
    const Options& options
) -> bool
{
    if (options.inputs.empty())
    {
        usage();
        return false;
    }
    const bool dump = options.emit <= Emit::Symbols;
    if (dump && options.inputs.size() != 1)
    {
        std::println(stderr, "tesselate: this output kind takes one source file");
        return false;
    }
    if ((dump || options.emit == Emit::Module) && std::ranges::any_of(options.inputs, isModuleFile))
    {
        std::println(stderr, "tesselate: this output kind takes source files only");
        return false;
    }
    if (options.emit == Emit::Module && options.inputs.size() > 1 && !options.output.empty())
    {
        std::println(stderr, "tesselate: -o takes one source file with -c");
        return false;
    }
    return true;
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
        else if (argument == "-c")
        {
            options.emit = Emit::Module;
        }
        else if (argument.starts_with("--emit="))
        {
            const std::optional<Emit> emit = parseEmit(argument.substr(7));
            if (!emit)
            {
                std::println(stderr, "tesselate: unknown output kind '{}'", argument.substr(7));
                return Parsed::Invalid;
            }
            options.emit = *emit;
        }
        else if (
            argument.size() == 3 && argument.starts_with("-O") && argument[2] >= '0' &&
            argument[2] <= '3')
        {
            options.optimization = argument[2] - '0';
        }
        else if (argument == "-g")
        {
            options.debugInfo = true;
        }
        else if (argument == "-w")
        {
            options.warnings = false;
        }
        else if (argument == "-Wall")
        {
            options.advisory = true;
        }
        else if (argument.starts_with('-'))
        {
            std::println(stderr, "tesselate: unknown option '{}'", argument);
            return Parsed::Invalid;
        }
        else
        {
            options.inputs.emplace_back(argument);
        }
    }
    if (!checkInputs(options))
    {
        return Parsed::Invalid;
    }
    if (options.output.empty() && options.emit < Emit::Object && options.emit != Emit::Module)
    {
        options.output = "/dev/stdout";
    }
    if (options.output.empty() && options.emit != Emit::Module)
    {
        options.output = options.inputs.front().stem();
        if (options.emit == Emit::Object)
        {
            options.output += ".o";
        }
    }
    return Parsed::Run;
}

auto writeText(
    const fs::path& output, const std::function<void(llvm::raw_ostream&)>& write
) -> int
{
    std::error_code code;
    llvm::raw_fd_ostream stream(output.string(), code, llvm::sys::fs::OF_Text);
    if (code)
    {
        std::println(stderr, "tesselate: cannot write '{}': {}", output.string(), code.message());
        return failureExitCode;
    }
    write(stream);
    return 0;
}

auto diagnosticOptions(
    const Options& options, bool failedImports
) -> DiagnosticOptions
{
    return {
        .warnings = options.warnings,
        .advisory = options.advisory,
        .failedImports = failedImports,
    };
}

void report(
    const Frontend& frontend, const DiagnosticOptions& options
)
{
    const std::string_view file = frontend.sources().file(0);
    for (const Diagnostic& diagnostic : frontend.diagnostics(options))
    {
        const std::string position =
            diagnostic.line == 0 ? "" : std::format("{}:{}:", diagnostic.line, diagnostic.column);
        std::println(
            stderr,
            "{}:{} {}: {}",
            file,
            position,
            diagnostic.error ? "error" : "warning",
            diagnostic.message
        );
    }
}

auto writeTokens(
    const fs::path& input, const fs::path& output
) -> int
{
    std::ifstream file(input);
    if (!file)
    {
        std::println(stderr, "tesselate: cannot open '{}'", input.string());
        return failureExitCode;
    }
    const std::string source(
        (std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>()
    );
    Arena arena;
    std::ofstream out(output);
    Lexer lexer(source.c_str(), arena);
    for (Token* token = lexer.nextToken(); token->type != TokenType::EndOfFile;
         token = lexer.nextToken())
    {
        std::println(
            out, "{}:{} {} '{}'", token->line, token->column, enumName(token->type), token->lexeme
        );
    }
    return 0;
}

auto dump(
    const Options& options
) -> int
{
    if (options.emit == Emit::Tokens)
    {
        return writeTokens(options.inputs.front(), options.output);
    }
    const fs::path& input = options.inputs.front();
    Arena arena;
    const Frontend frontend(input, arena);
    if (!frontend.opened())
    {
        std::println(stderr, "tesselate: cannot open '{}'", input.string());
        return failureExitCode;
    }
    if (options.emit == Emit::Ast)
    {
        TextASTWriter(options.output).write(frontend.rootParser().getASTRoot());
    }
    if (options.emit == Emit::AstDot)
    {
        DotASTWriter(options.output).write(frontend.rootParser().getASTRoot());
    }
    if (options.emit == Emit::Symbols && frontend.analyzer() != nullptr)
    {
        SymbolTableWriter(options.output).write(frontend.analyzer()->symbolTable());
    }
    const DiagnosticOptions shown = diagnosticOptions(options, true);
    report(frontend, shown);
    return frontend.succeeded(shown) ? 0 : failureExitCode;
}

auto withExtension(
    const fs::path& base, std::string_view extension
) -> fs::path
{
    return fs::path(base).concat(extension);
}

auto writeStages(
    const fs::path& input, const fs::path& base
) -> int
{
    Arena arena;
    const Frontend frontend(input, arena);
    if (!frontend.opened())
    {
        return 0;
    }
    TextASTWriter(withExtension(base, ".ast")).write(frontend.rootParser().getASTRoot());
    DotASTWriter(withExtension(base, ".dot")).write(frontend.rootParser().getASTRoot());
    if (frontend.analyzer() != nullptr)
    {
        SymbolTableWriter(withExtension(base, ".symbols"))
            .write(frontend.analyzer()->symbolTable());
    }
    return writeTokens(input, withExtension(base, ".tokens"));
}

auto stageOutput(
    const Options& options, Emit stage, std::string_view extension
) -> std::optional<fs::path>
{
    if (options.emit == stage)
    {
        return options.output;
    }
    if (options.emit == Emit::All)
    {
        return withExtension(options.output, extension);
    }
    return std::nullopt;
}

auto compileModule(
    const fs::path& input,
    mlir::MLIRContext& context,
    const Options& options,
    bool reportFailedImports,
    std::vector<fs::path>& imports
) -> mlir::OwningOpRef<mlir::ModuleOp>
{
    Arena arena;
    const Frontend frontend(input, arena);
    if (!frontend.opened())
    {
        std::println(stderr, "tesselate: cannot open '{}'", input.string());
        return {};
    }
    imports = frontend.imports();
    const DiagnosticOptions shown = diagnosticOptions(options, reportFailedImports);
    report(frontend, shown);
    if (!frontend.succeeded(shown))
    {
        return {};
    }
    mlir::OwningOpRef<mlir::ModuleOp> module = tesselate::generateModule(
        context,
        *frontend.program(),
        frontend.analyzer()->resolution(),
        frontend.sources(),
        frontend.rootParser().hasMain(),
        options.debugInfo
    );
    if (!module)
    {
        std::println(stderr, "tesselate: internal error while generating code");
        return {};
    }
    (*module)->setAttr(
        tesselate::sourceAttribute, mlir::StringAttr::get(&context, frontend.identity())
    );
    return module;
}

auto compileOnly(
    const Options& options
) -> int
{
    mlir::MLIRContext context;
    tesselate::loadDialects(context);
    bool failed = false;
    for (const fs::path& input : options.inputs)
    {
        std::vector<fs::path> imports;
        const mlir::OwningOpRef<mlir::ModuleOp> module =
            compileModule(input, context, options, true, imports);
        if (!module)
        {
            failed = true;
            continue;
        }
        const fs::path output =
            options.output.empty() ? fs::path(input.stem()).concat(".tslo") : options.output;
        std::string error;
        if (!tesselate::writeModule(*module, output, error))
        {
            std::println(stderr, "tesselate: {}", error);
            failed = true;
        }
    }
    return failed ? failureExitCode : 0;
}

auto loadProgram(
    const Options& options, mlir::MLIRContext& context
) -> mlir::OwningOpRef<mlir::ModuleOp>
{
    std::vector<mlir::OwningOpRef<mlir::ModuleOp>> modules;
    std::set<std::string, std::less<>> known;
    std::deque<fs::path> pending;
    bool failed = false;

    for (const fs::path& input : options.inputs)
    {
        if (!isModuleFile(input))
        {
            pending.push_back(input);
            continue;
        }
        std::string error;
        mlir::OwningOpRef<mlir::ModuleOp> module = tesselate::readModule(context, input, error);
        if (!module)
        {
            std::println(stderr, "tesselate: {}", error);
            failed = true;
            continue;
        }
        const auto source = (*module)->getAttrOfType<mlir::StringAttr>(tesselate::sourceAttribute);
        if (!source || !known.insert(source.str()).second)
        {
            std::println(
                stderr, "tesselate: '{}' repeats a module or was not made by -c", input.string()
            );
            failed = true;
            continue;
        }
        modules.push_back(std::move(module));
    }

    while (!pending.empty())
    {
        const fs::path input = pending.front();
        pending.pop_front();
        std::error_code ignored;
        if (!known.insert(fs::weakly_canonical(input, ignored).string()).second)
        {
            continue;
        }
        std::vector<fs::path> imports;
        mlir::OwningOpRef<mlir::ModuleOp> module =
            compileModule(input, context, options, false, imports);
        if (module)
        {
            modules.push_back(std::move(module));
        }
        else
        {
            failed = true;
        }
        pending.insert(pending.end(), imports.begin(), imports.end());
    }
    if (failed)
    {
        return {};
    }

    std::vector<std::string> errors;
    mlir::OwningOpRef<mlir::ModuleOp> program = tesselate::linkModules(context, modules, errors);
    for (const std::string& error : errors)
    {
        std::println(stderr, "tesselate: {}", error);
    }
    if (program && (options.emit == Emit::Executable || options.emit == Emit::All) &&
        (*program).lookupSymbol("main") == nullptr)
    {
        std::println(stderr, "tesselate: no module defines 'main'");
        return {};
    }
    return program;
}

auto build(
    const Options& options
) -> int
{
    if (options.emit == Emit::All)
    {
        for (const fs::path& input : options.inputs)
        {
            if (!isModuleFile(input) &&
                writeStages(input, options.output.parent_path() / input.stem()) != 0)
            {
                return failureExitCode;
            }
        }
    }
    mlir::MLIRContext context;
    tesselate::loadDialects(context);
    mlir::OwningOpRef<mlir::ModuleOp> module = loadProgram(options, context);
    if (!module)
    {
        return failureExitCode;
    }
    const auto printModule = [&](llvm::raw_ostream& out) -> void {
        module->print(out, mlir::OpPrintingFlags().enableDebugInfo(options.debugInfo, true));
    };
    if (const auto path = stageOutput(options, Emit::Mlir, ".mlir");
        path && writeText(*path, printModule) != 0)
    {
        return failureExitCode;
    }
    if (options.emit == Emit::Mlir)
    {
        return 0;
    }
    if (mlir::failed(tesselate::lowerToLLVMDialect(*module, options.debugInfo)))
    {
        std::println(stderr, "tesselate: internal error while lowering to LLVM");
        return failureExitCode;
    }
    if (const auto path = stageOutput(options, Emit::LowMlir, ".llvm.mlir");
        path && writeText(*path, printModule) != 0)
    {
        return failureExitCode;
    }
    if (options.emit == Emit::LowMlir)
    {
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
    const std::unique_ptr<llvm::Module> llvmModule =
        tesselate::translateToLLVMIR(*module, llvmContext);
    if (llvmModule == nullptr)
    {
        std::println(stderr, "tesselate: internal error while translating to LLVM IR");
        return failureExitCode;
    }
    target->configure(*llvmModule);
    target->optimize(*llvmModule, options.optimization);
    if (const auto path = stageOutput(options, Emit::Llvm, ".ll");
        path && writeText(*path, [&](llvm::raw_ostream& out) -> void {
                    llvmModule->print(out, nullptr);
                }) != 0)
    {
        return failureExitCode;
    }
    if (options.emit == Emit::Llvm)
    {
        return 0;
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
    const std::optional<fs::path> runtime = tesselate::findRuntimeLibrary(options.compiler);
    if (!runtime)
    {
        std::println(
            stderr,
            "tesselate: cannot find libtesselate_runtime.a next to the compiler or in ../lib"
        );
        return failureExitCode;
    }
    const bool linked = tesselate::linkExecutable(object, *runtime, options.output, error);
    if (options.emit != Emit::All)
    {
        std::error_code ignored;
        fs::remove(object, ignored);
    }
    if (!linked)
    {
        std::println(stderr, "tesselate: {}", error);
        return failureExitCode;
    }
    return 0;
}

auto run(
    const Options& options
) -> int
{
    if (options.emit <= Emit::Symbols)
    {
        return dump(options);
    }
    if (options.emit == Emit::Module)
    {
        return compileOnly(options);
    }
    return build(options);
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
            return run(options);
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
