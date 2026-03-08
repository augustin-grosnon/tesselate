#include "AST/ASTNode.hpp"
#include "AST/ASTWriter.hpp"
#include "Lexer/Lexer.hpp"
#include "Lexer/LexerErrorDescriptions.hpp"
#include "Lexer/Token.hpp"
#include "Lexer/TokenHelpers.hpp"
#include "Memory/Arena.hpp"
#include "Parser/Parser.hpp"
#include <algorithm>
#include <array>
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
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

static void escapeJsonString(std::ostream &out, std::span<const char> text)
{
    constexpr std::array<std::pair<char, const char*>, 7> escapes{{
        {'"', "\\\""}, {'\\', "\\\\"}, {'\b', "\\b"}, {'\f', "\\f"},
        {'\n', "\\n"}, {'\r', "\\r"}, {'\t', "\\t"}
    }};

    for (const char chr : text)
    {
        if (const auto *iter = std::ranges::find_if(escapes, [chr](const auto &p) -> auto { return p.first == chr; }); iter != escapes.end())
        {
            out << iter->second;
        }
        else if (static_cast<unsigned char>(chr) < 0x20)
        {
            constexpr auto hex = "0123456789abcdef";
            out << "\\u00" << hex[chr >> 4] << hex[chr & 0x0F];
        }
        else
        {
            out << chr;
        }
    }
}

static auto escapeJsonString(std::string_view text) -> std::string
{
    std::ostringstream out;
    escapeJsonString(out, std::span{text});
    return out.str();
}

static auto formatLexerErrorMessage(const Token *token) -> std::string
{
    const std::string_view lexeme{token->lexeme, token->length};
    const auto description = getErrorDescription(token->type);

    if (token->type == TokenType::InvalidChar && token->lexeme[0] == '\\')
    {
        return std::format(R"(Invalid identifier: \"{}\")", escapeJsonString(lexeme));
    }

    if (token->type == TokenType::UnterminatedBlockComment)
    {
        return std::string{description};
    }

    return std::format(R"({}: \"{}\")", description, escapeJsonString(lexeme));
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

static void outputJSON(const std::string &source)
{
    Arena arena;
    Lexer lexer(source.c_str(), arena);

    std::vector<Token*> tokens;
    while (true)
    {
        Token *token = lexer.nextToken();
        tokens.push_back(token);
        if (token->type == TokenType::EndOfFile)
        {
            break;
        }
    }

    std::cout << "{";

    std::cout << "\"tokens\":[";
    for (const auto [idx, token] : std::views::enumerate(tokens))
    {
        if (idx != 0) { std::cout << ","; }

        std::cout << std::format(R"({{"type":"{}","lexeme":")", tokenTypeToStringView(token->type));

        escapeJsonString(std::cout, std::span{token->lexeme, token->length});

        std::cout << std::format(R"(","line":{},"column":{},"length":{}}})", token->line, token->column, token->length);
    }
    std::cout << "],";

    std::cout << "\"lexingErrors\":[";
    for (const auto [idx, token] : tokens | std::views::filter([](Token *t) { return isErrorToken(t->type); }) | std::views::enumerate)
    {
        if (idx != 0) { std::cout << ","; }

        std::cout << std::format(R"({{"message":"{}","line":{},"column":{},"length":{}}})",
            formatLexerErrorMessage(token), token->line, token->column, token->length);
    }
    std::cout << "],";

    static constexpr char kTempBase[] = "/tmp/lsp_parser_temp";
    static constexpr char kTempJson[]  = "/tmp/lsp_parser_temp.json.temp";
    Lexer parserLexer(source.c_str(), arena);
    std::vector<std::string> errorList;
    Parser parser(parserLexer, arena, kTempBase, false, false, &errorList);
    parser.parse();
    ASTNode *ast = parser.getASTRoot();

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
                escapeJsonString(errorMessage), errorLine, errorColumn, errorSize);
        }
        else
        {
            std::cout << std::format(R"({{"message":"{}"}})", escapeJsonString(line));
        }
    }
    std::cout << "],";

    std::cout << "\"ast\":";
    if (ast != nullptr)
    {
        {
            JsonASTWriter astWriter(kTempJson);
            astWriter.write(ast);
        }

        std::ifstream astFile(static_cast<const char *>(kTempJson));
        if (astFile.is_open())
        {
            std::cout << astFile.rdbuf();
            astFile.close();
            std::error_code ec;
            fs::remove(kTempJson, ec);
        }
        else
        {
            std::cout << "null";
        }
    }
    else
    {
        std::cout << "null";
    }

    std::cout << "}" << '\n';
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
