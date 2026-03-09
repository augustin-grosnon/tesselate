#include "Semantic/SymbolTableWriter.hpp"
#include "Semantic/SymbolTable.hpp"
#include "Utils/FileWriter.hpp"
#include <algorithm>
#include <format>
#include <string>
#include <string_view>
#include <vector>

void SymbolTableWriter::ColumnLayout::update(std::string_view kind, std::string_view name,
                                              std::string_view info,
                                              std::string_view vis) noexcept
{
    kindW = std::max(kindW, static_cast<int>(kind.size()));
    nameW = std::max(nameW, static_cast<int>(name.size()));
    if (!info.empty()) { infoW = std::max({infoW, kMinInfoW, static_cast<int>(info.size())}); }
    if (!vis.empty())  { visW  = std::max({visW,  kMinVisW,  static_cast<int>(vis.size())});  }
}

auto SymbolTableWriter::ColumnLayout::innerWidth() const noexcept -> int
{
    int w = 2 + kindW + 3 + nameW + 2;
    if (infoW > 0) { w += 3 + infoW; }
    if (visW  > 0) { w += 3 + visW;  }
    return w;
}

void SymbolTableWriter::ColumnLayout::growToFit(int minInner) noexcept
{
    const int delta = minInner - innerWidth();
    if (delta <= 0) { return; }
    if (infoW > 0)
    {
        infoW += delta;
    }
    else
    {
        nameW += delta;
    }
}

SymbolTableWriter::SymbolTableWriter(const std::filesystem::path &path) : output_(path) {}

SymbolTableWriter::operator bool() const { return static_cast<bool>(output_); }

void SymbolTableWriter::appendPad(std::string_view text, int width)
{
    output_.append(text);
    const int pad = width - static_cast<int>(text.size());
    for (int i = 0; i < pad; ++i) { output_.append(' '); }
}

void SymbolTableWriter::writeSeparator(const RowContext &ctx, int innerWidth)
{
    output_.append(ctx.prefix);
    for (int i = 0; i < innerWidth; ++i) { output_.append('='); }
    output_.append(ctx.suffix);
    output_.append('\n');
}

void SymbolTableWriter::writeTableHeader(const RowContext &ctx, int innerWidth,
                                          std::string_view name)
{
    output_.append(ctx.prefix);
    const std::string content = std::format("| table: {} ", name);
    output_.append(content);
    const int fill = innerWidth - static_cast<int>(content.size()) - 1;
    for (int i = 0; i < fill; ++i) { output_.append(' '); }
    output_.append('|');
    output_.append(ctx.suffix);
    output_.append('\n');
}

void SymbolTableWriter::writeDataRow(const RowContext &ctx, const ColumnLayout &layout,
                                      std::string_view kind, std::string_view name,
                                      std::string_view info, std::string_view vis)
{
    const int innerWidth = layout.innerWidth();
    output_.append(ctx.prefix);
    output_.append("| ");
    appendPad(kind, layout.kindW);
    output_.append(" | ");

    if (info.empty() && vis.empty())
    {
        appendPad(name, innerWidth - layout.kindW - 7);
    }
    else if (!vis.empty())
    {
        appendPad(name, layout.nameW);
        output_.append(" | ");
        appendPad(info, layout.infoW);
        output_.append(" | ");
        appendPad(vis, layout.visW);
    }
    else
    {
        appendPad(name, layout.nameW);
        output_.append(" | ");
        appendPad(info, layout.infoW);
    }

    output_.append(" |");
    output_.append(ctx.suffix);
    output_.append('\n');
}

