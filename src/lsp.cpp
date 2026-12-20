#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/AST/JsonASTWriter.hpp"
#include "tesselate/Frontend/Frontend.hpp"
#include "tesselate/Frontend/SourceMap.hpp"
#include "tesselate/Lexer/Lexer.hpp"
#include "tesselate/Lexer/LexerErrorDescriptions.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Lexer/TokenHelpers.hpp" // IWYU pragma: keep
#include "tesselate/Memory/Arena.hpp"
#include "tesselate/Parser/Parser.hpp"
#include "tesselate/Semantic/SemanticAnalyzer.hpp"
#include "tesselate/Semantic/SemanticError.hpp"
#include "tesselate/Semantic/SymbolTable.hpp"
#include "tesselate/Utils/Enum/Enum.hpp"
#include "tesselate/Utils/Str/Str.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <iterator>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace
{

struct DriverOptions
{
    bool includeAdvisoryDiagnostics = true;
    fs::path location;
};

} // namespace

static auto formatLexerErrorMessage(
    const Token* token
) -> std::string
{
    const auto description = getErrorDescription(token->type);

    if (token->type == TokenType::InvalidChar && token->lexeme[0] == '\\')
    {
        return std::format(
            R"(Invalid identifier: \"{}\")", utils::str::toEscapedJson(token->lexeme)
        );
    }

    if (token->type == TokenType::UnterminatedBlockComment)
    {
        return std::string{description};
    }

    return std::format(R"({}: \"{}\")", description, utils::str::toEscapedJson(token->lexeme));
}

static void outputCommaIfNeeded(
    bool& first
)
{
    if (!first)
    {
        std::cout << ",";
    }
    first = false;
}

static void outputFileField(
    const Frontend& frontend, size_t line
)
{
    if (isImportedLine(line))
    {
        std::cout << std::format(
            R"(,"file":"{}")",
            utils::str::toEscapedJson(fs::absolute(frontend.location(line)).string())
        );
    }
}

static void outputDimensionsArray(
    std::span<const int> dimensions
)
{
    std::cout << "\"dimensions\":[";
    for (const auto [idx, dim] : std::views::enumerate(dimensions))
    {
        if (idx != 0)
        {
            std::cout << ",";
        }
        std::cout << dim;
    }
    std::cout << "]";
}

static void outputParamsArray(
    std::span<const ParameterEntry> params
)
{
    std::cout << "\"params\":[";
    bool first = true;
    for (const ParameterEntry& param : params)
    {
        outputCommaIfNeeded(first);
        std::cout << std::format(
            R"({{"name":"{}","type":"{}","line":{},"column":{},)",
            utils::str::toEscapedJson(param.name),
            utils::str::toEscapedJson(param.type),
            localLine(param.line),
            param.column
        );
        outputDimensionsArray(param.dimensions);
        std::cout << "}";
    }
    std::cout << "]";
}

static void outputReferencesArray(
    std::span<const ReferenceEntry> refs
)
{
    std::cout << "\"references\":[";
    bool first = true;
    for (const ReferenceEntry& ref : refs)
    {
        if (isImportedLine(ref.line))
        {
            continue;
        }
        outputCommaIfNeeded(first);
        std::cout << std::format(
            R"({{"line":{},"column":{},"length":{},"kind":"{}"}})",
            ref.line,
            ref.column,
            ref.length,
            utils::str::toEscapedJson(enumName(ref.kind))
        );
    }
    std::cout << "]";
}

static void outputTokensArray(
    const std::vector<Token*>& tokens
)
{
    std::cout << "\"tokens\":[";
    for (const auto [idx, token] : std::views::enumerate(tokens))
    {
        if (idx != 0)
        {
            std::cout << ",";
        }
        std::cout << std::format(R"({{"type":"{}","lexeme":")", utils::enums::name(token->type));
        std::cout << utils::str::toEscapedJson(token->lexeme);
        std::cout << std::format(
            R"(","line":{},"column":{},"length":{}}})",
            token->line,
            token->column,
            token->lexeme.size()
        );
    }
    std::cout << "]";
}

static void outputLexingErrorsArray(
    const std::vector<Token*>& tokens
)
{
    std::cout << "\"lexingErrors\":[";
    for (const auto [idx, token] : tokens | std::views::filter([](Token* t) -> bool {
                                       return isErrorToken(t->type);
                                   }) | std::views::enumerate)
    {
        if (idx != 0)
        {
            std::cout << ",";
        }
        std::cout << std::format(
            R"({{"message":"{}","line":{},"column":{},"length":{}}})",
            formatLexerErrorMessage(token),
            token->line,
            token->column,
            token->lexeme.size()
        );
    }
    std::cout << "]";
}

