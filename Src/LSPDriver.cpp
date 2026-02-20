#include "Lexer.hpp"
#include "ASTWriter.hpp"
#include "Arena.hpp"
#include "LexerErrorDescriptions.hpp"
#include "Parser.hpp"
#include "Token.hpp"
#include "TokenHelpers.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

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

static auto escapeJsonString(const std::string &text) -> std::string
{
    std::ostringstream out;
    escapeJsonString(out, std::span{text.data(), text.size()});
    return out.str();
}

static auto formatLexerErrorMessage(const Token *token) -> std::string
{
    std::string lexeme(token->lexeme, token->length);
    std::string description = getErrorDescription(token->type);

    if (token->type == TokenType::InvalidChar && token->lexeme[0] == '\\')
    {
        return "Invalid identifier: \\\"" + escapeJsonString(lexeme) + "\\\"";
    }

    if (token->type == TokenType::UnterminatedBlockComment)
    {
        return description;
    }

    return description + ": \\\"" + escapeJsonString(lexeme) + "\\\"";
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
    bool first = true;
    for (Token *token : tokens)
    {
        if (!first)
        {
            std::cout << ",";
        }
        first = false;

        std::cout << "{"
            << R"("type":")" << tokenTypeToStringView(token->type).str << "\","
            << R"("lexeme":")";

        escapeJsonString(std::cout, std::span{token->lexeme, token->length});

        std::cout << "\","
            << "\"line\":" << token->line << ","
            << "\"column\":" << token->column << ","
            << "\"length\":" << token->length
            << "}";
    }
    std::cout << "],";

    std::cout << "\"lexingErrors\":[";
    first = true;
    for (Token *token : tokens)
    {
        if (!isErrorToken(token->type)) { continue; }

        if (!first) { std::cout << ","; }
        first = false;

        std::cout << "{"
            << R"("message":")" << formatLexerErrorMessage(token) << "\","
            << "\"line\":" << token->line << ","
            << "\"column\":" << token->column << ","
            << "\"length\":" << token->length
            << "}";
    }
    std::cout << "],";

    std::ostringstream syntaxErrorStream;
    std::ostringstream derivationStream;

    std::string tempBase = "/tmp/lsp_parser_temp";
    Lexer parserLexer(source.c_str(), arena);
    std::shared_ptr<std::vector<std::string>> errorList = std::make_shared<std::vector<std::string>>();
    Parser parser(parserLexer, arena, tempBase, false, false, errorList);
    parser.parse();
    ASTNode *ast = parser.getASTRoot();

    std::cout << "\"syntaxErrors\":[";
    first = true;
    for (const std::string &line : *errorList)
    {
        if (!first)
        {
            std::cout << ",";
        }
        first = false;

        size_t errorLine = 0;
        size_t errorColumn = 0;
        size_t errorSize = 0;
        std::string errorMessage;

        if (parseSyntaxError(line, errorLine, errorColumn, errorSize, errorMessage))
        {
            std::cout << "{"
                << R"("message":")" << escapeJsonString(errorMessage) << "\","
                << "\"line\":" << errorLine << ","
                << "\"column\":" << errorColumn << ","
                << "\"length\":" << errorSize
                << "}";
        }
        else
        {
            std::cout << R"({"message":")" << escapeJsonString(line) << "\"}";
        }
    }
    std::cout << "],";

    std::cout << "\"ast\":";
    if (ast != nullptr)
    {
        {
            JsonASTWriter astWriter(tempBase + ".json.temp");
            astWriter.write(ast);
        }

        std::ifstream astFile(tempBase + ".json.temp");
        if (astFile.is_open())
        {
            std::cout << astFile.rdbuf();
            astFile.close();
            int _ = std::remove((tempBase + ".json.temp").c_str());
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
        std::cerr << R"({"error":"Usage: )" << argv[0] << " <file.src>\"}" << '\n';
        return 1;
    }

    std::ifstream input(argv[1]);
    if (!input)
    {
        std::cerr << R"({"error":"Cannot open file: )" << argv[1] << "\"}" << '\n';
        return 1;
    }

    std::string source((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());

    outputJSON(source);
    return 0;
}
