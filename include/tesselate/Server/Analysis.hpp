#ifndef TESSELATE_SERVER_ANALYSIS_HPP
#define TESSELATE_SERVER_ANALYSIS_HPP

#include "tesselate/Frontend/Frontend.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Memory/Arena.hpp"
#include "tesselate/Parser/Parser.hpp"
#include "tesselate/Semantic/SymbolTable.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

struct Position
{
    size_t line = 0;
    size_t column = 0;

    auto operator<=>(const Position&) const = default;
};

struct Declaration
{
    enum class Kind : uint8_t
    {
        Variable,
        Parameter,
        Property,
        Function,
        Method,
        Class,
        Module,
    };

    Kind kind = Kind::Variable;
    std::string_view name;
    Position position;
    size_t length = 0;
    const SymbolEntry* symbol = nullptr;
    const FunctionEntry* function = nullptr;
    const ClassEntry* owner = nullptr;
    const ClassEntry* type = nullptr;
    const Import* import = nullptr;
};

struct SourceFile
{
    std::filesystem::path location;
    std::filesystem::path canonical;
    std::string_view text;
    size_t firstLine = 1;
    std::vector<const Token*> tokens;
    std::vector<const Token*> code;
};

struct Occurrence
{
    const SourceFile* file = nullptr;
    const Token* token = nullptr;
    bool declaration = false;
    bool write = false;
    bool call = false;
};

struct Completion
{
    std::string label;
    std::string detail;
    std::string documentation;
    Declaration::Kind kind = Declaration::Kind::Variable;
    bool keyword = false;
    std::vector<std::string_view> parameters;
    std::optional<Position> replaceFrom;
};

struct Signature
{
    std::string label;
    std::vector<std::pair<size_t, size_t>> parameters;
};

struct SignatureHelp
{
    std::vector<Signature> signatures;
    size_t active = 0;
    size_t parameter = 0;
};

struct Outline
{
    std::string name;
    std::string detail;
    Declaration::Kind kind = Declaration::Kind::Function;
    size_t firstLine = 0;
    size_t lastLine = 0;
    Position position;
    size_t length = 0;
    std::vector<Outline> children;
};

struct Edit
{
    Position start;
    Position end;
    std::string text;
};

struct Fix
{
    std::string title;
    std::vector<Edit> edits;
    bool refactor = false;
};

struct Hint
{
    Position position;
    std::string label;
};

struct Fold
{
    size_t first = 0;
    size_t last = 0;
    std::string_view kind;
};

class Analysis
{
public:

    Analysis(const std::filesystem::path& path, const SourceReader& read);
    Analysis(const Analysis&) = delete;
    auto operator=(const Analysis&) -> Analysis& = delete;
    Analysis(Analysis&&) = delete;
    auto operator=(Analysis&&) -> Analysis& = delete;
    ~Analysis() = default;

    [[nodiscard]] auto frontend() const -> const Frontend&;
    [[nodiscard]] auto root() const -> const SourceFile&;
    [[nodiscard]] auto files() const -> const std::vector<SourceFile>&;
    [[nodiscard]] auto file(const std::filesystem::path& canonical) const -> const SourceFile*;
    [[nodiscard]] auto fileOf(size_t line) const -> const SourceFile&;

    [[nodiscard]] auto declarationAt(Position position) const -> std::optional<Declaration>;
    [[nodiscard]] auto declaredAt(Position position) const -> std::optional<Declaration>;
    [[nodiscard]] auto resolve(const SourceFile& file, size_t index) const
        -> std::optional<Declaration>;
    [[nodiscard]] auto occurrences(const Declaration& target) const -> std::vector<Occurrence>;
    [[nodiscard]] auto hover(const Declaration& target) const -> std::string;
    [[nodiscard]] auto complete(Position position) const -> std::vector<Completion>;
    [[nodiscard]] auto signatureHelp(Position position) const -> std::optional<SignatureHelp>;
    [[nodiscard]] auto outline() const -> std::vector<Outline>;
    [[nodiscard]] auto fixes(Position position, std::string_view message) const -> std::vector<Fix>;
    [[nodiscard]] auto refactors(Position start, Position end) const -> std::vector<Fix>;
    [[nodiscard]] auto documentation(const Declaration& target) const -> std::string;
    [[nodiscard]] auto declarations() const -> const std::map<Position, Declaration>&;
    [[nodiscard]] auto typeDeclaration(const Declaration& target) const
        -> std::optional<Declaration>;
    [[nodiscard]] auto supertypes(const Declaration& target) const -> std::vector<Declaration>;
    [[nodiscard]] auto subtypes(const Declaration& target) const -> std::vector<Declaration>;
    [[nodiscard]] auto implementations(const Declaration& target) const -> std::vector<Declaration>;
    [[nodiscard]] auto enclosing(size_t line) const -> std::optional<Declaration>;
    [[nodiscard]] auto calls(const Declaration& caller) const
        -> std::vector<std::pair<Declaration, const Token*>>;
    [[nodiscard]] auto extent(const Declaration& target) const -> std::pair<size_t, size_t>;
    [[nodiscard]] auto hints(size_t firstLine, size_t lastLine) const -> std::vector<Hint>;
    [[nodiscard]] auto folds() const -> std::vector<Fold>;
    [[nodiscard]] auto tokenLength(Position position) const -> size_t;
    [[nodiscard]] static auto signature(const Declaration& target) -> std::string;

private:

    struct Segment
    {
        std::string_view name;
        size_t index = 0;
        bool call = false;
    };

    std::unique_ptr<Arena> arena_;
    std::unique_ptr<Frontend> frontend_;
    std::vector<SourceFile> files_;
    std::map<Position, Declaration> declarations_;

    void index();
    void declare(const Declaration& declaration);
    [[nodiscard]] auto table() const -> const SymbolTable*;
    [[nodiscard]] static auto tokenAt(const SourceFile& file, Position position)
        -> std::optional<size_t>;
    [[nodiscard]] auto contextClass(size_t line) const -> const ClassEntry*;
    [[nodiscard]] auto
    member(const ClassEntry* cls, std::string_view name, bool call, size_t count) const
        -> std::optional<Declaration>;
    [[nodiscard]] auto unqualified(
        std::string_view name, size_t line, bool call, size_t count, bool typePosition
    ) const -> std::optional<Declaration>;
    [[nodiscard]] auto moduleAt(const SourceFile& file, size_t index) const
        -> std::optional<Declaration>;
    [[nodiscard]] auto receiver(const SourceFile& file, size_t dot) const -> const ClassEntry*;
    [[nodiscard]] auto typeOf(const Declaration& declaration) const -> const ClassEntry*;
    [[nodiscard]] auto overloads(const Declaration& target) const -> std::vector<Declaration>;
    [[nodiscard]] auto visibleNames(size_t line) const -> std::vector<Declaration>;
    [[nodiscard]] auto members(const ClassEntry* cls, const ClassEntry* context) const
        -> std::vector<Declaration>;
    [[nodiscard]] auto modules() const -> std::vector<std::string>;
    [[nodiscard]] auto text(Position start, Position end) const -> std::string_view;
    [[nodiscard]] auto uniqueName(size_t line) const -> std::string;
    [[nodiscard]] auto extractVariable(Position from, Position to) const -> std::optional<Fix>;
    [[nodiscard]] auto extractFunction(Position from, Position to) const -> std::optional<Fix>;
};

[[nodiscard]] auto declarationName(Declaration::Kind kind) -> std::string_view;

#endif // TESSELATE_SERVER_ANALYSIS_HPP
