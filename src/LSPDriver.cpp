#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/AST/JsonASTWriter.hpp"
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
};

} // namespace

[[nodiscard]] static auto isAdvisoryDiagnostic(
    SemanticErrorKind kind
) noexcept -> bool
{
    switch (kind)
    {
    case SemanticErrorKind::ShadowedInheritedMember:
    case SemanticErrorKind::ClassVariableShadowsMethod:
    case SemanticErrorKind::LocalVariableShadowsFunction:
    case SemanticErrorKind::LocalVariableShadowsClassMember:
    case SemanticErrorKind::OverloadedFunction:
    case SemanticErrorKind::OverriddenInheritedMethod:
        return true;
    default:
        return false;
    }
}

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

static auto parseSyntaxError(
    const std::string& errorLine, size_t& line, size_t& column, size_t& size, std::string& message
) -> bool
{
    const char* ptr = errorLine.c_str();

    if (std::strncmp(ptr, "Syntax error at line ", 21) != 0)
    {
        message = errorLine;
        line = 0;
        column = 0;
        size = 0;
        return false;
    }

    ptr += 21;

    char* end = nullptr;
    line = std::strtoul(ptr, &end, 10);
    if (end == ptr)
    {
        return false;
    }
    ptr = end;

    if (std::strncmp(ptr, ", column ", 9) != 0)
    {
        return false;
    }
    ptr += 9;

    column = std::strtoul(ptr, &end, 10);
    if (end == ptr)
    {
        return false;
    }
    ptr = end;

    if (std::strncmp(ptr, ", size ", 7) != 0)
    {
        return false;
    }
    ptr += 7;

    size = std::strtoul(ptr, &end, 10);
    if (end == ptr)
    {
        return false;
    }
    ptr = end;

    if (std::strncmp(ptr, ": ", 2) != 0)
    {
        return false;
    }
    ptr += 2;

    message = ptr;
    return true;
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
            param.line,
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
    for (const auto [idx, ref] : std::views::enumerate(refs))
    {
        if (idx != 0)
        {
            std::cout << ",";
        }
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
    const std::vector<std::string>& errorList
)
{
    std::cout << "\"syntaxErrors\":[";
    for (const auto [idx, line] : std::views::enumerate(errorList))
    {
        if (idx != 0)
        {
            std::cout << ",";
        }
        size_t errorLine = 0;
        size_t errorColumn = 0;
        size_t errorSize = 0;
        std::string errorMessage;

        if (parseSyntaxError(line, errorLine, errorColumn, errorSize, errorMessage))
        {
            std::cout << std::format(
                R"({{"message":"{}","line":{},"column":{},"length":{}}})",
                utils::str::toEscapedJson(errorMessage),
                errorLine,
                errorColumn,
                errorSize
            );
        }
        else
        {
            std::cout << std::format(R"({{"message":"{}"}})", utils::str::toEscapedJson(line));
        }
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
    const SemanticAnalyzer& analyzer, const DriverOptions& options
)
{
    std::cout << "\"semanticErrors\":[";
    bool first = true;
    for (const SemanticError& err : analyzer.errors())
    {
        if (!options.includeAdvisoryDiagnostics && isAdvisoryDiagnostic(err.kind))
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
        if (scope == nullptr)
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
    const SemanticAnalyzer& analyzer
)
{
    const auto scopes = analyzer.symbolTable().allScopes();
    std::cout << "\"symbols\":[";
    bool first = true;
    for (const auto [scopeId, scope] : std::views::enumerate(scopes))
    {
        if (scope == nullptr)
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
                sym->line,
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
        memberSym.line,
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
        method.line,
        method.column,
        method.referenceCount
    );
    outputParamsArray(method.parameters);
    std::cout << "}";
}

static void outputClassObject(
    const ClassEntry& cls
)
{
    std::cout << std::format(
        R"({{"name":"{}","line":{},"column":{},"referenceCount":{},"inherits":[)",
        utils::str::toEscapedJson(cls.name),
        cls.line,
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

    std::cout << "]}";
}

static void outputClassesArray(
    const SemanticAnalyzer& analyzer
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
        outputClassObject(*cls);
    }
    std::cout << "]";
}

static void outputFunctionObject(
    const FunctionEntry& func
)
{
    std::cout << std::format(
        R"({{"name":"{}","returnType":"{}","line":{},"column":{},"visibility":"{}","referenceCount":{},)",
        utils::str::toEscapedJson(func.name),
        utils::str::toEscapedJson(func.returnType),
        func.line,
        func.column,
        utils::str::toEscapedJson(utils::enums::name(func.visibility)),
        func.referenceCount
    );
    outputParamsArray(func.parameters);
    std::cout << "}";
}

static void outputFunctionsArray(
    const SemanticAnalyzer& analyzer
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
        outputFunctionObject(*func);
    }
    std::cout << "]";
}

static void outputJSON(
    const std::string& source, const DriverOptions& options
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

    Lexer parserLexer(source.c_str(), arena);
    std::vector<std::string> errorList;
    Parser parser(parserLexer, arena, &errorList);
    parser.parse();
    ASTNode* ast = parser.getASTRoot();

    const SemanticAnalyzer analyzer(ast, arena);

    std::cout << "{";
    outputTokensArray(tokens);
    std::cout << ",";
    outputLexingErrorsArray(tokens);
    std::cout << ",";
    outputSyntaxErrorsArray(errorList);
    std::cout << ",";
    outputAstField(ast);
    std::cout << ",";
    outputSemanticErrorsArray(analyzer, options);
    std::cout << ",";
    outputScopesArray(analyzer);
    std::cout << ",";
    outputSymbolsArray(analyzer);
    std::cout << ",";
    outputClassesArray(analyzer);
    std::cout << ",";
    outputFunctionsArray(analyzer);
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
            R"({{"error":"Usage: {} <file.src> [--suppress-advisory-diagnostics]"}})",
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
    outputJSON(source, options);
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
