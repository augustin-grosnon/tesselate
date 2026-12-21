#ifndef TESSELATE_SEMANTIC_SYMBOLTABLE_HPP
#define TESSELATE_SEMANTIC_SYMBOLTABLE_HPP

#include "tesselate/Memory/Arena.hpp"
#include "tesselate/Utils/Containers/HashTable.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

enum class SymbolKind : uint8_t
{
    Variable = 0,
    Parameter,
    Function,
    Class,
    Method,
    Property,
};

static_assert(sizeof(SymbolKind) == 1, "SymbolKind must fit in 1 byte");
static_assert(
    std::is_same_v<std::underlying_type_t<SymbolKind>, uint8_t>,
    "SymbolKind underlying type must be uint8_t"
);
static_assert(static_cast<uint8_t>(SymbolKind::Variable) == 0, "SymbolKind must start at 0");

[[nodiscard]] constexpr auto enumName(
    SymbolKind kind
) noexcept -> std::string_view
{
    using std::literals::string_view_literals::operator""sv;
    switch (kind)
    {
    case SymbolKind::Variable:
        return "variable"sv;
    case SymbolKind::Parameter:
        return "parameter"sv;
    case SymbolKind::Function:
        return "function"sv;
    case SymbolKind::Class:
        return "class"sv;
    case SymbolKind::Method:
        return "method"sv;
    case SymbolKind::Property:
        return "property"sv;
    }
    return "unknown"sv;
}

enum class ScopeKind : uint8_t
{
    Global = 0,
    Class,
    Function,
    Block,
};

static_assert(sizeof(ScopeKind) == 1, "ScopeKind must fit in 1 byte");
static_assert(
    std::is_same_v<std::underlying_type_t<ScopeKind>, uint8_t>,
    "ScopeKind underlying type must be uint8_t"
);
static_assert(static_cast<uint8_t>(ScopeKind::Global) == 0, "ScopeKind must start at 0");

[[nodiscard]] constexpr auto enumName(
    ScopeKind kind
) noexcept -> std::string_view
{
    using std::literals::string_view_literals::operator""sv;
    switch (kind)
    {
    case ScopeKind::Global:
        return "global"sv;
    case ScopeKind::Class:
        return "class"sv;
    case ScopeKind::Function:
        return "function"sv;
    case ScopeKind::Block:
        return "block"sv;
    }
    return "block"sv;
}

enum class Visibility : uint8_t
{
    Public = 0,
    Private = 1,
};

static_assert(sizeof(Visibility) == 1, "Visibility must fit in 1 byte");
static_assert(
    std::is_same_v<std::underlying_type_t<Visibility>, uint8_t>,
    "Visibility underlying type must be uint8_t"
);
static_assert(static_cast<uint8_t>(Visibility::Public) == 0, "Visibility::Public must remain 0");
static_assert(static_cast<uint8_t>(Visibility::Private) == 1, "Visibility::Private must remain 1");

[[nodiscard]] constexpr auto enumName(
    Visibility vis
) noexcept -> std::string_view
{
    using std::literals::string_view_literals::operator""sv;
    return (vis == Visibility::Private) ? "private"sv : "public"sv;
}

struct ParameterEntry
{
    std::string_view name;
    std::string_view type;
    size_t line = 0;
    size_t column = 0;
    std::span<const int> dimensions;
};

struct ReferenceEntry
{
    size_t line = 0;
    size_t column = 0;
    size_t length = 0;

    enum class Kind : uint8_t
    {
        Read,
        Write,
        Call,
        Declaration,
    } kind = Kind::Read;
};

[[nodiscard]] constexpr auto enumName(
    ReferenceEntry::Kind kind
) noexcept -> std::string_view
{
    using std::literals::string_view_literals::operator""sv;
    switch (kind)
    {
    case ReferenceEntry::Kind::Read:
        return "read"sv;
    case ReferenceEntry::Kind::Write:
        return "write"sv;
    case ReferenceEntry::Kind::Call:
        return "call"sv;
    case ReferenceEntry::Kind::Declaration:
        return "declaration"sv;
    }
    return "read"sv;
}

[[nodiscard]] inline auto callableSymbol(
    std::string_view owner, std::string_view name, std::span<const ParameterEntry> parameters
) -> std::string
{
    std::string symbol;
    if (!owner.empty())
    {
        symbol += owner;
        symbol += '.';
    }
    symbol += name;
    symbol += '(';
    for (size_t i = 0; i < parameters.size(); ++i)
    {
        if (i > 0)
        {
            symbol += ',';
        }
        symbol += parameters[i].type;
        for (size_t d = 0; d < parameters[i].dimensions.size(); ++d)
        {
            symbol += "[]";
        }
    }
    symbol += ')';
    return symbol;
}

