#ifndef TESSELATE_FRONTEND_FRONTEND_HPP
#define TESSELATE_FRONTEND_FRONTEND_HPP

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Frontend/SourceMap.hpp"
#include "tesselate/Lexer/Lexer.hpp"
#include "tesselate/Memory/Arena.hpp"
#include "tesselate/Parser/Parser.hpp"
#include "tesselate/Semantic/SemanticAnalyzer.hpp"

#include <cstddef>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct Diagnostic
{
    size_t line = 0;
    size_t column = 0;
    size_t length = 0;
    bool error = true;
    std::string message;
};

struct DiagnosticOptions
{
    bool warnings = true;
    bool advisory = false;
    bool failedImports = true;
};

using SourceReader = std::function<std::optional<std::string>(const std::filesystem::path&)>;

struct LoadedFile
{
    std::filesystem::path location;
    const std::string& text;
    size_t firstLine = 1;
};

class Frontend
{
public:

    enum class Analysis : unsigned char
    {
        WhenClean,
        Always,
    };

    Frontend(
        const std::filesystem::path& file,
        Arena& arena,
        std::filesystem::path location = {},
        Analysis analysis = Analysis::WhenClean,
        SourceReader read = {}
    );
    Frontend(const Frontend&) = delete;
    auto operator=(const Frontend&) -> Frontend& = delete;
    Frontend(Frontend&&) = delete;
    auto operator=(Frontend&&) -> Frontend& = delete;
    ~Frontend() = default;

    [[nodiscard]] auto opened() const -> bool;
    [[nodiscard]] auto rootParser() const -> const Parser&;
    [[nodiscard]] auto program() const -> ASTNode*;
    [[nodiscard]] auto analyzer() const -> const SemanticAnalyzer*;
    [[nodiscard]] auto sources() const -> const SourceMap&;
    [[nodiscard]] auto identity() const -> std::string;
    [[nodiscard]] auto imports() const -> std::vector<std::filesystem::path>;
    [[nodiscard]] auto location(size_t line) const -> const std::filesystem::path&;
    [[nodiscard]] auto loadedFiles() const -> std::vector<LoadedFile>;
    [[nodiscard]] auto importLocation(const Import& import) const -> std::filesystem::path;
    [[nodiscard]] auto diagnostics(const DiagnosticOptions& options) const
        -> std::vector<Diagnostic>;
    [[nodiscard]] auto importDiagnostics(bool failedImports) const -> std::vector<Diagnostic>;
    [[nodiscard]] auto succeeded(const DiagnosticOptions& options) const -> bool;

private:

    struct File
    {
        std::filesystem::path path;
        std::filesystem::path location;
        std::filesystem::path canonical;
        std::string text;
        std::unique_ptr<Lexer> lexer;
        std::unique_ptr<Parser> parser;
        const Import* rootImport = nullptr;
        bool failed = false;
    };

    Arena& arena_;
    SourceReader read_;
    std::deque<File> files_;
    SourceMap sources_;
    std::vector<Diagnostic> rootDiagnostics_;
    ASTNode* program_ = nullptr;
    std::optional<SemanticAnalyzer> analyzer_;

    auto load(
        const std::filesystem::path& source,
        const std::filesystem::path& path,
        std::filesystem::path location
    ) -> bool;
    void loadImports(size_t index);
    void merge();
    void markFailedImports();
};

#endif // TESSELATE_FRONTEND_FRONTEND_HPP
