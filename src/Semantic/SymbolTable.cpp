#include "tesselate/Semantic/SymbolTable.hpp"

#include "tesselate/Memory/Arena.hpp"

#include <cassert>
#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

SymbolTable::SymbolTable(
    Arena& arena
)
    : arena_(arena)
{
    globalScope_ = makeScope("global", ScopeKind::Global, 0);
    currentScope_ = globalScope_;
    assert(globalScope_ != nullptr && "SymbolTable must create a global scope at construction");
    assert(
        currentScope_ == globalScope_ && "SymbolTable current scope must start at the global scope"
    );
}

auto SymbolTable::makeScope(
    std::string_view name, ScopeKind kind, size_t startLine
) -> Scope*
{
    auto* scope = arena_.create<Scope>();
    assert(scope != nullptr && "SymbolTable scope allocation must succeed");
    scope->name = arena_.copyStr(name);
    scope->kind = kind;
    scope->startLine = startLine;
    allScopes_.push_back(scope);
    return scope;
}

auto SymbolTable::enterScope(
    std::string_view name, ScopeKind kind, size_t startLine
) -> Scope*
{
    assert(
        currentScope_ != nullptr &&
        "SymbolTable must have a current scope before entering a child scope"
    );
    Scope* scope = makeScope(name, kind, startLine);
    scope->parent = currentScope_;
    currentScope_->children.push_back(scope);
    currentScope_ = scope;
    return scope;
}

void SymbolTable::exitScope(
    size_t endLine
)
{
    assert(currentScope_ != nullptr && "SymbolTable must have a current scope before exiting");
    if (currentScope_->endLine == 0)
    {
        currentScope_->endLine = endLine;
    }
    assert(
        (currentScope_->parent != nullptr || currentScope_ == globalScope_) &&
        "SymbolTable scope chain must remain rooted at the global scope"
    );
    if (currentScope_->parent != nullptr)
    {
        currentScope_ = currentScope_->parent;
    }
}

auto SymbolTable::addSymbol(
    SymbolEntry* entry
) -> bool
{
    assert(
        currentScope_ != nullptr && "SymbolTable must have a current scope before adding symbols"
    );
    assert(entry != nullptr && "SymbolTable::addSymbol requires a valid symbol entry");
    assert(
        (!entry->isArray || !entry->dimensions.empty()) &&
        "Array symbols must carry at least one dimension"
    );
#ifndef HASHTABLE_USE_STD
    auto [_, inserted] = currentScope_->symbols.emplace(entry->name, entry);
    return inserted;
#else
    auto [_, inserted] = currentScope_->symbols.emplace(entry->name, entry);
    if (!inserted)
    {
        return false;
    }
#endif // HASHTABLE_USE_STD
    return true;
}

void SymbolTable::addClass(
    ClassEntry* entry
)
{
    assert(entry != nullptr && "SymbolTable::addClass requires a valid class entry");
    assert(!entry->name.empty() && "SymbolTable classes must have a non-empty name");
    classes_.push_back(entry);
#ifndef HASHTABLE_USE_STD
    classIndex_.insertOrAssign(entry->name, entry);
#else
    classIndex_[entry->name] = entry;
#endif // HASHTABLE_USE_STD
}

void SymbolTable::addFunction(
    FunctionEntry* entry
)
{
    assert(entry != nullptr && "SymbolTable::addFunction requires a valid function entry");
    assert(!entry->name.empty() && "SymbolTable functions must have a non-empty name");
    functions_.push_back(entry);
#ifndef HASHTABLE_USE_STD
    auto [_, inserted] = functionIndex_.emplace(entry->name, entry);
    if (!inserted)
    {
        overloadedFunctions_.push_back(entry);
        return;
    }
#else
    auto [_, inserted] = functionIndex_.emplace(entry->name, entry);
    if (!inserted)
    {
        overloadedFunctions_.push_back(entry);
        return;
    }
#endif // HASHTABLE_USE_STD
}

