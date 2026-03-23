#ifndef COMPILER_SEMANTIC_SEMANTICANALYZER_HPP_
#define COMPILER_SEMANTIC_SEMANTICANALYZER_HPP_

#include "AST/ASTNode.hpp"
#include "AST/ASTVisitor.hpp"
#include "Memory/Arena.hpp"
#include "Memory/StringInterner.hpp"
#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTable.hpp"
#include "Semantic/TypeChecker.hpp"
#include <cstddef>
#include <span>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

class SemanticAnalyzer : public ASTVisitor
{
    public:
        explicit SemanticAnalyzer(ASTNode *root, Arena &arena);
        ~SemanticAnalyzer() override                                   = default;
        SemanticAnalyzer(const SemanticAnalyzer &)                     = delete;
        auto operator=(const SemanticAnalyzer &) -> SemanticAnalyzer & = delete;
        SemanticAnalyzer(SemanticAnalyzer &&)                          = delete;
        auto operator=(SemanticAnalyzer &&) -> SemanticAnalyzer &      = delete;

        [[nodiscard]] auto errors() const noexcept -> std::span<const SemanticError>;
        [[nodiscard]] auto symbolTable() const noexcept -> const SymbolTable &;
        [[nodiscard]] auto symbolTable()       noexcept ->       SymbolTable &;
        [[nodiscard]] auto hasErrors()   const noexcept -> bool;

    private:
        Arena                  &arena_;
        StringInterner          interner_;
        SymbolTable             symbolTable_;
        SemanticErrorCollector  errorCollector_;
        TypeChecker             typeChecker_;

        std::string_view        currentClass_;
        std::string_view        currentFunction_;
        const FunctionEntry    *currentFunctionSignature_ = nullptr;
        bool                    hasReturnStatement_ = false;
        bool                    processingDuplicateClassDecl_ = false;

        std::pmr::unordered_set<std::string_view> validatedClassDecls_;
        std::pmr::unordered_map<const ASTNode *, FunctionEntry *> preRegisteredFunctionDefs_;

        void analyze(ASTNode *root);

        void visit(ASTNode         &node) override;
        void visit(ProgNode        &node) override;
        void visit(ClassDeclNode   &node) override;
        void visit(FuncDefListNode &node) override;
        void visit(FuncDefNode     &node) override;
        void visit(FuncDeclNode    &node) override;
        void visit(VarDeclNode     &node) override;
        void visit(StatBlockNode   &node) override;
        void visit(IdNode          &node) override;
        void visit(AssignStatNode  &node) override;
        void visit(IfStatNode      &node) override;
        void visit(WhileStatNode   &node) override;
        void visit(GetStatNode     &node) override;
        void visit(PutStatNode     &node) override;
        void visit(ReturnStatNode  &node) override;
        void visit(FCallNode       &node) override;
        void visit(DotNode         &node) override;

        void visitMainBody(ASTNode &node);
        void visitFunctionBody(ASTNode &node);
        void visitIOStatement(ASTNode &node);

        void preRegisterClass(ASTNode &node);
        void preRegisterFunctionDefinition(ASTNode &node);
        void validateClassInheritance(ClassEntry &classInfo, size_t classLine, size_t classCol);
        void processClassMemberList(const ASTNode &membList, ClassEntry &classInfo);
        void processMemberVarDecl(ASTNode &memberNode, Visibility vis, ClassEntry &classInfo);
        void processMemberMethodDecl(ASTNode &memberNode, Visibility vis, ClassEntry &classInfo);
        void validateMethodDefinition(const FunctionEntry &sig, ASTNode &node);
        void registerFunctionParameters(const FunctionEntry &sig);
        void setupMethodContext(const FunctionEntry &sig, std::string_view ownerClass);
        void addClassMembersToCurrentScope(std::string_view className);
        void addClassMembersRecursive(const ClassEntry *classInfo, Scope *currentScope, std::pmr::unordered_set<std::string_view> &visited);
        void validateFunctionSignatureTypes(const FunctionEntry &sig, ASTNode &node);

        auto processVarDecl(ASTNode &node, SymbolKind kind) -> SymbolEntry *;
        [[nodiscard]] auto extractFunctionSignature(ASTNode &node) -> FunctionEntry *;
        [[nodiscard]] auto extractParameter(ASTNode &node) -> ParameterEntry *;

        [[nodiscard]] auto resolveMethodOwnerClass(std::string_view funcName) const -> std::string_view;

        void checkCircularInheritance();
        void checkCircularClassDependencies();
        void validateMemberShadowing();
        void checkUndefinedMemberMethodDeclarations();
        [[nodiscard]] auto hasCircularInheritance(std::string_view className,
                                                  std::unordered_set<std::string_view> &visited)
                                                  const -> bool;
        [[nodiscard]] auto hasInheritancePath(std::string_view startClass,
                                              std::string_view targetClass,
                                              std::unordered_set<std::string_view> &visited) const
                                              -> bool;
        [[nodiscard]] auto hasCircularClassDependency(std::string_view className,
                                                      std::unordered_set<std::string_view> &visited,
                                                      std::unordered_set<std::string_view> &onPath) const
                                                      -> bool;

        void incrementClassReference(std::string_view className);
        void incrementFunctionReference(std::string_view funcName);
        void incrementMethodReference(ClassEntry &classInfo, std::string_view methodName);
        [[nodiscard]] auto findInheritedMemberOwner(const ClassEntry &classInfo,
                                std::string_view memberName,
                                std::unordered_set<std::string_view> &visited) const
                                -> std::string_view;
        [[nodiscard]] auto findInheritedMethodOwner(const ClassEntry &classInfo,
                                const FunctionEntry &methodSig,
                                std::unordered_set<std::string_view> &visited) const
                                -> std::string_view;

        [[nodiscard]] static auto resolvePosition(const ASTNode *node, const ASTNode *fallback = nullptr)
                                                  -> std::pair<size_t, size_t>;

        [[nodiscard]] static auto findChildData(const ASTNode &node, ASTNodeType type) -> std::string_view;
        [[nodiscard]] static auto extractInheritance(const ASTNode &node, Arena &arena) -> std::span<const std::string_view>;
        [[nodiscard]] static auto extractDimensions(const ASTNode *dimListNode, Arena &arena) -> std::span<const int>;
        [[nodiscard]] static auto extractTypeName(const ASTNode &typeNode) noexcept -> std::string_view;
        [[nodiscard]] static auto isTypeNode(const ASTNode &node) noexcept -> bool;
        [[nodiscard]] static auto isValueTypeNode(const ASTNode &node) noexcept -> bool;

        [[nodiscard]] static auto normalizeMemberCallExpr(ASTNode &node) -> ASTNode &;
        [[nodiscard]] static auto functionSignaturesMatch(const FunctionEntry &lhs, const FunctionEntry &rhs) noexcept -> bool;
};

static_assert(!std::is_copy_constructible_v<SemanticAnalyzer>, "SemanticAnalyzer must not be copy-constructible");

#endif /* COMPILER_SEMANTIC_SEMANTICANALYZER_HPP_ */
