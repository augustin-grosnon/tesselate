#ifndef COMPILER_SEMANTIC_SYMBOLTABLEWRITER_HPP_
#define COMPILER_SEMANTIC_SYMBOLTABLEWRITER_HPP_

#include "Semantic/SymbolTable.hpp"
#include "Utils/FileWriter.hpp"
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

class SymbolTableWriter
{
    public:
        explicit SymbolTableWriter(const std::filesystem::path &path);
        ~SymbolTableWriter() = default;

        SymbolTableWriter(const SymbolTableWriter &) = delete;
        auto operator=(const SymbolTableWriter &) -> SymbolTableWriter & = delete;
        SymbolTableWriter(SymbolTableWriter &&) = delete;
        auto operator=(SymbolTableWriter &&) -> SymbolTableWriter & = delete;

        explicit operator bool() const;
        void write(const SymbolTable &table);

    private:
        FileWriter output_;

        static constexpr int kTotalWidth = 83;
        static constexpr int kKindWidth  = 10;
        static constexpr int kNameWidth  = 13;
        static constexpr int kVisWidth   = 9;

        struct RowContext
        {
            std::string_view prefix {};
            std::string_view suffix {};
            int innerWidth = 0;
        };

        static constexpr RowContext kLevel0 { {},           {},        kTotalWidth      };
        static constexpr RowContext kLevel1 { "|    ",      "  |",     kTotalWidth - 8  };
        static constexpr RowContext kLevel2 { "|    |     ", "  |  |", kTotalWidth - 17 };

        void writeSeparator(const RowContext &ctx);
        void writeTableHeader(const RowContext &ctx, std::string_view name);
        void writeDataRow(const RowContext &ctx, std::string_view kind, std::string_view name, std::string_view info, std::string_view visibility = {});
        void writeInheritRow(const RowContext &ctx, std::string_view parent);

        void writeGlobalScope(const Scope &scope, const SymbolTable &table);
        void writeGlobalClasses(const Scope &globalScope, const SymbolTable &table);
        void writeGlobalFunctions(const Scope &globalScope, const SymbolTable &table);

        void writeClassScope(const Scope &scope, const ClassEntry &classEntry, const RowContext &ctx, const SymbolTable &table);
        void writeClassInherits(const ClassEntry &classEntry, const RowContext &ctx);
        void writeClassDataMembers(const ClassEntry &classEntry, const RowContext &ctx);
        void writeClassMethods(const ClassEntry &classEntry, const RowContext &ctx, const SymbolTable &table);

        void writeFunctionScope(const Scope &scope, const RowContext &innerCtx);

        [[nodiscard]] static auto buildFunctionSignature(const FunctionEntry &entry) -> std::string;
        [[nodiscard]] static auto buildTypeStr(const SymbolEntry &sym) -> std::string;

        [[nodiscard]] static auto findChildScope(const Scope &parent, std::string_view name, ScopeKind kind) -> const Scope *;
        [[nodiscard]] static auto findScopeByName(std::span<Scope *const> scopes, std::string_view name, ScopeKind kind) -> const Scope *;

        [[nodiscard]] static auto collectSortedMembers(const ClassEntry &classEntry) -> std::vector<std::pair<std::string_view, const SymbolEntry *>>;
        [[nodiscard]] static auto collectSortedMethods(const ClassEntry &classEntry) -> std::vector<std::pair<std::string_view, const FunctionEntry *>>;
        [[nodiscard]] static auto collectSortedParams(const Scope &scope) -> std::vector<const SymbolEntry *>;
        [[nodiscard]] static auto collectSortedLocals(const Scope &scope) -> std::vector<const SymbolEntry *>;

        void appendPad(std::string_view text, int width);
};

#endif /* COMPILER_SEMANTIC_SYMBOLTABLEWRITER_HPP_ */
