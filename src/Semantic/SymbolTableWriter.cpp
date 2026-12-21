#include "tesselate/Semantic/SymbolTableWriter.hpp"

#include "tesselate/Frontend/SourceMap.hpp"
#include "tesselate/Semantic/SymbolFilters.hpp"
#include "tesselate/Semantic/SymbolTable.hpp"
#include "tesselate/Utils/IO/FileWriter.hpp"
#include "tesselate/Utils/Ranges/Algorithms.hpp"
#include "tesselate/Utils/Ranges/Collectors.hpp"
#include "tesselate/Utils/Ranges/Filters.hpp"
#include "tesselate/Utils/Str/Str.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

void SymbolTableWriter::ColumnLayout::update(
    std::string_view kind, std::string_view name, std::string_view info, std::string_view vis
) noexcept
{
    kindW = std::max(kindW, static_cast<int>(kind.size()));
    nameW = std::max(nameW, static_cast<int>(name.size()));
    if (!info.empty())
    {
        infoW = std::max({infoW, kMinInfoW, static_cast<int>(info.size())});
    }
    if (!vis.empty())
    {
        visW = std::max({visW, kMinVisW, static_cast<int>(vis.size())});
    }
}

auto SymbolTableWriter::ColumnLayout::innerWidth() const noexcept -> int
{
    int w = 2 + kindW + 3 + nameW + 2;
    if (infoW > 0)
    {
        w += 3 + infoW;
    }
    if (visW > 0)
    {
        w += 3 + visW;
    }
    return w;
}

void SymbolTableWriter::ColumnLayout::growToFit(
    int minInner
) noexcept
{
    const int delta = minInner - innerWidth();
    if (delta <= 0)
    {
        return;
    }
    if (infoW > 0)
    {
        infoW += delta;
    }
    else
    {
        nameW += delta;
    }
}

SymbolTableWriter::SymbolTableWriter(
    const std::filesystem::path& path
)
    : output_(path)
{
}

void SymbolTableWriter::appendPad(
    std::string_view text, int width
)
{
    utils::str::padWrite(output_, text, width);
}

void SymbolTableWriter::writeSeparator(
    const RowContext& ctx, int innerWidth
)
{
    output_ << ctx.prefix;
    for (int i = 0; i < innerWidth; ++i)
    {
        output_ << '=';
    }
    output_ << ctx.suffix << '\n';
}

void SymbolTableWriter::writeTableHeader(
    const RowContext& ctx, int innerWidth, std::string_view name
)
{
    output_ << ctx.prefix;
    const std::string content = std::format("| table: {} ", name);
    output_ << content;
    const int fill = innerWidth - static_cast<int>(content.size()) - 1;
    for (int i = 0; i < fill; ++i)
    {
        output_ << ' ';
    }
    output_ << '|' << ctx.suffix << '\n';
}

void SymbolTableWriter::writeDataRow(
    const RowContext& ctx,
    const ColumnLayout& layout,
    std::string_view kind,
    std::string_view name,
    std::string_view info,
    std::string_view vis,
    size_t line,
    size_t column
)
{
    const int innerWidth = layout.innerWidth();
    output_ << ctx.prefix << "| ";
    appendPad(kind, layout.kindW);
    output_ << " | ";

    if (info.empty() && vis.empty())
    {
        appendPad(name, innerWidth - layout.kindW - 7);
    }
    else if (!vis.empty())
    {
        appendPad(name, layout.nameW);
        output_ << " | ";
        appendPad(info, layout.infoW);
        output_ << " | ";
        appendPad(vis, layout.visW);
    }
    else
    {
        appendPad(name, layout.nameW);
        output_ << " | ";
        appendPad(info, layout.infoW);
    }

    output_ << " |" << ctx.suffix;
    if (line > 0 && !isImportedLine(line))
    {
        output_ << " @" << line << ':' << column;
    }
    output_ << '\n';
}

void SymbolTableWriter::writeInheritRow(
    const RowContext& ctx, const ColumnLayout& layout, std::string_view parent
)
{
    writeDataRow(ctx, layout, "inherit", parent);
}

