#ifndef COMPILER_SEMANTIC_SYMBOLTABLEWRITER_HPP_
#define COMPILER_SEMANTIC_SYMBOLTABLEWRITER_HPP_

#include "Semantic/SymbolTable.hpp"
#include "Utils/IO/FileWriter.hpp"
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class SymbolTableWriter
{
    public:
        explicit SymbolTableWriter(const std::filesystem::path &path);
        ~SymbolTableWriter()                                             = default;
        SymbolTableWriter(const SymbolTableWriter &)                     = delete;
        auto operator=(const SymbolTableWriter &) -> SymbolTableWriter & = delete;
        SymbolTableWriter(SymbolTableWriter &&)                          = delete;
        auto operator=(SymbolTableWriter &&) -> SymbolTableWriter &      = delete;

        explicit operator bool() const;
        void write(const SymbolTable &table);

    private:
        FileWriter output_;

        static constexpr int kLevel1Overhead = 8;
        static constexpr int kLevel2Overhead = 17;

        struct RowContext
        {
            std::string_view prefix;
            std::string_view suffix;
        };

        static constexpr RowContext kLevel0 { .prefix={},              .suffix={}       };
        static constexpr RowContext kLevel1 { .prefix="|    ",         .suffix="  |"    };
        static constexpr RowContext kLevel2 { .prefix="|    |     ",   .suffix="  |  |" };

        struct ColumnLayout
        {
            static constexpr int kMinKindW = 8;
            static constexpr int kMinNameW = 8;
            static constexpr int kMinInfoW = 12;
            static constexpr int kMinVisW  = 7;

            int kindW = kMinKindW;
            int nameW = kMinNameW;
            int infoW = 0;
            int visW  = 0;

            void update(std::string_view kind, std::string_view name,
                        std::string_view info = {}, std::string_view vis = {}) noexcept;

            [[nodiscard]] auto innerWidth() const noexcept -> int;

            void growToFit(int minInner) noexcept;
        };

        void writeSeparator(const RowContext &ctx, int innerWidth);
        void writeTableHeader(const RowContext &ctx, int innerWidth, std::string_view name);
        void writeDataRow(const RowContext &ctx, const ColumnLayout &layout,
                          std::string_view kind, std::string_view name,
                          std::string_view info = {}, std::string_view vis = {});
        void writeInheritRow(const RowContext &ctx, const ColumnLayout &layout,
                             std::string_view parent);

        void writeFunctionScope(const Scope &scope, const RowContext &ctx, int innerWidth);

        void writeClassScope(const Scope &scope, const ClassEntry &classEntry,
                             int level1Inner, const SymbolTable &table);
        void writeClassInherits(const ClassEntry &classEntry, const ColumnLayout &layout);
        void writeClassDataMembers(const ClassEntry &classEntry, const ColumnLayout &layout);
        void writeClassMethods(const ClassEntry &classEntry, const ColumnLayout &layout,
                               const SymbolTable &table, int level2Inner);

        void writeGlobalScope(const Scope &scope, const SymbolTable &table,
                              const ColumnLayout &globalLayout, int level1Inner);
        void writeGlobalClasses(const Scope &globalScope, const SymbolTable &table,
                                const ColumnLayout &layout, int level1Inner);
        void writeGlobalFunctions(const Scope &globalScope, const SymbolTable &table,
                                  const ColumnLayout &layout, int level1Inner);

        [[nodiscard]] static auto computeFunctionScopeLayout(const Scope &scope) -> ColumnLayout;
        [[nodiscard]] static auto computeClassScopeLayout(const ClassEntry &entry) -> ColumnLayout;
        [[nodiscard]] static auto computeGlobalLayout(const SymbolTable &table) -> ColumnLayout;

        [[nodiscard]] static auto buildFunctionSignature(const FunctionEntry &entry) -> std::string;
        [[nodiscard]] static auto buildTypeStr(const SymbolEntry &sym) -> std::string;

        [[nodiscard]] static auto findChildScope(const Scope &parent, std::string_view name,
                                                 ScopeKind kind) -> const Scope *;
        [[nodiscard]] static auto findScopeByName(std::span<Scope *const> scopes,
                                                  std::string_view name,
                                                  ScopeKind kind) -> const Scope *;

        [[nodiscard]] static auto collectSortedMembers(const ClassEntry &classEntry)
            -> std::vector<std::pair<std::string_view, SymbolEntry *>>;
        [[nodiscard]] static auto collectSortedMethods(const ClassEntry &classEntry)
            -> std::vector<std::pair<std::string_view, FunctionEntry *>>;
        [[nodiscard]] static auto collectSortedParams(const Scope &scope)
            -> std::vector<SymbolEntry *>;
        [[nodiscard]] static auto collectSortedLocals(const Scope &scope)
            -> std::vector<SymbolEntry *>;

        void appendPad(std::string_view text, int width);
};

#endif /* COMPILER_SEMANTIC_SYMBOLTABLEWRITER_HPP_ */