void SymbolTableWriter::writeInheritRow(const RowContext &ctx, const ColumnLayout &layout,
                                        std::string_view parent)
{
    writeDataRow(ctx, layout, "inherit", parent);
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


auto SymbolTableWriter::computeFunctionScopeLayout(const Scope &scope) -> ColumnLayout
{
    ColumnLayout layout;
    for (const SymbolEntry *sym : collectSortedParams(scope))
    {
        layout.update("param", sym->name, buildTypeStr(*sym));
    }
    for (const SymbolEntry *sym : collectSortedLocals(scope))
    {
        layout.update("local", sym->name, buildTypeStr(*sym));
    }
    return layout;
}

auto SymbolTableWriter::computeClassScopeLayout(const ClassEntry &entry,
                                                const SymbolTable &table) -> ColumnLayout
{
    ColumnLayout layout;

    if (entry.inherits.empty())
    {
        layout.update("inherit", "none");
    }
    else
    {
        for (const std::string_view parent : entry.inherits) { layout.update("inherit", parent); }
    }

    for (const auto &[name, sym] : collectSortedMembers(entry))
    {
        layout.update("data", name, buildTypeStr(*sym), visibilityName(sym->visibility));
    }

    for (const auto &[name, method] : collectSortedMethods(entry))
    {
        layout.update("function", name, buildFunctionSignature(*method),
                      visibilityName(method->visibility));
    }

    return layout;
}

auto SymbolTableWriter::computeGlobalLayout(const SymbolTable &table) -> ColumnLayout
{
    ColumnLayout layout;

    for (const ClassEntry *ce : table.allClasses())
    {
        if (ce != nullptr) { layout.update("class", ce->name); }
    }

    for (const FunctionEntry *fe : table.allFunctions())
    {
        if (fe == nullptr) { continue; }
        if (fe->name.find("::") != std::string_view::npos) { continue; }
        layout.update("function", fe->name, buildFunctionSignature(*fe));
    }

    return layout;
}

void SymbolTableWriter::writeFunctionScope(const Scope &scope, const RowContext &ctx,
                                           int innerWidth)
{
    const std::string displayName = (scope.name.find("::") == std::string_view::npos)
        ? std::string("::") + std::string(scope.name)
        : std::string(scope.name);

    writeSeparator(ctx, innerWidth);
    writeTableHeader(ctx, innerWidth, displayName);
    writeSeparator(ctx, innerWidth);

    ColumnLayout layout = computeFunctionScopeLayout(scope);
    layout.growToFit(innerWidth);

    for (const SymbolEntry *sym : collectSortedParams(scope))
    {
        writeDataRow(ctx, layout, "param", sym->name, buildTypeStr(*sym));
    }
    for (const SymbolEntry *sym : collectSortedLocals(scope))
    {
        writeDataRow(ctx, layout, "local", sym->name, buildTypeStr(*sym));
    }

    writeSeparator(ctx, innerWidth);
}

void SymbolTableWriter::writeClassInherits(const ClassEntry &classEntry,
                                           const ColumnLayout &layout)
{
    if (classEntry.inherits.empty())
    {
        writeInheritRow(kLevel1, layout, "none");
        return;
    }
    for (const std::string_view parent : classEntry.inherits)
    {
        writeInheritRow(kLevel1, layout, parent);
    }
}

void SymbolTableWriter::writeClassDataMembers(const ClassEntry &classEntry,
                                              const ColumnLayout &layout)
{
    for (const auto &[name, sym] : collectSortedMembers(classEntry))
    {
        writeDataRow(kLevel1, layout, "data", name, buildTypeStr(*sym), visibilityName(sym->visibility));
    }
}

void SymbolTableWriter::writeClassMethods(const ClassEntry &classEntry,
                                          const ColumnLayout &layout,
                                          const SymbolTable &table, int level2Inner)
{
    for (const auto &[name, method] : collectSortedMethods(classEntry))
    {
        writeDataRow(kLevel1, layout, "function", name, buildFunctionSignature(*method), visibilityName(method->visibility)); // TODO: ensure that the execution order does not matter because these functions could be called in random order

        const std::string fullName = std::string(classEntry.name) + "::" + std::string(name);
        const Scope *methodScope   = findScopeByName(table.allScopes(), fullName, ScopeKind::Function);
        if (methodScope != nullptr)
        {
            writeFunctionScope(*methodScope, kLevel2, level2Inner);
        }
    }
}

void SymbolTableWriter::writeClassScope(const Scope &scope, const ClassEntry &classEntry,
                                        int level1Inner, const SymbolTable &table)
{
    const int level2Inner = level1Inner - (kLevel2Overhead - kLevel1Overhead);

    ColumnLayout layout = computeClassScopeLayout(classEntry, table);
    layout.growToFit(level1Inner);

    writeSeparator(kLevel1, level1Inner);
    writeTableHeader(kLevel1, level1Inner, scope.name);
    writeSeparator(kLevel1, level1Inner);

    writeClassInherits(classEntry, layout);
    writeClassDataMembers(classEntry, layout);
    writeClassMethods(classEntry, layout, table, level2Inner);

    writeSeparator(kLevel1, level1Inner);
}

void SymbolTableWriter::writeGlobalClasses(const Scope &globalScope, const SymbolTable &table,
                                           const ColumnLayout &layout,
                                           int level1Inner, int level2Inner)
{
    for (const ClassEntry *classEntry : table.allClasses())
    {
        if (classEntry == nullptr) { continue; }

        writeDataRow(kLevel0, layout, "class", classEntry->name);

        const Scope *classScope = findChildScope(globalScope, classEntry->name, ScopeKind::Class);
        if (classScope != nullptr)
        {
            writeClassScope(*classScope, *classEntry, level1Inner, table);
        }
    }
}

void SymbolTableWriter::writeGlobalFunctions(const Scope &globalScope, const SymbolTable &table,
                                             const ColumnLayout &layout, int level1Inner)
{
    for (const FunctionEntry *funcEntry : table.allFunctions())
    {
        if (funcEntry == nullptr) { continue; }
        if (funcEntry->name.find("::") != std::string_view::npos) { continue; }

        writeDataRow(kLevel0, layout, "function", funcEntry->name,
                     buildFunctionSignature(*funcEntry));

        const Scope *funcScope = findChildScope(globalScope, funcEntry->name, ScopeKind::Function);
        if (funcScope != nullptr)
        {
            writeFunctionScope(*funcScope, kLevel1, level1Inner);
        }
    }
}

void SymbolTableWriter::writeGlobalScope(const Scope &scope, const SymbolTable &table,
                                         const ColumnLayout &globalLayout,
                                         int level1Inner, int level2Inner)
{
    writeGlobalClasses(scope, table, globalLayout, level1Inner, level2Inner);
    writeGlobalFunctions(scope, table, globalLayout, level1Inner);
}

void SymbolTableWriter::write(const SymbolTable &table)
{
    if (!output_) { return; }

    const Scope *globalScope = table.getGlobalScope();
    if (globalScope == nullptr) { return; }

    int maxMethodInner = 0;
    for (const Scope *s : table.allScopes())
    {
        if (s == nullptr || s->kind != ScopeKind::Function) { continue; }
        if (s->name.find("::") == std::string_view::npos) { continue; }
        maxMethodInner = std::max(maxMethodInner, computeFunctionScopeLayout(*s).innerWidth());
    }

    const int methodNestingOverhead = kLevel2Overhead - kLevel1Overhead;

    int maxClassInner    = 0;
    int maxFreeFuncInner = 0;

    for (const ClassEntry *ce : table.allClasses())
    {
        if (ce == nullptr) { continue; }
        ColumnLayout cl = computeClassScopeLayout(*ce, table);
        cl.growToFit(maxMethodInner + methodNestingOverhead);
        maxClassInner = std::max(maxClassInner, cl.innerWidth());
    }

    for (const Scope *s : table.allScopes())
    {
        if (s == nullptr || s->kind != ScopeKind::Function) { continue; }
        if (s->name.find("::") != std::string_view::npos) { continue; }
        maxFreeFuncInner = std::max(maxFreeFuncInner, computeFunctionScopeLayout(*s).innerWidth());
    }

    const int maxLevel1Inner = std::max(maxClassInner, maxFreeFuncInner);

    ColumnLayout globalLayout = computeGlobalLayout(table);
    globalLayout.growToFit(maxLevel1Inner + kLevel1Overhead);

    const int level0Inner = globalLayout.innerWidth();
    const int level1Inner = level0Inner - kLevel1Overhead;
    const int level2Inner = level0Inner - kLevel2Overhead;

    writeSeparator(kLevel0, level0Inner);
    writeTableHeader(kLevel0, level0Inner, "global");
    writeSeparator(kLevel0, level0Inner);

    writeGlobalScope(*globalScope, table, globalLayout, level1Inner, level2Inner);

    writeSeparator(kLevel0, level0Inner);
    output_.append('\n');
}
