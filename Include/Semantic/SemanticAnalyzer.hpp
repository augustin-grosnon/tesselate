#ifndef COMPILER_SEMANTIC_SEMANTICANALYZER_HPP_
#define COMPILER_SEMANTIC_SEMANTICANALYZER_HPP_

#include "AST/ASTNode.hpp"
#include "Memory/Arena.hpp"
#include "Memory/StringInterner.hpp"
#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTable.hpp"
#include "Semantic/TypeChecker.hpp"
#include <cstddef>
#include <span>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <utility>

// TODO: should we use an ASTVisitor? currently recoding a second kind of visitor also for the AST

class SemanticAnalyzer
{
    public:
        explicit SemanticAnalyzer(ASTNode *root, Arena &arena);
        ~SemanticAnalyzer() = default;

        SemanticAnalyzer(const SemanticAnalyzer &)                     = delete; // TODO: align all of these delete x4 in other files too
        auto operator=(const SemanticAnalyzer &) -> SemanticAnalyzer & = delete;
        SemanticAnalyzer(SemanticAnalyzer &&)                          = delete;
        auto operator=(SemanticAnalyzer &&) -> SemanticAnalyzer &      = delete;

        [[nodiscard]] auto errors() const noexcept -> std::span<const SemanticError> // TODO: move to .cpp
        {
            return errorCollector_.errors();
        }

        [[nodiscard]] auto symbolTable() const noexcept -> const SymbolTable & { return symbolTable_; } // TODO: move to .cpp
        [[nodiscard]] auto symbolTable()       noexcept ->       SymbolTable & { return symbolTable_; } // TODO: move to .cpp
        [[nodiscard]] auto hasErrors()   const noexcept -> bool { return errorCollector_.hasErrors(); } // TODO: move to .cpp

    private:
        Arena                  &arena_;
        StringInterner          interner_;
        SymbolTable             symbolTable_;
        SemanticErrorCollector  errorCollector_;
        TypeChecker             typeChecker_;

        std::string_view        currentClass_;
        std::string_view        currentFunction_;
        bool                    hasReturnStatement_ = false;

        std::pmr::unordered_set<std::string_view> validatedClassDecls_;

        void analyze(ASTNode *root);

        void visitNode(ASTNode &node);

        void visitProgram(ASTNode &node);
        void visitMainBody(ASTNode &node);
        void visitClass(ASTNode &node);
        void visitFunctionDef(ASTNode &node);
        void visitMemberFuncDecl(ASTNode &node);
        void visitVarDecl(ASTNode &node);
        void visitStatBlock(ASTNode &node);
        void visitFuncDefList(ASTNode &node);
        void visitIdentifier(ASTNode &node);
        void visitChildren(ASTNode &node);
        void visitFunctionBody(ASTNode &node);
        void visitAssignment(ASTNode &node);
        void visitIfStatement(ASTNode &node);
        void visitWhileStatement(ASTNode &node);
        void visitReturnStatement(ASTNode &node);
        void visitIOStatement(ASTNode &node);
        void visitFunctionCall(ASTNode &node);
        void visitMemberAccess(ASTNode &node);

        void preRegisterClass(ASTNode &node);
        void validateClassInheritance(ClassEntry &classInfo, size_t classLine, size_t classCol);
        void processClassMemberList(const ASTNode &membList, ClassEntry &classInfo);
        void processMemberVarDecl(ASTNode &memberNode, Visibility vis, ClassEntry &classInfo);
        void processMemberMethodDecl(ASTNode &memberNode, Visibility vis, ClassEntry &classInfo);
        void validateMethodDefinition(const FunctionEntry &sig, ASTNode &node);
        void registerFunctionParameters(const FunctionEntry &sig);
        void setupMethodContext(const FunctionEntry &sig, std::string_view ownerClass);
        void addClassMembersToCurrentScope(std::string_view className);
        void validateFunctionSignatureTypes(const FunctionEntry &sig, ASTNode &node);

        auto processVarDecl(ASTNode &node, SymbolKind kind) -> SymbolEntry *;
        [[nodiscard]] auto extractFunctionSignature(ASTNode &node) -> FunctionEntry *;
        [[nodiscard]] auto extractParameter(ASTNode &node) -> ParameterEntry *;

        [[nodiscard]] auto resolveMethodOwnerClass(std::string_view funcName) const -> std::string_view;

        void checkCircularInheritance();
        [[nodiscard]] auto hasCircularInheritance(std::string_view className,
                                                  std::unordered_set<std::string_view> &visited)
                                                  const -> bool;

        void incrementClassReference(std::string_view className);
        void incrementFunctionReference(std::string_view funcName);
        void incrementMethodReference(ClassEntry &classInfo, std::string_view methodName);

        [[nodiscard]] static auto resolvePosition(const ASTNode *node, const ASTNode *fallback = nullptr)
                                                  -> std::pair<size_t, size_t>;

        [[nodiscard]] static auto findChildData(const ASTNode &node, ASTNodeType type) -> std::string_view;
        [[nodiscard]] static auto extractInheritance(const ASTNode &node, Arena &arena) -> std::span<const std::string_view>;
        [[nodiscard]] static auto extractDimensions(const ASTNode *dimListNode, Arena &arena) -> std::span<const int>;
        [[nodiscard]] static auto extractTypeName(const ASTNode &typeNode) noexcept -> std::string_view;
        [[nodiscard]] static auto isTypeNode(const ASTNode &node) noexcept -> bool;
        [[nodiscard]] static auto isValueTypeNode(const ASTNode &node) noexcept -> bool;

        [[nodiscard]] static auto normalizeMemberCallExpr(ASTNode &node) -> ASTNode &;
};

static_assert(!std::is_copy_constructible_v<SemanticAnalyzer>, "SemanticAnalyzer must not be copy-constructible");

#endif /* COMPILER_SEMANTIC_SEMANTICANALYZER_HPP_ */