static void outputSyntaxErrorsArray(
    std::span<const ParseError> errors
)
{
    std::cout << "\"syntaxErrors\":[";
    bool first = true;
    for (const ParseError& error : errors)
    {
        outputCommaIfNeeded(first);
        if (error.endOfFile)
        {
            std::cout << std::format(
                R"({{"message":"{}"}})",
                utils::str::toEscapedJson(
                    std::format("Syntax error at end of file: {}", error.message)
                )
            );
            continue;
        }
        std::cout << std::format(
            R"({{"message":"{}","line":{},"column":{},"length":{}}})",
            utils::str::toEscapedJson(
                std::format("{} (found: \"{}\")", error.message, error.found)
            ),
            error.line,
            error.column,
            error.length
        );
    }
    std::cout << "]";
}

static void outputAstField(
    ASTNode* ast
)
{
    static constexpr char kTempJson[] = "/tmp/lsp_parser_temp.json.temp";

    std::cout << "\"ast\":";
    if (ast == nullptr)
    {
        std::cout << "null";
        return;
    }

    {
        JsonASTWriter astWriter(kTempJson);
        astWriter.write(ast);
    }

    std::ifstream astFile(static_cast<const char*>(kTempJson));
    if (!astFile.is_open())
    {
        std::cout << "null";
        return;
    }

    std::cout << astFile.rdbuf();
    astFile.close();
    std::error_code ec;
    fs::remove(kTempJson, ec);
}

static void outputSemanticErrorsArray(
    const Frontend& frontend, const DriverOptions& options
)
{
    std::cout << "\"semanticErrors\":[";
    bool first = true;
    for (const Diagnostic& diagnostic : frontend.importDiagnostics(true))
    {
        outputCommaIfNeeded(first);
        std::cout << std::format(
            R"({{"kind":"ImportError","severity":"error","message":"{}","line":{},"column":{},"length":{}}})",
            utils::str::toEscapedJson(diagnostic.message),
            diagnostic.line,
            diagnostic.column,
            diagnostic.length
        );
    }
    for (const SemanticError& err : frontend.analyzer()->errors())
    {
        if (isImportedLine(err.line) ||
            (!options.includeAdvisoryDiagnostics && isAdvisory(err.kind)))
        {
            continue;
        }
        outputCommaIfNeeded(first);
        std::cout << std::format(
            R"({{"kind":"{}","severity":"{}","message":"{}","line":{},"column":{},"length":{}}})",
            utils::str::toEscapedJson(utils::enums::name(err.kind)),
            utils::str::toEscapedJson(utils::enums::name(err.severity)),
            utils::str::toEscapedJson(err.message),
            err.line,
            err.column,
            err.length
        );
    }
    std::cout << "]";
}

static void outputScopesArray(
    const SemanticAnalyzer& analyzer
)
{
    const auto scopes = analyzer.symbolTable().allScopes();
    std::unordered_map<const Scope*, size_t> scopeIds;
    scopeIds.reserve(scopes.size());

    for (const auto [idx, scope] : std::views::enumerate(scopes))
    {
        if (scope != nullptr)
        {
            scopeIds.emplace(scope, idx);
        }
    }

    std::cout << "\"scopes\":[";
    bool first = true;
    for (const auto [idx, scope] : std::views::enumerate(scopes))
    {
        if (scope == nullptr || isImportedLine(scope->startLine))
        {
            continue;
        }

        outputCommaIfNeeded(first);
        const size_t parentId = (scope->parent != nullptr && scopeIds.contains(scope->parent))
                                    ? scopeIds.at(scope->parent)
                                    : static_cast<size_t>(idx);

        std::cout << std::format(
            R"({{"id":{},"name":"{}","kind":"{}","startLine":{},"endLine":{},"parentId":{}}})",
            idx,
            utils::str::toEscapedJson(scope->name),
            utils::str::toEscapedJson(enumName(scope->kind)),
            scope->startLine,
            scope->endLine,
            parentId
        );
    }
    std::cout << "]";
}