auto SymbolTable::lookupSymbol(
    std::string_view name, size_t line
) const -> SymbolEntry*
{
    const Scope* startScope = (line > 0) ? getScopeAtLine(line) : currentScope_;
    assert(startScope != nullptr && "SymbolTable lookup requires a valid starting scope");

    for (const Scope* scope = startScope; scope != nullptr; scope = scope->parent)
    {
        auto it = scope->symbols.find(name);
        if (it != scope->symbols.end())
        {
            return (*it).second;
        }
    }

    if (line > 0 && startScope != currentScope_)
    {
        for (const Scope* scope = currentScope_; scope != nullptr; scope = scope->parent)
        {
            auto it = scope->symbols.find(name);
            if (it != scope->symbols.end())
            {
                return (*it).second;
            }
        }
    }

    return nullptr;
}

auto SymbolTable::lookupSymbolInScope(
    std::string_view name, const Scope* scope
) -> SymbolEntry*
{
    if (scope == nullptr)
    {
        return nullptr;
    }
    auto it = scope->symbols.find(name);
    return (it != scope->symbols.end()) ? (*it).second : nullptr;
}

auto SymbolTable::lookupClass(
    std::string_view name
) const -> ClassEntry*
{
    auto it = classIndex_.find(name);
    return (it != classIndex_.end()) ? (*it).second : nullptr;
}

auto SymbolTable::lookupFunction(
    std::string_view name
) const -> FunctionEntry*
{
    auto it = functionIndex_.find(name);
    return (it != functionIndex_.end()) ? (*it).second : nullptr;
}

void SymbolTable::collectFunctionsByName(
    std::string_view name, std::vector<const FunctionEntry*>& out
) const
{
    if (const FunctionEntry* canonical = lookupFunction(name); canonical != nullptr)
    {
        out.push_back(canonical);
    }

    for (const FunctionEntry* candidate : overloadedFunctions_)
    {
        if (candidate != nullptr && candidate->name == name)
        {
            out.push_back(candidate);
        }
    }
}

void SymbolTable::addReference(
    std::string_view name, size_t line, size_t column, size_t length, ReferenceEntry::Kind kind
) const
{
    SymbolEntry* sym = lookupSymbol(name, line);
    if (sym == nullptr)
    {
        return;
    }
    sym->references.push_back({.line = line, .column = column, .length = length, .kind = kind});
}

auto SymbolTable::getScopeAtLine(
    size_t line
) const -> Scope*
{
    assert(globalScope_ != nullptr && "SymbolTable must keep a global scope for line-based lookup");
    if (line == scopeCacheLine_ && scopeCache_ != nullptr)
    {
        return scopeCache_;
    }

    const auto contains = [line](const Scope* s) -> bool {
        return s->startLine > 0 && s->startLine <= line && (s->endLine == 0 || s->endLine >= line);
    };

    Scope* result = globalScope_;
    const Scope* current = globalScope_;

    while (true)
    {
        assert(current != nullptr && "SymbolTable scope walk must not encounter a null scope");
        Scope* next = nullptr;
        for (Scope* child : current->children)
        {
            if (contains(child))
            {
                next = child;
                break;
            }
        }
        if (next == nullptr)
        {
            break;
        }
        result = next;
        current = next;
    }

    scopeCacheLine_ = line;
    scopeCache_ = result;
    return result;
}

auto SymbolTable::getCurrentScope() const noexcept -> Scope*
{
    return currentScope_;
}

auto SymbolTable::getGlobalScope() const noexcept -> Scope*
{
    return globalScope_;
}

auto SymbolTable::allClasses() const noexcept -> std::span<ClassEntry* const>
{
    return classes_;
}

auto SymbolTable::allFunctions() const noexcept -> std::span<FunctionEntry* const>
{
    return functions_;
}

auto SymbolTable::allScopes() const noexcept -> std::span<Scope* const>
{
    return allScopes_;
}

auto SymbolTable::arena() noexcept -> Arena&
{
    return arena_;
}

void SymbolTable::reset()
{
    classes_.clear();
    functions_.clear();
    overloadedFunctions_.clear();
    classIndex_.clear();
    functionIndex_.clear();
    allScopes_.clear();
    scopeCacheLine_ = 0;
    scopeCache_ = nullptr;
    globalScope_ = makeScope("global", ScopeKind::Global, 0);
    currentScope_ = globalScope_;
    assert(globalScope_ != nullptr && "SymbolTable reset must recreate the global scope");
    assert(
        currentScope_ == globalScope_ &&
        "SymbolTable reset must restore the current scope to global"
    );
}
