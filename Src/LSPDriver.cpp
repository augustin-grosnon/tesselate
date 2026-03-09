#include "AST/ASTNode.hpp"
#include "AST/ASTWriter.hpp"
#include "Lexer/Lexer.hpp"
#include "Lexer/LexerErrorDescriptions.hpp"
#include "Lexer/Token.hpp"
#include "Lexer/TokenHelpers.hpp"
#include "Memory/Arena.hpp"
#include "Parser/Parser.hpp"
#include "Semantic/SemanticAnalyzer.hpp"
#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTable.hpp"
#include "Utils/Str/Str.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
#include <vector>

namespace fs = std::filesystem;

static auto formatLexerErrorMessage(const Token *token) -> std::string
{
    const std::string_view lexeme{token->lexeme, token->length};
    const auto description = getErrorDescription(token->type);

    if (token->type == TokenType::InvalidChar && token->lexeme[0] == '\\')
    {
        return std::format(R"(Invalid identifier: \"{}\")", utils::str::toEscapedJson(lexeme));
    }

    if (token->type == TokenType::UnterminatedBlockComment)
    {
        return std::string{description};
    }

    return std::format(R"({}: \"{}\")", description, utils::str::toEscapedJson(lexeme));
}

static auto parseSyntaxError(const std::string &errorLine, size_t &line, size_t &column, size_t &size, std::string &message) -> bool
{
    const char *ptr = errorLine.c_str();

    if (std::strncmp(ptr, "Syntax error at line ", 21) != 0)
    {
        message = errorLine;
        line = 0;
        column = 0;
        size = 0;
        return false;
    }

    ptr += 21;

    char *end = nullptr;
    line = std::strtoul(ptr, &end, 10);
    if (end == ptr) { return false; }
    ptr = end;

    if (std::strncmp(ptr, ", column ", 9) != 0) { return false; }
    ptr += 9;

    column = std::strtoul(ptr, &end, 10);
    if (end == ptr) { return false; }
    ptr = end;

    if (std::strncmp(ptr, ", size ", 7) != 0) { return false; }
    ptr += 7;

    size = std::strtoul(ptr, &end, 10);
    if (end == ptr) { return false; }
    ptr = end;

    if (std::strncmp(ptr, ": ", 2) != 0) { return false; }
    ptr += 2;

    message = ptr;
    return true;
}

static void outputCommaIfNeeded(bool &first)
{
    if (!first) { std::cout << ","; }
    first = false;
}

static void outputParamsArray(std::span<const ParameterEntry> params)
{
    std::cout << "\"params\":[";
    bool first = true;
    for (const ParameterEntry &param : params)
    {
        outputCommaIfNeeded(first);
        std::cout << std::format(R"({{"name":"{}","type":"{}"}})",
            utils::str::toEscapedJson(param.name),
            utils::str::toEscapedJson(utils::str::withDimensions(param.type, param.dimensions)));
    }
    std::cout << "]";
}

static void outputTokensArray(const std::vector<Token *> &tokens)
{
    std::cout << "\"tokens\":[";
    for (const auto [idx, token] : std::views::enumerate(tokens))
    {
        if (idx != 0) { std::cout << ","; }
        std::cout << std::format(R"({{"type":"{}","lexeme":")", tokenTypeToStringView(token->type));
        std::cout << utils::str::toEscapedJson(std::string_view{token->lexeme, token->length});
        std::cout << std::format(R"(","line":{},"column":{},"length":{}}})",
            token->line, token->column, token->length);
    }
    std::cout << "]";
}

static void outputLexingErrorsArray(const std::vector<Token *> &tokens)
{
    std::cout << "\"lexingErrors\":[";
    for (const auto [idx, token] : tokens | std::views::filter([](Token *t) { return isErrorToken(t->type); }) | std::views::enumerate)
    {
        if (idx != 0) { std::cout << ","; }
        std::cout << std::format(R"({{"message":"{}","line":{},"column":{},"length":{}}})",
            formatLexerErrorMessage(token), token->line, token->column, token->length);
    }
    std::cout << "]";
}

static void outputSyntaxErrorsArray(const std::vector<std::string> &errorList)
{
    std::cout << "\"syntaxErrors\":[";
    for (const auto [idx, line] : std::views::enumerate(errorList))
    {
        if (idx != 0) { std::cout << ","; }
        size_t errorLine = 0;
        size_t errorColumn = 0;
        size_t errorSize = 0;
        std::string errorMessage;

        if (parseSyntaxError(line, errorLine, errorColumn, errorSize, errorMessage))
        {
            std::cout << std::format(R"({{"message":"{}","line":{},"column":{},"length":{}}})",
                utils::str::toEscapedJson(errorMessage), errorLine, errorColumn, errorSize);
        }
        else
        {
            std::cout << std::format(R"({{"message":"{}"}})", utils::str::toEscapedJson(line));
        }
    }
    std::cout << "]";
}

static void outputAstField(ASTNode *ast)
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

    std::ifstream astFile(static_cast<const char *>(kTempJson));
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

static void outputSemanticErrorsArray(const SemanticAnalyzer &analyzer)
{
    std::cout << "\"semanticErrors\":[";
    bool first = true;
    for (const SemanticError &err : analyzer.errors())
    {
        outputCommaIfNeeded(first);
        const auto kindStr = semantic_error_literals::KIND_NAMES[static_cast<uint8_t>(err.kind)];
        const auto sevStr = semanticErrorSeverityName(err.severity);
        std::cout << std::format(R"({{"kind":"{}","severity":"{}","message":"{}","line":{},"column":{},"length":{}}})",
            utils::str::toEscapedJson(kindStr), utils::str::toEscapedJson(sevStr),
            utils::str::toEscapedJson(err.message),
            err.line, err.column, err.length);
    }
    std::cout << "]";
}