static void outputSymbolsArray(
    const SemanticAnalyzer& analyzer, const Frontend& frontend
)
{
    const auto scopes = analyzer.symbolTable().allScopes();
    std::cout << "\"symbols\":[";
    bool first = true;
    for (const auto [scopeId, scope] : std::views::enumerate(scopes))
    {
        if (scope == nullptr || isImportedLine(scope->startLine))
        {
            continue;
        }
        for (const auto [symName, sym] : scope->symbols)
        {
            if (sym == nullptr)
            {
                continue;
            }
            outputCommaIfNeeded(first);
            std::cout << std::format(
                R"({{"name":"{}","type":"{}","kind":"{}","visibility":"{}","line":{},"column":{},"length":{},"scope":"{}","scopeId":{},"scopeKind":"{}","scopeStartLine":{},"scopeEndLine":{},"isArray":{},)",
                utils::str::toEscapedJson(symName),
                utils::str::toEscapedJson(sym->type),
                utils::str::toEscapedJson(utils::enums::name(sym->kind)),
                utils::str::toEscapedJson(utils::enums::name(sym->visibility)),
                localLine(sym->line),
                sym->column,
                sym->length,
                utils::str::toEscapedJson(scope->name),
                scopeId,
                utils::str::toEscapedJson(enumName(scope->kind)),
                scope->startLine,
                scope->endLine,
                sym->isArray ? "true" : "false"
            );
            outputDimensionsArray(sym->dimensions);
            std::cout << ",";
            outputReferencesArray(sym->references);

            if (!sym->returnType.empty())
            {
                std::cout << std::format(
                    R"(,"returnType":"{}")", utils::str::toEscapedJson(sym->returnType)
                );
            }
            if (!sym->parameters.empty())
            {
                std::cout << ",";
                outputParamsArray(sym->parameters);
            }
            if (!sym->classOwner.empty())
            {
                std::cout << std::format(
                    R"(,"classOwner":"{}")", utils::str::toEscapedJson(sym->classOwner)
                );
            }

            outputFileField(frontend, sym->line);
            std::cout << "}";
        }
    }
    std::cout << "]";
}

static void outputClassMemberObject(
    const SymbolEntry& memberSym, std::string_view memberName
)
{
    std::cout << std::format(
        R"({{"name":"{}","type":"{}","visibility":"{}","line":{},"column":{},"length":{},"isArray":{},)",
        utils::str::toEscapedJson(memberName),
        utils::str::toEscapedJson(memberSym.type),
        utils::str::toEscapedJson(utils::enums::name(memberSym.visibility)),
        localLine(memberSym.line),
        memberSym.column,
        memberSym.length,
        memberSym.isArray ? "true" : "false"
    );
    outputDimensionsArray(memberSym.dimensions);
    std::cout << "}";
}

static void outputClassMethodObject(
    const FunctionEntry& method, std::string_view methodName
)
{
    std::cout << std::format(
        R"({{"name":"{}","returnType":"{}","visibility":"{}","line":{},"column":{},"referenceCount":{},)",
        utils::str::toEscapedJson(methodName),
        utils::str::toEscapedJson(method.returnType),
        utils::str::toEscapedJson(utils::enums::name(method.visibility)),
        localLine(method.line),
        method.column,
        method.referenceCount
    );
    outputParamsArray(method.parameters);
    std::cout << "}";
}

static void outputClassObject(
    const ClassEntry& cls, const Frontend& frontend
)
{
    std::cout << std::format(
        R"({{"name":"{}","line":{},"column":{},"referenceCount":{},"inherits":[)",
        utils::str::toEscapedJson(cls.name),
        localLine(cls.line),
        cls.column,
        cls.referenceCount
    );

    bool first = true;
    for (const std::string_view parent : cls.inherits)
    {
        outputCommaIfNeeded(first);
        std::cout << std::format(R"("{}")", utils::str::toEscapedJson(parent));
    }

    std::cout << R"(],"members":[)";
    first = true;
    for (const auto [memberName, memberSym] : cls.members)
    {
        if (memberSym == nullptr)
        {
            continue;
        }
        outputCommaIfNeeded(first);
        outputClassMemberObject(*memberSym, memberName);
    }

    std::cout << R"(],"methods":[)";
    first = true;
    for (const auto [methodName, method] : cls.methods)
    {
        if (method == nullptr)
        {
            continue;
        }
        outputCommaIfNeeded(first);
        outputClassMethodObject(*method, methodName);
    }
    for (const FunctionEntry* method : cls.overloadedMethods)
    {
        if (method == nullptr)
        {
            continue;
        }
        outputCommaIfNeeded(first);
        outputClassMethodObject(*method, method->name);
    }

    std::cout << "]";
    outputFileField(frontend, cls.line);
    std::cout << "}";
}

