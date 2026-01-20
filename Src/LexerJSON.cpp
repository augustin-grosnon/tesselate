#include "Lexer.hpp"
#include "Arena.hpp"
#include "TokenHelpers.hpp"
#include "ErrorDescriptions.hpp"
#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <array>
#include <algorithm>
#include <span>
#include <ranges>

static void escapeJsonString(std::ostream &out, std::span<const char> text)
{
    constexpr std::array<std::pair<char, const char*>, 7> escapes{{
        {'"', "\\\""}, {'\\', "\\\\"}, {'\b', "\\b"}, {'\f', "\\f"},
        {'\n', "\\n"}, {'\r', "\\r"}, {'\t', "\\t"}
    }};

    for (const char c : text)
    {
        if (auto it = std::ranges::find_if(escapes, [c](const auto& p) { return p.first == c; });
            it != escapes.end())
            out << it->second;
        else if (static_cast<unsigned char>(c) < 0x20)
        {
            constexpr auto hex = "0123456789abcdef";
            out << "\\u00" << hex[c >> 4] << hex[c & 0x0F];
        }
        else
            out << c;
    }
}

static std::string escapeJsonString(const std::string &text)
{
    std::ostringstream out;
    escapeJsonString(out, std::span{text.data(), text.size()});
    return out.str();
}

static std::string formatErrorMessage(const Token *token)
{
    std::string lexeme(token->lexeme, token->length);
    std::string description = getErrorDescription(token->type);

    if (token->type == TokenType::InvalidChar and token->lexeme[0] == '\\')
    {
        return "Invalid identifier: \\\"" + escapeJsonString(lexeme) + "\\\"";
    }

    if (token->type == TokenType::UnterminatedBlockComment)
    {
        return description;
    }

    return description + ": \\\"" + escapeJsonString(lexeme) + "\\\"";
}

static void outputTokensArray(std::ostream &out, Lexer &lexer)
{
    bool first = true;

    while (true)
    {
        Token *token = lexer.nextToken();
        if (token->type == TokenType::EndOfFile) break;

        if (not first) out << ",";
        first = false;

        out << "{"
            << "\"type\":\"" << tokenTypeToString(token->type) << "\","
            << "\"lexeme\":\"";

        escapeJsonString(out, std::span{token->lexeme, token->length});

        out << "\","
            << "\"line\":" << token->line << ","
            << "\"column\":" << token->column << ","
            << "\"length\":" << token->length
            << "}";
    }
}

static void outputErrorsArray(std::ostream &out, Lexer &lexer)
{
    bool first = true;

    while (true)
    {
        Token *token = lexer.nextToken();
        if (token->type == TokenType::EndOfFile) break;

        if (not isErrorToken(token->type)) continue;

        if (not first) out << ",";
        first = false;

        out << "{"
            << "\"message\":\"" << formatErrorMessage(token) << "\","
            << "\"line\":" << token->line << ","
            << "\"column\":" << token->column << ","
            << "\"length\":" << token->length
            << "}";
    }
}

static void outputJSON(const std::string &source)
{
    Arena arena;

    std::cout << "{\"tokens\":[";

    Lexer tokenLexer(source.c_str(), arena);
    outputTokensArray(std::cout, tokenLexer);

    std::cout << "],\"errors\":[";

    Lexer errorLexer(source.c_str(), arena);
    outputErrorsArray(std::cout, errorLexer);

    std::cout << "]}" << std::endl;
}

int main(int argc, char **argv)
{
    if (argc != 2)
    {
        std::cerr << "{\"error\":\"Usage: " << argv[0] << " <file.src>\"}" << std::endl;
        return 1;
    }

    std::ifstream input(argv[1]);
    if (!input)
    {
        std::cerr << "{\"error\":\"Cannot open file: " << argv[1] << "\"}" << std::endl;
        return 1;
    }

    std::string source((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());

    outputJSON(source);
    return 0;
}