static void outputSymbolsArray(const SemanticAnalyzer &analyzer)
{
    std::cout << "\"symbols\":[";
    bool first = true;
    for (const Scope *scope : analyzer.symbolTable().allScopes())
    {
        if (scope == nullptr) { continue; }
        for (const auto [symName, sym] : scope->symbols)
        {
            if (sym == nullptr) { continue; }
            outputCommaIfNeeded(first);
            std::cout << std::format(
                R"({{"name":"{}","type":"{}","kind":"{}","visibility":"{}","line":{},"column":{},"scope":"{}"}})",
                utils::str::toEscapedJson(symName),
                utils::str::toEscapedJson(utils::str::withDimensions(sym->type, sym->dimensions)),
                utils::str::toEscapedJson(symbolKindName(sym->kind)),
                utils::str::toEscapedJson(visibilityName(sym->visibility)),
                sym->line, sym->column,
                utils::str::toEscapedJson(scope->name));
        }
    }
    std::cout << "]";
}

static void outputClassMemberObject(const SymbolEntry &memberSym, std::string_view memberName)
{
    std::cout << std::format(R"({{"name":"{}","type":"{}","visibility":"{}"}})",
        utils::str::toEscapedJson(memberName),
        utils::str::toEscapedJson(utils::str::withDimensions(memberSym.type, memberSym.dimensions)),
        utils::str::toEscapedJson(visibilityName(memberSym.visibility)));
}

static void outputClassMethodObject(const FunctionEntry &method, std::string_view methodName)
{
    std::cout << std::format(R"({{"name":"{}","returnType":"{}","visibility":"{}",)",
        utils::str::toEscapedJson(methodName),
        utils::str::toEscapedJson(method.returnType),
        utils::str::toEscapedJson(visibilityName(method.visibility)));
    outputParamsArray(method.parameters);
    std::cout << "}";
}

static void outputClassObject(const ClassEntry &cls)
{
    std::cout << std::format(R"({{"name":"{}","line":{},"column":{},"inherits":[)",
        utils::str::toEscapedJson(cls.name), cls.line, cls.column);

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
        if (memberSym == nullptr) { continue; }
        outputCommaIfNeeded(first);
        outputClassMemberObject(*memberSym, memberName);
    }

    std::cout << R"(],"methods":[)";
    first = true;
    for (const auto [methodName, method] : cls.methods)
    {
        if (method == nullptr) { continue; }
        outputCommaIfNeeded(first);
        outputClassMethodObject(*method, methodName);
    }

    std::cout << "]}";
}

static void outputClassesArray(const SemanticAnalyzer &analyzer)
{
    std::cout << "\"classes\":[";
    bool first = true;
    for (const ClassEntry *cls : analyzer.symbolTable().allClasses())
    {
        if (cls == nullptr) { continue; }
        outputCommaIfNeeded(first);
        outputClassObject(*cls);
    }
    std::cout << "]";
}

static void outputFunctionObject(const FunctionEntry &func)
{
    std::cout << std::format(R"({{"name":"{}","returnType":"{}","line":{},"column":{},"visibility":"{}",)",
        utils::str::toEscapedJson(func.name),
        utils::str::toEscapedJson(func.returnType),
        func.line, func.column,
        utils::str::toEscapedJson(visibilityName(func.visibility)));
    outputParamsArray(func.parameters);
    std::cout << "}";
}

static void outputFunctionsArray(const SemanticAnalyzer &analyzer)
{
    std::cout << "\"functions\":[";
    bool first = true;
    for (const FunctionEntry *func : analyzer.symbolTable().allFunctions())
    {
        if (func == nullptr) { continue; }
        outputCommaIfNeeded(first);
        outputFunctionObject(*func);
    }
    std::cout << "]";
}

static void outputJSON(const std::string &source)
{
    Arena arena;
    Lexer lexer(source.c_str(), arena);

    std::vector<Token *> tokens;
    while (true)
    {
        Token *token = lexer.nextToken();
        tokens.push_back(token);
        if (token->type == TokenType::EndOfFile) { break; }
    }

    Lexer parserLexer(source.c_str(), arena);
    std::vector<std::string> errorList;
    static constexpr char kTempBase[] = "/tmp/lsp_parser_temp";
    Parser parser(parserLexer, arena, kTempBase, false, false, &errorList);
    parser.parse();
    ASTNode *ast = parser.getASTRoot();

    SemanticAnalyzer analyzer(ast, arena);

    std::cout << "{";
    outputTokensArray(tokens);
    std::cout << ",";
    outputLexingErrorsArray(tokens);
    std::cout << ",";
    outputSyntaxErrorsArray(errorList);
    std::cout << ",";
    outputAstField(ast);
    std::cout << ",";
    outputSemanticErrorsArray(analyzer);
    std::cout << ",";
    outputSymbolsArray(analyzer);
    std::cout << ",";
    outputClassesArray(analyzer);
    std::cout << ",";
    outputFunctionsArray(analyzer);
    std::cout << "}\n";
}

auto main(int argc, char **argv) -> int
{
    if (argc != 2)
    {
        std::println(stderr, R"({{"error":"Usage: {} <file.src>"}})", argv[0]);
        return 1;
    }

    std::ifstream input(argv[1]);
    if (!input)
    {
        std::println(stderr, R"({{"error":"Cannot open file: {}"}})", argv[1]);
        return 1;
    }

    std::string source((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    outputJSON(source);
    return 0;
}
