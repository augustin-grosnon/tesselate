#include "Semantic/SymbolTable.hpp"
#include "Memory/Arena.hpp"
#include <cstddef>
#include <string_view>

SymbolTable::SymbolTable(Arena &arena) : arena_(arena)
{
    globalScope_  = makeScope("global", ScopeKind::Global, 0);
    currentScope_ = globalScope_;
}

auto SymbolTable::makeScope(std::string_view name, ScopeKind kind, size_t startLine) -> Scope *
{
    auto *scope= arena_.create<Scope>();
    scope->name      = arena_.copyStr(name); // TODO: check if we should copy here
    scope->kind      = kind;
    scope->startLine = startLine;
    allScopes_.push_back(scope);
    return scope;
}

auto SymbolTable::enterScope(std::string_view name, ScopeKind kind, size_t startLine) -> Scope *
{
    Scope *scope = makeScope(name, kind, startLine);
    scope->parent = currentScope_;
    currentScope_->children.push_back(scope);
    currentScope_ = scope;
    return scope;
}

void SymbolTable::exitScope(size_t endLine)
{
    if (currentScope_->endLine == 0) { currentScope_->endLine = endLine; }
    if (currentScope_->parent != nullptr) { currentScope_ = currentScope_->parent; }
}

auto SymbolTable::addSymbol(SymbolEntry *entry) -> bool
{
    if (currentScope_->symbols.contains(entry->name)) { return false; }
    currentScope_->symbols.insertOrAssign(entry->name, entry);
    return true;
}

void SymbolTable::addClass(ClassEntry *entry)
{
    classes_.push_back(entry);
    classIndex_.insertOrAssign(entry->name, entry);
}

void SymbolTable::addFunction(FunctionEntry *entry)
{
    functions_.push_back(entry);
    functionIndex_.insertOrAssign(entry->name, entry);
}

auto SymbolTable::lookupSymbol(std::string_view name, size_t line) const -> SymbolEntry *
{
    const Scope *startScope = (line > 0) ? getScopeAtLine(line) : currentScope_;

    for (const Scope *scope = startScope; scope != nullptr; scope = scope->parent)
    {
        auto it = scope->symbols.find(name);
        if (it != scope->symbols.end()) { return (*it).second; }
    }

    if (line > 0 && startScope != currentScope_)
    {
        for (const Scope *scope = currentScope_; scope != nullptr; scope = scope->parent)
        {
            auto it = scope->symbols.find(name);
            if (it != scope->symbols.end()) { return (*it).second; }
        }
    }

    return nullptr;
}

auto SymbolTable::lookupSymbolInScope(std::string_view name, const Scope *scope)  -> SymbolEntry *
{
    if (scope == nullptr) { return nullptr; }
    auto it = scope->symbols.find(name);
    return (it != scope->symbols.end()) ? (*it).second : nullptr;
}

auto SymbolTable::lookupClass(std::string_view name) const -> ClassEntry *
{
    auto it = classIndex_.find(name);
    return (it != classIndex_.end()) ? (*it).second : nullptr;
}

auto SymbolTable::lookupFunction(std::string_view name) const -> FunctionEntry *
{
    auto it = functionIndex_.find(name);
    return (it != functionIndex_.end()) ? (*it).second : nullptr;
}

void SymbolTable::addReference(std::string_view name, size_t line, size_t column, size_t length,
                               ReferenceEntry::Kind kind) const
{
    SymbolEntry *sym = lookupSymbol(name, line);
    if (sym == nullptr) { return; }
    sym->references.push_back({line, column, length, kind});
}

auto SymbolTable::getScopeAtLine(size_t line) const -> Scope *
{
    if (line == scopeCacheLine_ && scopeCache_ != nullptr) { return scopeCache_; }

    const auto contains = [line](const Scope *s) -> bool
    {
        return s->startLine > 0 && s->startLine <= line && (s->endLine == 0 || s->endLine >= line);
    };

    Scope *result  = globalScope_;
    Scope *current = globalScope_;

    for (;;) // TODO: replace by while(true)? check usage accross codebase, be consistent
    {
        Scope *next = nullptr;
        for (Scope *child : current->children)
        {
            if (contains(child))
            {
                next = child;
                break;
            }
        }
        if (next == nullptr) { break; }
        result  = next;
        current = next;
    }

    scopeCacheLine_ = line;
    scopeCache_     = result;
    return result;
}

void SymbolTable::reset()
{
    classes_.clear();
    functions_.clear();
    classIndex_.clear();
    functionIndex_.clear();
    allScopes_.clear();
    scopeCacheLine_ = 0;
    scopeCache_     = nullptr;
    globalScope_  = makeScope("global", ScopeKind::Global, 0);
    currentScope_ = globalScope_;
}
