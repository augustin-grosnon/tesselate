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
#include <vector>

static void escapeJsonString(std::ostream &out, std::span<const char> text)
{
    constexpr std::array<std::pair<char, const char*>, 7> escapes{{
        {'"', "\\\""}, {'\\', "\\\\"}, {'\b', "\\b"}, {'\f', "\\f"},
        {'\n', "\\n"}, {'\r', "\\r"}, {'\t', "\\t"}
    }};

    for (const char c : text)
    {
        if (auto it = std::ranges::find_if(escapes, [c](const auto &p) { return p.first == c; }); it != escapes.end())
        {
            out << it->second;
        }
        else if (static_cast<unsigned char>(c) < 0x20)
        {
            constexpr auto hex = "0123456789abcdef";
            out << "\\u00" << hex[c >> 4] << hex[c & 0x0F];
        }
        else
        {
            out << c;
        }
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

static void outputJSON(const std::string &source)
{
    Arena arena;
    Lexer lexer(source.c_str(), arena, true);

    std::vector<Token*> tokens;
    for (Token *token : lexer)
    {
        tokens.push_back(token);
    }

    std::cout << "{\"tokens\":[";

    bool first = true;
    for (Token *token : tokens)
    {
        if (not first) std::cout << ",";
        first = false;

        std::cout << "{"
            << "\"type\":\"" << tokenTypeToStringView(token->type).str << "\","
            << "\"lexeme\":\"";

        escapeJsonString(std::cout, std::span{token->lexeme, token->length});

        std::cout << "\","
            << "\"line\":" << token->line << ","
            << "\"column\":" << token->column << ","
            << "\"length\":" << token->length
            << "}";
    }

    std::cout << "],\"errors\":[";

    first = true;
    for (Token *token : tokens)
    {
        if (not isErrorToken(token->type)) continue;

        if (not first) std::cout << ",";
        first = false;

        std::cout << "{"
            << "\"message\":\"" << formatErrorMessage(token) << "\","
            << "\"line\":" << token->line << ","
            << "\"column\":" << token->column << ","
            << "\"length\":" << token->length
            << "}";
    }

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
