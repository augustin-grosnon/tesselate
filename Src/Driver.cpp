#include "Lexer.hpp"
#include "Parser.hpp"
#include "Arena.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <iostream>
#include <TokenHelpers.hpp>

namespace fs = std::filesystem;

void ProcessFile(const fs::path &filePath, Arena &arena)
{
    std::ifstream input(filePath);
    if (not input)
    {
        std::cerr << "Error: Could not open file: " << filePath << '\n';
        return;
    }

    std::cout << "Processing: " << filePath << '\n';

    std::string source((std::istreambuf_iterator<char>(input)),
                        std::istreambuf_iterator<char>());

    Lexer lexer(source.c_str(), arena);
    std::vector<Token*> tokens;
    while (true)
    {
        Token *token = lexer.nextToken();
        tokens.push_back(token);
        if (token->type == TokenType::EndOfFile) break;
    }

    fs::path outputDir = "Test/Output/Parser";
    fs::path relativePath = fs::relative(filePath.parent_path(), "Test/Src");
    fs::path outDir = outputDir / relativePath / filePath.stem();
    fs::create_directories(outDir.parent_path());

    Parser parser(tokens, outDir.string());
    parser.Parse();

    std::cout << "Output written to: " << outDir.string() << ".outderivation and .outsyntaxerrors\n\n";
}

void ProcessDirectory(const fs::path &dirPath, Arena &arena)
{
    for (const auto &entry : fs::recursive_directory_iterator(dirPath))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".src")
        {
            ProcessFile(entry.path(), arena);
        }
    }
}

int main(int argc, char *argv[])
{
    Arena arena;

    if (argc > 1)
    {
        for (int i = 1; i < argc; ++i)
        {
            fs::path path(argv[i]);

            if (fs::is_directory(path))
            {
                ProcessDirectory(path, arena);
            }
            else if (fs::is_regular_file(path))
            {
                ProcessFile(path, arena);
            }
            else
            {
                std::cerr << "Error: Invalid path: " << path << '\n';
            }
        }
    }
    else
    {
        fs::path testDir = "Test/Src/Parser";
        if (fs::exists(testDir) && fs::is_directory(testDir))
        {
            ProcessDirectory(testDir, arena);
        }
        else
        {
            std::cerr << "Error: Test directory not found: " << testDir << '\n';
            return 1;
        }
    }

    return 0;
}

// TODO: add error handling for nonexistent files and directories
