#include "tesselate/Frontend/Frontend.hpp"

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Frontend/SourceMap.hpp"
#include "tesselate/Lexer/Lexer.hpp"
#include "tesselate/Lexer/LexerErrorDescriptions.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Memory/Arena.hpp"
#include "tesselate/Parser/Parser.hpp"
#include "tesselate/Semantic/SemanticAnalyzer.hpp"
#include "tesselate/Semantic/SemanticError.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace
{

auto lexicalDiagnostic(
    const Token& token
) -> Diagnostic
{
    return Diagnostic{
        .line = token.line,
        .column = token.column,
        .error = true,
        .message = token.type == TokenType::UnterminatedBlockComment
                       ? std::string(getErrorDescription(token.type))
                       : std::format("{} '{}'", getErrorDescription(token.type), token.lexeme),
    };
}

auto modulePath(
    std::string_view module
) -> fs::path
{
    fs::path path;
    for (const auto part : std::views::split(module, '.'))
    {
        path /= std::string_view(part);
    }
    return path.concat(".tsl");
}

auto readFile(
    const fs::path& path
) -> std::optional<std::string>
{
    std::ifstream stream(path);
    if (!stream)
    {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

} // namespace

Frontend::Frontend(
    const fs::path& file, Arena& arena, fs::path location, Analysis analysis, SourceReader read
)
    : arena_(arena)
    , read_(read ? std::move(read) : SourceReader(readFile))
{
    if (location.empty())
    {
        location = file;
    }
    if (!load(file, file, std::move(location)))
    {
        return;
    }
    for (size_t i = 0; i < files_.size(); ++i)
    {
        loadImports(i);
    }
    merge();
    const bool clean = std::ranges::none_of(files_, &File::failed) && rootDiagnostics_.empty();
    if (clean || analysis == Analysis::Always)
    {
        analyzer_.emplace(program_, arena_);
        markFailedImports();
    }
}

auto Frontend::load(
    const fs::path& source, const fs::path& path, fs::path location
) -> bool
{
    std::optional<std::string> text = read_(source);
    if (!text)
    {
        return false;
    }
    File& file = files_.emplace_back();
    file.text = std::move(*text);
    std::error_code ignored;
    file.canonical = fs::weakly_canonical(location, ignored);
    file.path = path.lexically_normal();
    file.location = std::move(location);
    const size_t firstLine = sources_.add(file.path.string());
    file.lexer = std::make_unique<Lexer>(file.text.c_str(), arena_, firstLine);
    file.parser = std::make_unique<Parser>(*file.lexer, arena_);
    file.parser->parse();
    file.failed = !file.parser->lexicalErrors().empty() || !file.parser->parseErrors().empty() ||
                  static_cast<size_t>(std::ranges::count(file.text, '\n')) + 1 >= linesPerFile;
    return true;
}

void Frontend::loadImports(
    size_t index
)
{
    for (const Import& import : files_[index].parser->imports())
    {
        const fs::path relative = modulePath(import.module);
        const fs::path location = files_[index].location.parent_path() / relative;
        std::error_code ignored;
        const fs::path canonical = fs::weakly_canonical(location, ignored);
        if (std::ranges::contains(files_, canonical, &File::canonical))
        {
            continue;
        }
        if (load(location, files_[index].path.parent_path() / relative, location))
        {
            files_.back().rootImport = index == 0 ? &import : files_[index].rootImport;
            continue;
        }
        if (index == 0)
        {
            rootDiagnostics_.push_back(
                Diagnostic{
                    .line = import.name->line,
                    .column = import.name->column,
                    .length = import.module.size(),
                    .error = true,
                    .message = std::format(
                        "Cannot find module '{}' at '{}'", import.module, relative.string()
                    ),
                }
            );
        }
        else
        {
            files_[index].failed = true;
        }
    }
}

void Frontend::merge()
{
    auto* classes = arena_.create<ASTNode>(ASTNodeType::ClassList, arena_);
    auto* functions = arena_.create<ASTNode>(ASTNodeType::FuncDefList, arena_);
    const auto addAll = [&](const File& file) -> void {
        const auto parts = file.parser->getASTRoot()->getChildren();
        for (ASTNode* declaration : parts[0]->getChildren())
        {
            classes->addChild(declaration);
        }
        for (ASTNode* definition : parts[1]->getChildren())
        {
            functions->addChild(definition);
        }
    };
    for (const File& file : files_ | std::views::drop(1))
    {
        addAll(file);
    }
    addAll(files_.front());
    program_ = arena_.create<ASTNode>(ASTNodeType::Prog, arena_);
    program_->addChildren(
        classes, functions, files_.front().parser->getASTRoot()->getChildren()[2]
    );
}

void Frontend::markFailedImports()
{
    if (!analyzer_)
    {
        return;
    }
    for (const SemanticError& error : analyzer_->errors())
    {
        if (error.severity == SemanticErrorSeverity::Error && isImportedLine(error.line))
        {
            files_[error.line / linesPerFile].failed = true;
        }
    }
}

auto Frontend::opened() const -> bool
{
    return !files_.empty();
}

auto Frontend::rootParser() const -> const Parser&
{
    return *files_.front().parser;
}

auto Frontend::program() const -> ASTNode*
{
    return program_;
}

auto Frontend::analyzer() const -> const SemanticAnalyzer*
{
    return analyzer_ ? &*analyzer_ : nullptr;
}

auto Frontend::sources() const -> const SourceMap&
{
    return sources_;
}

auto Frontend::identity() const -> std::string
{
    return files_.front().canonical.string();
}

auto Frontend::imports() const -> std::vector<fs::path>
{
    return files_ | std::views::drop(1) | std::views::transform(&File::location) |
           std::ranges::to<std::vector>();
}

auto Frontend::location(
    size_t line
) const -> const fs::path&
{
    return files_.at(line / linesPerFile).location;
}

auto Frontend::loadedFiles() const -> std::vector<LoadedFile>
{
    std::vector<LoadedFile> loaded;
    for (const auto [index, file] : std::views::enumerate(files_))
    {
        loaded.push_back(
            LoadedFile{
                .location = file.location,
                .text = file.text,
                .firstLine = (static_cast<size_t>(index) * linesPerFile) + 1,
            }
        );
    }
    return loaded;
}

auto Frontend::importLocation(
    const Import& import
) const -> fs::path
{
    return files_.front().location.parent_path() / modulePath(import.module);
}

auto Frontend::diagnostics(
    const DiagnosticOptions& options
) const -> std::vector<Diagnostic>
{
    std::vector<Diagnostic> found = importDiagnostics(options.failedImports);
    const Parser& parser = rootParser();
    for (const Token* token : parser.lexicalErrors())
    {
        found.push_back(lexicalDiagnostic(*token));
    }
    for (const ParseError& error : parser.parseErrors())
    {
        found.push_back(
            Diagnostic{
                .line = error.line,
                .column = error.column,
                .error = true,
                .message = error.endOfFile
                               ? error.message
                               : std::format("{} (found '{}')", error.message, error.found),
            }
        );
    }
    if (analyzer_)
    {
        for (const SemanticError& error : analyzer_->errors())
        {
            const bool warning = error.severity != SemanticErrorSeverity::Error;
            if (isImportedLine(error.line) ||
                (warning && (!options.warnings || (isAdvisory(error.kind) && !options.advisory))))
            {
                continue;
            }
            found.push_back(
                Diagnostic{
                    .line = error.line,
                    .column = error.column,
                    .error = !warning,
                    .message = std::string(error.message),
                }
            );
        }
    }
    std::ranges::stable_sort(found, {}, [](const Diagnostic& d) -> std::tuple<size_t, size_t> {
        return {d.line, d.column};
    });
    const auto repeated = std::ranges::unique(found, {}, [](const Diagnostic& d) -> auto {
        return std::tie(d.line, d.column, d.error, d.message);
    });
    found.erase(repeated.begin(), repeated.end());
    return found;
}

auto Frontend::importDiagnostics(
    bool failedImports
) const -> std::vector<Diagnostic>
{
    std::vector<Diagnostic> found = rootDiagnostics_;
    if (!failedImports)
    {
        return found;
    }
    for (const File& file : files_ | std::views::drop(1) | std::views::filter(&File::failed))
    {
        found.push_back(
            Diagnostic{
                .line = file.rootImport->name->line,
                .column = file.rootImport->name->column,
                .length = file.rootImport->module.size(),
                .error = true,
                .message = std::format(
                    "Imported module '{}' has errors",
                    file.path.lexically_relative(files_.front().path.parent_path()).string()
                ),
            }
        );
    }
    return found;
}

auto Frontend::succeeded(
    const DiagnosticOptions& options
) const -> bool
{
    DiagnosticOptions all = options;
    all.failedImports = true;
    return analyzer_ && std::ranges::none_of(diagnostics(all), &Diagnostic::error);
}