auto SymbolTableWriter::buildFunctionSignature(
    const FunctionEntry& entry
) -> std::string
{
    return "(" +
           utils::str::joinBy(
               entry.parameters,
               ", ",
               [](const ParameterEntry& p) -> std::string {
                   return utils::str::withDimensions(p.type, p.dimensions);
               }
           ) +
           ")" +
           (entry.returnType == "void" ? std::string{} : " -> " + std::string{entry.returnType});
}

auto SymbolTableWriter::buildTypeStr(
    const SymbolEntry& sym
) -> std::string
{
    return utils::str::withDimensions(sym.type, sym.dimensions);
}

auto SymbolTableWriter::findChildScope(
    const Scope& parent, std::string_view name, ScopeKind kind
) -> const Scope*
{
    return utils::ranges::firstOrNull(
               parent.children | utils::ranges::nonNull | sym::ofScopeKind(kind) |
               sym::withScopeName(name)
    )
        .value_or(nullptr);
}

auto SymbolTableWriter::findScopeByName(
    std::span<Scope* const> scopes, std::string_view name, ScopeKind kind
) -> const Scope*
{
    return utils::ranges::firstOrNull(
               scopes | utils::ranges::nonNull | sym::ofScopeKind(kind) | sym::withScopeName(name)
    )
        .value_or(nullptr);
}

auto SymbolTableWriter::collectSortedMembers(
    const ClassEntry& classEntry
) -> std::vector<std::pair<std::string_view, SymbolEntry*>>
{
    return utils::ranges::collectSortedPairs(classEntry.members);
}

auto SymbolTableWriter::collectSortedMethods(
    const ClassEntry& classEntry
) -> std::vector<std::pair<std::string_view, FunctionEntry*>>
{
    auto methods = utils::ranges::collectSortedPairs(classEntry.methods);
    methods.reserve(methods.size() + classEntry.overloadedMethods.size());

    for (FunctionEntry* method : classEntry.overloadedMethods)
    {
        if (method == nullptr)
        {
            continue;
        }
        methods.emplace_back(method->name, method);
    }

    std::ranges::sort(methods, [](const auto& lhs, const auto& rhs) -> bool {
        if (lhs.first != rhs.first)
        {
            return lhs.first < rhs.first;
        }
        if (lhs.second == nullptr || rhs.second == nullptr)
        {
            return lhs.second < rhs.second;
        }

        const std::string lhsSig = buildFunctionSignature(*lhs.second);
        const std::string rhsSig = buildFunctionSignature(*rhs.second);
        if (lhsSig != rhsSig)
        {
            return lhsSig < rhsSig;
        }

        if (lhs.second->line != rhs.second->line)
        {
            return lhs.second->line < rhs.second->line;
        }
        return lhs.second->column < rhs.second->column;
    });

    return methods;
}

auto SymbolTableWriter::collectSortedParams(
    const Scope& scope
) -> std::vector<SymbolEntry*>
{
    return utils::ranges::toSortedVectorBy(
        scope.symbols | std::views::values | utils::ranges::nonNull |
            sym::ofSymbolKind(SymbolKind::Parameter),
        sym::byName
    );
}

auto SymbolTableWriter::collectSortedLocals(
    const Scope& scope
) -> std::vector<SymbolEntry*>
{
    return utils::ranges::toSortedVectorBy(
        scope.symbols | std::views::values | utils::ranges::nonNull |
            sym::ofSymbolKind(SymbolKind::Variable),
        sym::byName
    );
}

auto SymbolTableWriter::computeFunctionScopeLayout(
    const Scope& scope
) -> ColumnLayout
{
    ColumnLayout layout;
    for (const SymbolEntry* sym : collectSortedParams(scope))
    {
        layout.update("param", sym->name, buildTypeStr(*sym));
    }
    for (const SymbolEntry* sym : collectSortedLocals(scope))
    {
        layout.update("local", sym->name, buildTypeStr(*sym));
    }
    return layout;
}