static void outputClassesArray(
    const SemanticAnalyzer& analyzer, const Frontend& frontend
)
{
    std::cout << "\"classes\":[";
    bool first = true;
    for (const ClassEntry* cls : analyzer.symbolTable().allClasses())
    {
        if (cls == nullptr)
        {
            continue;
        }
        outputCommaIfNeeded(first);
        outputClassObject(*cls, frontend);
    }
    std::cout << "]";
}

static void outputFunctionObject(
    const FunctionEntry& func, const Frontend& frontend
)
{
    std::cout << std::format(
        R"({{"name":"{}","returnType":"{}","line":{},"column":{},"visibility":"{}","referenceCount":{},)",
        utils::str::toEscapedJson(func.name),
        utils::str::toEscapedJson(func.returnType),
        localLine(func.line),
        func.column,
        utils::str::toEscapedJson(utils::enums::name(func.visibility)),
        func.referenceCount
    );
    outputParamsArray(func.parameters);
    outputFileField(frontend, func.line);
    std::cout << "}";
}

static void outputImportsArray(
    const Frontend& frontend
)
{
    std::cout << "\"imports\":[";
    bool first = true;
    for (const Import& import : frontend.rootParser().imports())
    {
        outputCommaIfNeeded(first);
        std::cout << std::format(
            R"({{"module":"{}","line":{},"column":{},"length":{})",
            utils::str::toEscapedJson(import.module),
            import.name->line,
            import.name->column,
            import.module.size()
        );
        const fs::path location = frontend.importLocation(import);
        std::error_code ignored;
        if (fs::is_regular_file(location, ignored))
        {
            std::cout << std::format(
                R"(,"file":"{}")", utils::str::toEscapedJson(fs::absolute(location).string())
            );
        }
        std::cout << "}";
    }
    std::cout << "]";
}

static void outputFunctionsArray(
    const SemanticAnalyzer& analyzer, const Frontend& frontend
)
{
    std::cout << "\"functions\":[";
    bool first = true;
    for (const FunctionEntry* func : analyzer.symbolTable().allFunctions())
    {
        if (func == nullptr)
        {
            continue;
        }
        outputCommaIfNeeded(first);
        outputFunctionObject(*func, frontend);
    }
    std::cout << "]";
}

static void outputJSON(
    const fs::path& file, const std::string& source, const DriverOptions& options
)
{
    Arena arena;
    Lexer lexer(source.c_str(), arena);

    std::vector<Token*> tokens;
    while (true)
    {
        tokens.push_back(lexer.nextToken());
        if (tokens.back()->type == TokenType::EndOfFile)
        {
            break;
        }
    }

    const Frontend frontend(file, arena, options.location, Frontend::Analysis::Always);
    const Parser& parser = frontend.rootParser();
    ASTNode* ast = parser.getASTRoot();
    const SemanticAnalyzer& analyzer = *frontend.analyzer();

    std::cout << "{";
    outputTokensArray(tokens);
    std::cout << ",";
    outputLexingErrorsArray(tokens);
    std::cout << ",";
    outputSyntaxErrorsArray(parser.parseErrors());
    std::cout << ",";
    outputAstField(ast);
    std::cout << ",";
    outputSemanticErrorsArray(frontend, options);
    std::cout << ",";
    outputScopesArray(analyzer);
    std::cout << ",";
    outputSymbolsArray(analyzer, frontend);
    std::cout << ",";
    outputClassesArray(analyzer, frontend);
    std::cout << ",";
    outputFunctionsArray(analyzer, frontend);
    std::cout << ",";
    outputImportsArray(frontend);
    std::cout << "}\n";
}

namespace
{

auto run(
    int argc, char** argv
) -> int
{
    if (argc < 2)
    {
        std::println(
            stderr,
            R"({{"error":"Usage: {} <file.tsl> [--path <document path>] [--suppress-advisory-diagnostics]"}})",
            argv[0]
        );
        return 1;
    }

    DriverOptions options;
    for (int i = 2; i < argc; ++i)
    {
        const std::string_view arg = argv[i];
        if (arg == "--suppress-advisory-diagnostics")
        {
            options.includeAdvisoryDiagnostics = false;
            continue;
        }
        if (arg == "--path" && i + 1 < argc)
        {
            options.location = argv[++i];
            continue;
        }

        std::println(stderr, R"({{"error":"Unknown argument: {}"}})", argv[i]);
        return 1;
    }

    std::ifstream input(argv[1]);
    if (!input)
    {
        std::println(stderr, R"({{"error":"Cannot open file: {}"}})", argv[1]);
        return 1;
    }

    const std::string source(
        (std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>()
    );
    outputJSON(argv[1], source, options);
    return 0;
}

} // namespace

auto main(
    int argc, char** argv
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
