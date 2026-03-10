#ifndef COMPILER_SEMANTIC_SYMBOLTABLE_HPP_
#define COMPILER_SEMANTIC_SYMBOLTABLE_HPP_

#include "Memory/Arena.hpp"
#include "Utils/Containers/HashTable.hpp"
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

enum class SymbolKind : uint8_t
{
    Variable  = 0,
    Parameter,
    Function,
    Class,
    Method,
    Property
};

static_assert(sizeof(SymbolKind) == 1, "SymbolKind must fit in 1 byte");

[[nodiscard]] constexpr auto symbolKindName(SymbolKind kind) noexcept -> std::string_view
{
    using std::literals::string_view_literals::operator""sv;
    switch (kind)
    {
        case SymbolKind::Variable:  return "variable"sv;
        case SymbolKind::Parameter: return "parameter"sv;
        case SymbolKind::Function:  return "function"sv;
        case SymbolKind::Class:     return "class"sv;
        case SymbolKind::Method:    return "method"sv;
        case SymbolKind::Property:  return "property"sv;
    }
    return "unknown"sv;
}

[[nodiscard]] constexpr auto enumName(SymbolKind kind) noexcept -> std::string_view { return symbolKindName(kind); }

enum class ScopeKind : uint8_t
{
    Global   = 0,
    Class,
    Function,
    Block
};

static_assert(sizeof(ScopeKind) == 1, "ScopeKind must fit in 1 byte");

enum class Visibility : uint8_t
{
    Public  = 0,
    Private = 1
};

static_assert(sizeof(Visibility) == 1, "Visibility must fit in 1 byte");

[[nodiscard]] constexpr auto visibilityName(Visibility vis) noexcept -> std::string_view
{
    using std::literals::string_view_literals::operator""sv;
    return (vis == Visibility::Private) ? "private"sv : "public"sv;
}

[[nodiscard]] constexpr auto enumName(Visibility vis) noexcept -> std::string_view { return visibilityName(vis); }

struct ParameterEntry
{
    std::string_view name;
    std::string_view type;
    size_t           line   = 0;
    size_t           column = 0;
    std::span<const int> dimensions;
};

struct ReferenceEntry
{
    size_t line   = 0;
    size_t column = 0;
    size_t length = 0;

    enum class Kind : uint8_t { Read, Write, Call, Declaration } kind = Kind::Read;
};

struct SymbolEntry
{
    std::string_view                name;
    std::string_view                type;
    SymbolKind                      kind       = SymbolKind::Variable;
    Visibility                      visibility = Visibility::Public;
    size_t                          line       = 0;
    size_t                          column     = 0;
    size_t                          length     = 0;
    bool                            isArray    = false;
    std::span<const int>            dimensions;
    std::string_view                returnType;
    std::span<const ParameterEntry> parameters;
    std::string_view                classOwner;
    std::vector<ReferenceEntry>     references;
};

struct FunctionEntry
{
    std::string_view                name;
    std::string_view                returnType;
    std::span<const ParameterEntry> parameters;
    size_t                          line           = 0;
    size_t                          column         = 0;
    size_t                          referenceCount = 0;
    Visibility                      visibility     = Visibility::Public;
};

struct ClassEntry
{
    std::string_view                             name;
    std::span<const std::string_view>            inherits;
    size_t                                       line           = 0;
    size_t                                       column         = 0;
    size_t                                       referenceCount = 0;
    HashTable<std::string_view, SymbolEntry *>   members;
    HashTable<std::string_view, FunctionEntry *> methods;
};

struct Scope
{
    std::string_view  name;
    ScopeKind         kind      = ScopeKind::Block;
    Scope            *parent    = nullptr;
    size_t            startLine = 0;
    size_t            endLine   = 0;

    std::vector<Scope *>                       children;
    HashTable<std::string_view, SymbolEntry *> symbols;
};

class SymbolTable
{
    public:
        explicit SymbolTable(Arena &arena);
        ~SymbolTable() = default;

        SymbolTable(const SymbolTable &) = delete;
        auto operator=(const SymbolTable &) -> SymbolTable & = delete;
        SymbolTable(SymbolTable &&) = delete;
        auto operator=(SymbolTable &&) -> SymbolTable & = delete;

        auto enterScope(std::string_view name, ScopeKind kind, size_t startLine = 0) -> Scope *;
        void exitScope(size_t endLine = 0);

        auto addSymbol(SymbolEntry *entry) -> bool;

        void addClass(ClassEntry *entry);
        void addFunction(FunctionEntry *entry);

        [[nodiscard]] auto lookupSymbol(std::string_view name, size_t line = 0) const -> SymbolEntry *;
        [[nodiscard]] static auto lookupSymbolInScope(std::string_view name, const Scope *scope) -> SymbolEntry *;
        [[nodiscard]] auto lookupClass(std::string_view name) const -> ClassEntry *;
        [[nodiscard]] auto lookupFunction(std::string_view name) const -> FunctionEntry *;

        void addReference(std::string_view name, size_t line, size_t column, size_t length,
                          ReferenceEntry::Kind kind) const;

        [[nodiscard]] auto getCurrentScope() const noexcept -> Scope * { return currentScope_; }
        [[nodiscard]] auto getGlobalScope()  const noexcept -> Scope * { return globalScope_;  }

        [[nodiscard]] auto getScopeAtLine(size_t line) const -> Scope *;

        [[nodiscard]] auto allClasses()   const noexcept -> std::span<ClassEntry * const>   { return classes_;   }
        [[nodiscard]] auto allFunctions() const noexcept -> std::span<FunctionEntry * const> { return functions_; }
        [[nodiscard]] auto allScopes()    const noexcept -> std::span<Scope * const>          { return allScopes_; }

        [[nodiscard]] auto arena() noexcept -> Arena & { return arena_; }

        void reset();

    private:
        Arena                                       &arena_;
        Scope                                       *globalScope_   = nullptr;
        Scope                                       *currentScope_  = nullptr;
        std::vector<Scope *>                         allScopes_;
        std::vector<ClassEntry *>                    classes_;
        std::vector<FunctionEntry *>                 functions_;
        HashTable<std::string_view, ClassEntry *>    classIndex_;
        HashTable<std::string_view, FunctionEntry *> functionIndex_;

        mutable size_t  scopeCacheLine_ = 0;
        mutable Scope  *scopeCache_     = nullptr;

        [[nodiscard]] auto makeScope(std::string_view name, ScopeKind kind, size_t startLine) -> Scope *;
};

static_assert(!std::is_copy_constructible_v<SymbolTable>, "SymbolTable must not be copy-constructible");
static_assert(!std::is_move_constructible_v<SymbolTable>, "SymbolTable must not be move-constructible");

#endif /* COMPILER_SEMANTIC_SYMBOLTABLE_HPP_ */
