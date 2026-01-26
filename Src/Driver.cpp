#include "Lexer.hpp"
#include "Parser.hpp"
#include "Arena.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

void ProcessFile(const fs::path &filePath, Arena &arena)
{
    std::ifstream input(filePath);
    if (not input) return;

    std::string source((std::istreambuf_iterator<char>(input)),
                        std::istreambuf_iterator<char>());

    Lexer lexer(source.c_str(), arena);
    std::vector<Token*> tokens;
    while (true)
    {
        Token* token = lexer.NextToken();
        tokens.push_back(token);
        if (token->type == TokenType::EndOfFile) break;
    }

    fs::path baseOut = filePath.parent_path().parent_path() / "OutParser" / filePath.stem();
    fs::create_directories(baseOut.parent_path());

    Parser parser(tokens, baseOut.string());
    parser.Parse();
}

int main()
{
    Arena arena;
    fs::path testDir = "Test/Src";

    for (const auto &entry : fs::directory_iterator(testDir))
    {
        if (entry.is_regular_file() and entry.path().extension() == ".src")
        {
            ProcessFile(entry.path(), arena);
        }
    }

    return 0;
}

// TODO: add error handling for nonexistent files and directories
