#include "Semantic/SymbolTableWriter.hpp"
#include "Semantic/SymbolTable.hpp"
#include "Utils/FileWriter.hpp"
#include <algorithm>
#include <format>
#include <string>
#include <string_view>
#include <vector>

SymbolTableWriter::SymbolTableWriter(const std::filesystem::path &path) : output_(path) {}

SymbolTableWriter::operator bool() const { return static_cast<bool>(output_); }

void SymbolTableWriter::appendPad(std::string_view text, int width)
{
    output_.append(text);
    const int pad = width - static_cast<int>(text.size());
    if (pad > 0)
    {
        for (int i = 0; i < pad; ++i) { output_.append(' '); }
    }
}

void SymbolTableWriter::writeSeparator(const RowContext &ctx)
{
    output_.append(ctx.prefix);
    for (int i = 0; i < ctx.innerWidth; ++i) { output_.append('='); }
    output_.append(ctx.suffix);
    output_.append('\n');
}

void SymbolTableWriter::writeTableHeader(const RowContext &ctx, std::string_view name)
{
    output_.append(ctx.prefix);
    const std::string content = std::format("| table: {} ", name);
    output_.append(content);
    const int fill = ctx.innerWidth - static_cast<int>(content.size()) - 1;
    for (int i = 0; i < fill; ++i) { output_.append(' '); }
    output_.append('|');
    output_.append(ctx.suffix);
    output_.append('\n');
}

void SymbolTableWriter::writeDataRow(const RowContext &ctx, std::string_view kind,
                                     std::string_view name, std::string_view info,
                                     std::string_view visibility)
{
    output_.append(ctx.prefix);
    output_.append("| ");
    appendPad(kind, kKindWidth);
    output_.append(" | ");

    if (info.empty() && visibility.empty())
    {
        appendPad(name, ctx.innerWidth - kKindWidth - 7);
    }
    else if (!visibility.empty())
    {
        appendPad(name, kNameWidth);
        output_.append(" | ");
        appendPad(info, ctx.innerWidth - kKindWidth - kNameWidth - kVisWidth - 13);
        output_.append(" | ");
        appendPad(visibility, kVisWidth);
    }
    else
    {
        appendPad(name, kNameWidth);
        output_.append(" | ");
        appendPad(info, ctx.innerWidth - kKindWidth - kNameWidth - 10);
    }

    output_.append(" |");
    output_.append(ctx.suffix);
    output_.append('\n');
}

void SymbolTableWriter::writeInheritRow(const RowContext &ctx, std::string_view parent)
{
    output_.append(ctx.prefix);
    output_.append("| ");
    appendPad("inherit", kKindWidth);
    output_.append(" | ");
    appendPad(parent, ctx.innerWidth - kKindWidth - 7);
    output_.append(" |");
    output_.append(ctx.suffix);
    output_.append('\n');
}

auto SymbolTableWriter::buildFunctionSignature(const FunctionEntry &entry) -> std::string
{
    std::string sig = "(";
    bool first = true;
    for (const ParameterEntry &param : entry.parameters)
    {
        if (!first) { sig += ", "; }
        first = false;
        sig += param.type;
        for (const int dim : param.dimensions)
        {
            sig += '[';
            if (dim > 0) { sig += std::to_string(dim); }
            sig += ']';
        }
    }
    sig += "):";
    sig += entry.returnType;
    return sig;
}

auto SymbolTableWriter::buildTypeStr(const SymbolEntry &sym) -> std::string
{
    std::string typeStr{sym.type};
    for (const int dim : sym.dimensions)
    {
        typeStr += '[';
        if (dim > 0) { typeStr += std::to_string(dim); }
        typeStr += ']';
    }
    return typeStr;
}

auto SymbolTableWriter::findChildScope(const Scope &parent, std::string_view name,
                                       ScopeKind kind) -> const Scope *
{
    for (const Scope *child : parent.children)
    {
        if (child != nullptr && child->name == name && child->kind == kind) { return child; }
    }
    return nullptr;
}

auto SymbolTableWriter::findScopeByName(std::span<Scope *const> scopes, std::string_view name,
                                        ScopeKind kind) -> const Scope *
{
    for (const Scope *s : scopes)
    {
        if (s != nullptr && s->name == name && s->kind == kind) { return s; }
    }
    return nullptr;
}

