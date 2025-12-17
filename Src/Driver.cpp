#include "Lexer.hpp"
#include "Arena.hpp"
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

std::string TokenTypeToString(TokenType type)
{
    switch (type)
    {
        case TokenType::Identifier: return "id";
        case TokenType::Integer: return "intnum";
        case TokenType::Float: return "floatnum";
        case TokenType::Fraction: return "fraction";
        case TokenType::Letter: return "letter";
        case TokenType::Digit: return "digit";
        case TokenType::NonZero: return "nonzero";

        case TokenType::Plus: return "plus";
        case TokenType::Minus: return "minus";
        case TokenType::Mult: return "mult";
        case TokenType::Div: return "div";
        case TokenType::Eq: return "eq";
        case TokenType::NotEq: return "noteq";
        case TokenType::Lt: return "lt";
        case TokenType::Leq: return "leq";
        case TokenType::Gt: return "gt";
        case TokenType::Geq: return "geq";
        case TokenType::Assign: return "assign";
        case TokenType::Arrow: return "arrow";
        case TokenType::OpenPar: return "openpar";
        case TokenType::ClosePar: return "closepar";
        case TokenType::OpenCubr: return "opencubr";
        case TokenType::CloseCubr: return "closecubr";
        case TokenType::OpenSqBr: return "opensqbr";
        case TokenType::CloseSqBr: return "closesqbr";
        case TokenType::Semi: return "semi";
        case TokenType::Comma: return "comma";
        case TokenType::Dot: return "dot";
        case TokenType::Colon: return "colon";

        case TokenType::Int: return "int";
        case TokenType::FloatKw: return "float";
        case TokenType::Void: return "void";
        case TokenType::Class: return "class";
        case TokenType::Self: return "self";
        case TokenType::Isa: return "isa";
        case TokenType::Implementation: return "implementation";
        case TokenType::While: return "while";
        case TokenType::If: return "if";
        case TokenType::Then: return "then";
        case TokenType::Else: return "else";
        case TokenType::And: return "and";
        case TokenType::Or: return "or";
        case TokenType::Not: return "not";
        case TokenType::Read: return "read";
        case TokenType::Write: return "write";
        case TokenType::Return: return "return";
        case TokenType::Local: return "local";
        case TokenType::Constructor: return "constructor";
        case TokenType::Attribute: return "attribute";
        case TokenType::Function: return "function";
        case TokenType::Public: return "public";
        case TokenType::Private: return "private";

        case TokenType::InlineComment: return "inlinecmt";
        case TokenType::BlockComment: return "blockcmt";

        case TokenType::EndOfFile: return "eof";

        case TokenType::InvalidChar: return "invalidchar";
        case TokenType::InvalidNum: return "invalidnum";
        case TokenType::InvalidId: return "invalidid";

        case TokenType::Unknown: return "unknown";
    }
    return "unknown";
}

std::string EscapeNewlines(const char *text, size_t length)
{
    std::string out;
    for (size_t i = 0; i < length; ++i)
    {
        if (text[i] == '\n') out += "\\n";
        else out += text[i];
    }
    return out;
}

static std::string EscapeString(const char *text, size_t length)
{
    std::string out;
    for (size_t i = 0; i < length; ++i)
    {
        switch (text[i])
        {
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\\': out += "\\\\"; break;
            case '"':  out += "\\\""; break;
            default:   out += text[i]; break;
        }
    }
    return out;
}

void ProcessFile(const fs::path &filePath, Arena &arena)
{
    std::ifstream input(filePath);
    if (!input) return;

    std::string source((std::istreambuf_iterator<char>(input)),
                        std::istreambuf_iterator<char>());

    Lexer lexer(source.c_str(), arena);

    fs::path tokensFile = filePath.parent_path().parent_path() / "OutLexTokens" / (filePath.stem().string() + ".outlextokens");
    fs::path errorsFile = filePath.parent_path().parent_path() / "OutLexErrors" / (filePath.stem().string() + ".outlexerrors");

    fs::create_directories(tokensFile.parent_path());
    fs::create_directories(errorsFile.parent_path());

    std::ofstream tokensOut(tokensFile, std::ios::trunc);
    std::ofstream errorsOut(errorsFile, std::ios::trunc);

    size_t currentLine = 0;
    bool firstInLine = true;

    while (true)
    {
        Token *token = lexer.NextToken();
        if (token->type == TokenType::EndOfFile) break;

        if (token->type == TokenType::InvalidChar)
            errorsOut << "Lexical error: Invalid character: \""
                      << std::string(token->lexeme, token->length)
                      << "\": line " << token->line << ".\n";
        else if (token->type == TokenType::InvalidNum)
            errorsOut << "Lexical error: Invalid number: \""
                      << std::string(token->lexeme, token->length)
                      << "\": line " << token->line << ".\n";
        else if (token->type == TokenType::InvalidId)
            errorsOut << "Lexical error: Invalid identifier: \""
                      << std::string(token->lexeme, token->length)
                      << "\": line " << token->line << ".\n";

        if (token->line != currentLine)
        {
            if (!firstInLine) tokensOut << "\n";
            currentLine = token->line;
            firstInLine = true;
        }

        if (!firstInLine) tokensOut << " ";

        std::string lex;
        lex.reserve(token->length);
        for (size_t i = 0; i < token->length; ++i)
        {
            if (token->lexeme[i] != '\r')
                lex += token->lexeme[i];
        }

        if (token->type == TokenType::BlockComment)
            lex = EscapeString(lex.c_str(), lex.size());

        tokensOut << "[" << TokenTypeToString(token->type)
                  << ", " << lex
                  << ", " << token->line
                  << "]";

        firstInLine = false;
    }

    tokensOut << "\n";
}

int main()
{
    Arena arena;
    fs::path testDir = "Test/Src";

    for (const auto &entry : fs::directory_iterator(testDir))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".src")
        {
            ProcessFile(entry.path(), arena);
        }
    }

    return 0;
}