auto SymbolTableWriter::computeClassScopeLayout(
    const ClassEntry& entry
) -> ColumnLayout
{
    ColumnLayout layout;

    if (entry.inherits.empty())
    {
        layout.update("inherit", "none");
    }
    else
    {
        for (const std::string_view parent : entry.inherits)
        {
            layout.update("inherit", parent);
        }
    }

    for (const auto& [name, sym] : collectSortedMembers(entry))
    {
        layout.update("data", name, buildTypeStr(*sym), enumName(sym->visibility));
    }

    for (const auto& [name, method] : collectSortedMethods(entry))
    {
        layout.update(
            "function", name, buildFunctionSignature(*method), enumName(method->visibility)
        );
    }

    return layout;
}

auto SymbolTableWriter::computeGlobalLayout(
    const SymbolTable& table
) -> ColumnLayout
{
    ColumnLayout layout;

    for (const ClassEntry* ce : table.allClasses() | utils::ranges::nonNull)
    {
        layout.update("class", ce->name);
    }

    for (const FunctionEntry* fe :
         table.allFunctions() | utils::ranges::nonNull | sym::unqualifiedFunctions)
    {
        layout.update("function", fe->name, buildFunctionSignature(*fe));
    }

    return layout;
}

void SymbolTableWriter::writeFunctionScope(
    const Scope& scope, const RowContext& ctx, int innerWidth
)
{
    const std::string displayName(scope.name);

    writeSeparator(ctx, innerWidth);
    writeTableHeader(ctx, innerWidth, displayName);
    writeSeparator(ctx, innerWidth);

    ColumnLayout layout = computeFunctionScopeLayout(scope);
    layout.growToFit(innerWidth);

    for (const SymbolEntry* sym : collectSortedParams(scope))
    {
        writeDataRow(
            ctx, layout, "param", sym->name, buildTypeStr(*sym), {}, sym->line, sym->column
        );
    }
    for (const SymbolEntry* sym : collectSortedLocals(scope))
    {
        writeDataRow(
            ctx, layout, "local", sym->name, buildTypeStr(*sym), {}, sym->line, sym->column
        );
    }

    writeSeparator(ctx, innerWidth);
}

void SymbolTableWriter::writeClassInherits(
    const ClassEntry& classEntry, const ColumnLayout& layout
)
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

void SymbolTableWriter::writeClassDataMembers(
    const ClassEntry& classEntry, const ColumnLayout& layout
)
{
    for (const auto& [name, sym] : collectSortedMembers(classEntry))
    {
        writeDataRow(
            kLevel1,
            layout,
            "data",
            name,
            buildTypeStr(*sym),
            enumName(sym->visibility),
            sym->line,
            sym->column
        );
    }
}

void SymbolTableWriter::writeClassMethods(
    const ClassEntry& classEntry,
    const ColumnLayout& layout,
    const SymbolTable& table,
    int level2Inner
)
{
    std::unordered_set<std::string> emittedMethodScopes;
    for (const auto& [name, method] : collectSortedMethods(classEntry))
    {
        if (method == nullptr)
        {
            continue;
        }
        writeDataRow(
            kLevel1,
            layout,
            "function",
            name,
            buildFunctionSignature(*method),
            enumName(method->visibility),
            method->line,
            method->column
        );

        const auto fullName = utils::str::qualifiedName(classEntry.name, name);
        if (!emittedMethodScopes.insert(fullName).second)
        {
            continue;
        }
        const Scope* methodScope =
            findScopeByName(table.allScopes(), fullName, ScopeKind::Function);
        if (methodScope != nullptr)
        {
            writeFunctionScope(*methodScope, kLevel2, level2Inner);
        }
    }
}