auto SymbolTableWriter::collectSortedMembers(const ClassEntry &classEntry)
    -> std::vector<std::pair<std::string_view, const SymbolEntry *>>
{
    std::vector<std::pair<std::string_view, const SymbolEntry *>> result;
    for (const auto [name, sym] : classEntry.members)
    {
        if (sym != nullptr) { result.emplace_back(name, sym); }
    }
    std::sort(result.begin(), result.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    return result;
}

auto SymbolTableWriter::collectSortedMethods(const ClassEntry &classEntry)
    -> std::vector<std::pair<std::string_view, const FunctionEntry *>>
{
    std::vector<std::pair<std::string_view, const FunctionEntry *>> result;
    for (const auto [name, entry] : classEntry.methods)
    {
        if (entry != nullptr) { result.emplace_back(name, entry); }
    }
    std::sort(result.begin(), result.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    return result;
}

auto SymbolTableWriter::collectSortedParams(const Scope &scope)
    -> std::vector<const SymbolEntry *>
{
    std::vector<const SymbolEntry *> result;
    for (const auto [name, sym] : scope.symbols)
    {
        if (sym != nullptr && sym->kind == SymbolKind::Parameter) { result.push_back(sym); }
    }
    std::sort(result.begin(), result.end(),
              [](const SymbolEntry *a, const SymbolEntry *b) { return a->name < b->name; });
    return result;
}

auto SymbolTableWriter::collectSortedLocals(const Scope &scope)
    -> std::vector<const SymbolEntry *>
{
    std::vector<const SymbolEntry *> result;
    for (const auto [name, sym] : scope.symbols)
    {
        if (sym != nullptr && sym->kind == SymbolKind::Variable) { result.push_back(sym); }
    }
    std::sort(result.begin(), result.end(),
              [](const SymbolEntry *a, const SymbolEntry *b) { return a->name < b->name; });
    return result;
}

void SymbolTableWriter::writeFunctionScope(const Scope &scope, const RowContext &innerCtx)
{
    const std::string displayName = (scope.name.find("::") == std::string_view::npos)
        ? std::string("::") + std::string(scope.name)
        : std::string(scope.name);

    writeSeparator(innerCtx);
    writeTableHeader(innerCtx, displayName);
    writeSeparator(innerCtx);

    for (const SymbolEntry *sym : collectSortedParams(scope))
    {
        writeDataRow(innerCtx, "param", sym->name, buildTypeStr(*sym));
    }
    for (const SymbolEntry *sym : collectSortedLocals(scope))
    {
        writeDataRow(innerCtx, "local", sym->name, buildTypeStr(*sym));
    }

    writeSeparator(innerCtx);
}

void SymbolTableWriter::writeClassInherits(const ClassEntry &classEntry, const RowContext &ctx)
{
    if (classEntry.inherits.empty())
    {
        writeInheritRow(ctx, "none");
        return;
    }
    for (const std::string_view parent : classEntry.inherits)
    {
        writeInheritRow(ctx, parent);
    }
}

void SymbolTableWriter::writeClassDataMembers(const ClassEntry &classEntry, const RowContext &ctx)
{
    for (const auto &[name, sym] : collectSortedMembers(classEntry))
    {
        writeDataRow(ctx, "data", name, buildTypeStr(*sym), visibilityName(sym->visibility));
    }
}

void SymbolTableWriter::writeClassMethods(const ClassEntry &classEntry, const RowContext &ctx,
                                          const SymbolTable &table)
{
    for (const auto &[name, method] : collectSortedMethods(classEntry))
    {
        writeDataRow(ctx, "function", name, buildFunctionSignature(*method),
                     visibilityName(method->visibility));

        const std::string fullName = std::string(classEntry.name) + "::" + std::string(name);
        const Scope *methodScope = findScopeByName(table.allScopes(), fullName, ScopeKind::Function);
        if (methodScope != nullptr)
        {
            writeFunctionScope(*methodScope, kLevel2);
        }
    }
}

void SymbolTableWriter::writeClassScope(const Scope &scope, const ClassEntry &classEntry,
                                        const RowContext &ctx, const SymbolTable &table)
{
    writeSeparator(ctx);
    writeTableHeader(ctx, scope.name);
    writeSeparator(ctx);

    writeClassInherits(classEntry, ctx);
    writeClassDataMembers(classEntry, ctx);
    writeClassMethods(classEntry, ctx, table);

    writeSeparator(ctx);
}

void SymbolTableWriter::writeGlobalClasses(const Scope &globalScope, const SymbolTable &table)
{
    for (const ClassEntry *classEntry : table.allClasses())
    {
        if (classEntry == nullptr) { continue; }

        writeDataRow(kLevel0, "class", classEntry->name, "");

        const Scope *classScope = findChildScope(globalScope, classEntry->name, ScopeKind::Class);
        if (classScope != nullptr)
        {
            writeClassScope(*classScope, *classEntry, kLevel1, table);
        }
    }
}

void SymbolTableWriter::writeGlobalFunctions(const Scope &globalScope, const SymbolTable &table)
{
    for (const FunctionEntry *funcEntry : table.allFunctions())
    {
        if (funcEntry == nullptr) { continue; }
        if (funcEntry->name.find("::") != std::string_view::npos) { continue; }

        writeDataRow(kLevel0, "function", funcEntry->name, buildFunctionSignature(*funcEntry));

        const Scope *funcScope = findChildScope(globalScope, funcEntry->name, ScopeKind::Function);
        if (funcScope != nullptr)
        {
            writeFunctionScope(*funcScope, kLevel1);
        }
    }
}

void SymbolTableWriter::writeGlobalScope(const Scope &scope, const SymbolTable &table)
{
    writeGlobalClasses(scope, table);
    writeGlobalFunctions(scope, table);
}

void SymbolTableWriter::write(const SymbolTable &table)
{
    if (!output_) { return; }

    const Scope *globalScope = table.getGlobalScope();
    if (globalScope == nullptr) { return; }

    writeSeparator(kLevel0);
    writeTableHeader(kLevel0, "global");
    writeSeparator(kLevel0);

    writeGlobalScope(*globalScope, table);

    writeSeparator(kLevel0);
    output_.append('\n');
}