struct SymbolEntry
{
    std::string_view name;
    std::string_view type;
    SymbolKind kind = SymbolKind::Variable;
    Visibility visibility = Visibility::Public;
    size_t line = 0;
    size_t column = 0;
    size_t length = 0;
    bool isArray = false;
    std::span<const int> dimensions;
    std::string_view returnType;
    std::span<const ParameterEntry> parameters;
    std::string_view classOwner;
    std::vector<ReferenceEntry> references;
};

struct FunctionEntry
{
    std::string_view name;
    std::string_view returnType;
    std::span<const ParameterEntry> parameters;
    size_t line = 0;
    size_t column = 0;
    size_t referenceCount = 0;
    Visibility visibility = Visibility::Public;
};

[[nodiscard]] inline auto signaturesMatch(
    const FunctionEntry& lhs, const FunctionEntry& rhs
) noexcept -> bool
{
    if (lhs.returnType != rhs.returnType || lhs.parameters.size() != rhs.parameters.size())
    {
        return false;
    }
    return std::ranges::all_of(
        std::views::zip(lhs.parameters, rhs.parameters), [](const auto& zipped) -> bool {
            const auto& [lp, rp] = zipped;
            return lp.type == rp.type && std::ranges::equal(lp.dimensions, rp.dimensions);
        }
    );
}

struct ClassEntry
{
    std::string_view name;
    std::span<const std::string_view> inherits;
    size_t line = 0;
    size_t column = 0;
    size_t referenceCount = 0;
    HashTable<std::string_view, SymbolEntry*> members;
    HashTable<std::string_view, FunctionEntry*> methods;
    std::vector<FunctionEntry*> overloadedMethods;
};

struct Scope
{
    std::string_view name;
    ScopeKind kind = ScopeKind::Block;
    Scope* parent = nullptr;
    size_t startLine = 0;
    size_t endLine = 0;

    std::vector<Scope*> children;
    HashTable<std::string_view, SymbolEntry*> symbols;
};

class SymbolTable
{
public:

    explicit SymbolTable(Arena& arena);
    ~SymbolTable() = default;
    SymbolTable(const SymbolTable&) = delete;
    auto operator=(const SymbolTable&) -> SymbolTable& = delete;
    SymbolTable(SymbolTable&&) = delete;
    auto operator=(SymbolTable&&) -> SymbolTable& = delete;

    auto enterScope(std::string_view name, ScopeKind kind, size_t startLine = 0) -> Scope*;
    void exitScope(size_t endLine = 0);

    auto addSymbol(SymbolEntry* entry) -> bool;

    void addClass(ClassEntry* entry);
    void addFunction(FunctionEntry* entry);

    [[nodiscard]] auto lookupSymbol(std::string_view name, size_t line = 0) const -> SymbolEntry*;
    [[nodiscard]] static auto lookupSymbolInScope(std::string_view name, const Scope* scope)
        -> SymbolEntry*;
    [[nodiscard]] auto lookupClass(std::string_view name) const -> ClassEntry*;
    [[nodiscard]] auto lookupFunction(std::string_view name) const -> FunctionEntry*;
    [[nodiscard]] auto ancestors(const ClassEntry& entry) const -> std::vector<const ClassEntry*>;
    [[nodiscard]] auto inheritsFrom(std::string_view child, std::string_view parent) const -> bool;
    void
    collectFunctionsByName(std::string_view name, std::vector<const FunctionEntry*>& out) const;

    void addReference(
        std::string_view name, size_t line, size_t column, size_t length, ReferenceEntry::Kind kind
    ) const;

    [[nodiscard]] auto getCurrentScope() const noexcept -> Scope*;
    [[nodiscard]] auto getGlobalScope() const noexcept -> Scope*;

    [[nodiscard]] auto getScopeAtLine(size_t line) const -> Scope*;

    [[nodiscard]] auto allClasses() const noexcept -> std::span<ClassEntry* const>;
    [[nodiscard]] auto allFunctions() const noexcept -> std::span<FunctionEntry* const>;
    [[nodiscard]] auto allScopes() const noexcept -> std::span<Scope* const>;

private:

    Arena& arena_;
    Scope* globalScope_ = nullptr;
    Scope* currentScope_ = nullptr;
    std::vector<Scope*> allScopes_;
    std::vector<ClassEntry*> classes_;
    std::vector<FunctionEntry*> functions_;
    std::vector<FunctionEntry*> overloadedFunctions_;
    HashTable<std::string_view, ClassEntry*> classIndex_;
    HashTable<std::string_view, FunctionEntry*> functionIndex_;

    mutable size_t scopeCacheLine_ = 0;
    mutable Scope* scopeCache_ = nullptr;

    [[nodiscard]] auto makeScope(std::string_view name, ScopeKind kind, size_t startLine) -> Scope*;
};

static_assert(
    !std::is_copy_constructible_v<SymbolTable>, "SymbolTable must not be copy-constructible"
);
static_assert(
    !std::is_move_constructible_v<SymbolTable>, "SymbolTable must not be move-constructible"
);

#endif // TESSELATE_SEMANTIC_SYMBOLTABLE_HPP