void SymbolTableWriter::writeClassScope(
    const Scope& scope, const ClassEntry& classEntry, int level1Inner, const SymbolTable& table
)
{
    const int level2Inner = level1Inner - (kLevel2Overhead - kLevel1Overhead);

    ColumnLayout layout = computeClassScopeLayout(classEntry);
    layout.growToFit(level1Inner);

    writeSeparator(kLevel1, level1Inner);
    writeTableHeader(kLevel1, level1Inner, scope.name);
    writeSeparator(kLevel1, level1Inner);

    writeClassInherits(classEntry, layout);
    writeClassDataMembers(classEntry, layout);
    writeClassMethods(classEntry, layout, table, level2Inner);

    writeSeparator(kLevel1, level1Inner);
}

void SymbolTableWriter::writeGlobalClasses(
    const Scope& globalScope, const SymbolTable& table, const ColumnLayout& layout, int level1Inner
)
{
    for (const ClassEntry* classEntry : table.allClasses() | utils::ranges::nonNull)
    {
        writeDataRow(
            kLevel0, layout, "class", classEntry->name, {}, {}, classEntry->line, classEntry->column
        );

        const Scope* classScope = findChildScope(globalScope, classEntry->name, ScopeKind::Class);
        if (classScope != nullptr)
        {
            writeClassScope(*classScope, *classEntry, level1Inner, table);
        }
    }
}

void SymbolTableWriter::writeGlobalFunctions(
    const Scope& globalScope, const SymbolTable& table, const ColumnLayout& layout, int level1Inner
)
{
    for (const FunctionEntry* funcEntry :
         table.allFunctions() | utils::ranges::nonNull | sym::unqualifiedFunctions)
    {
        writeDataRow(
            kLevel0,
            layout,
            "function",
            funcEntry->name,
            buildFunctionSignature(*funcEntry),
            {},
            funcEntry->line,
            funcEntry->column
        );

        const Scope* funcScope = findChildScope(globalScope, funcEntry->name, ScopeKind::Function);
        if (funcScope != nullptr)
        {
            writeFunctionScope(*funcScope, kLevel1, level1Inner);
        }
    }
}

void SymbolTableWriter::writeGlobalScope(
    const Scope& scope, const SymbolTable& table, const ColumnLayout& globalLayout, int level1Inner
)
{
    writeGlobalClasses(scope, table, globalLayout, level1Inner);
    writeGlobalFunctions(scope, table, globalLayout, level1Inner);
}

void SymbolTableWriter::write(
    const SymbolTable& table
)
{
    if (!output_)
    {
        return;
    }

    const Scope* globalScope = table.getGlobalScope();
    if (globalScope == nullptr)
    {
        return;
    }

    int maxMethodInner = 0;
    for (const Scope* s : table.allScopes() | utils::ranges::nonNull | sym::qualifiedFunctionScopes)
    {
        maxMethodInner = std::max(maxMethodInner, computeFunctionScopeLayout(*s).innerWidth());
    }

    const int methodNestingOverhead = kLevel2Overhead - kLevel1Overhead;

    int maxClassInner = 0;
    int maxFreeFuncInner = 0;

    for (const ClassEntry* ce : table.allClasses() | utils::ranges::nonNull)
    {
        ColumnLayout cl = computeClassScopeLayout(*ce);
        cl.growToFit(maxMethodInner + methodNestingOverhead);
        maxClassInner = std::max(maxClassInner, cl.innerWidth());
    }

    for (const Scope* s :
         table.allScopes() | utils::ranges::nonNull | sym::unqualifiedFunctionScopes)
    {
        maxFreeFuncInner = std::max(maxFreeFuncInner, computeFunctionScopeLayout(*s).innerWidth());
    }

    const int maxLevel1Inner = std::max(maxClassInner, maxFreeFuncInner);

    ColumnLayout globalLayout = computeGlobalLayout(table);
    globalLayout.growToFit(maxLevel1Inner + kLevel1Overhead);

    const int level0Inner = globalLayout.innerWidth();
    const int level1Inner = level0Inner - kLevel1Overhead;

    writeSeparator(kLevel0, level0Inner);
    writeTableHeader(kLevel0, level0Inner, "global");
    writeSeparator(kLevel0, level0Inner);

    writeGlobalScope(*globalScope, table, globalLayout, level1Inner);

    writeSeparator(kLevel0, level0Inner);
    output_ << '\n';
}
