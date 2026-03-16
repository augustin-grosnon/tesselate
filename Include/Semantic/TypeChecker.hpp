#ifndef COMPILER_SEMANTIC_TYPECHECKER_HPP_
#define COMPILER_SEMANTIC_TYPECHECKER_HPP_

#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTable.hpp"
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

class ASTNode;

struct TypeInfo
{
    std::string_view baseType;
    bool             isArray    = false;
    std::vector<int> dimensions;
    bool             isFunction = false;
    std::string_view returnType;
};

static_assert(std::is_move_constructible_v<TypeInfo>, "TypeInfo must be move-constructible");

[[nodiscard]] inline auto makeTypeInfo(const SymbolEntry &sym) -> TypeInfo
{
    return TypeInfo{
        .baseType   = sym.type,
        .isArray    = sym.isArray,
        .dimensions = std::vector<int>(sym.dimensions.begin(), sym.dimensions.end()),
        .isFunction = (sym.kind == SymbolKind::Function || sym.kind == SymbolKind::Method),
        .returnType = sym.returnType
    };
}

[[nodiscard]] inline auto makeScalarTypeInfo(std::string_view type) noexcept -> TypeInfo
{
    return TypeInfo{.baseType=type, .isArray=false, .dimensions={}, .isFunction=false, .returnType={}};
}

[[nodiscard]] inline auto makeFuncTypeInfo(std::string_view returnType) noexcept -> TypeInfo
{
    return TypeInfo{.baseType=returnType, .isArray=false, .dimensions={}, .isFunction=true, .returnType=returnType};
}

class TypeChecker
{
    public:
        TypeChecker(SymbolTable &symbolTable, SemanticErrorCollector &errors);
        ~TypeChecker()                                       = default;
        TypeChecker(const TypeChecker &)                     = delete;
        auto operator=(const TypeChecker &) -> TypeChecker & = delete;
        TypeChecker(TypeChecker &&)                          = delete;
        auto operator=(TypeChecker &&) -> TypeChecker &      = delete;

        void setCurrentClassContext(std::string_view className);
        void clearCurrentClassContext();

        auto inferType(ASTNode &node) -> std::optional<TypeInfo>;

        auto checkAssignment(const TypeInfo &left, const TypeInfo &right, size_t line, size_t column, size_t length) -> bool;

        auto checkReturnType(std::string_view expectedType, const std::optional<TypeInfo> &actualType, size_t line, size_t column) -> bool;

        [[nodiscard]] auto checkArrayAccess(const TypeInfo &arrayType, size_t indexCount,
                                            size_t line, size_t column, size_t length)
                                            -> std::optional<TypeInfo>;

        [[nodiscard]] static auto isTypeCompatible(std::string_view expected, std::string_view actual) noexcept -> bool;
        [[nodiscard]] static auto isNumericType(std::string_view type) noexcept -> bool;
        [[nodiscard]] static auto isBuiltInType(std::string_view type) noexcept -> bool;
        [[nodiscard]] auto typeExists(std::string_view type) const noexcept -> bool;

    private:
        SymbolTable            &symbolTable_;
        SemanticErrorCollector &errors_;
        std::string_view        currentClassContext_;

        [[nodiscard]] auto inferIdentifierType(ASTNode &node)   -> std::optional<TypeInfo>;
        [[nodiscard]] auto inferArithmeticType(ASTNode &node)   -> std::optional<TypeInfo>;
        [[nodiscard]] auto inferFunctionCallType(ASTNode &node) -> std::optional<TypeInfo>;
        [[nodiscard]] auto inferMemberAccessType(ASTNode &node) -> std::optional<TypeInfo>;

        void validateArgumentList(std::span<const ParameterEntry> expectedParams,
                                  const ASTNode *argListNode,
                                  size_t errorLine, size_t errorColumn,
                                  size_t errorLength);

        [[nodiscard]] auto resolveStandaloneMethodCall(const ASTNode   &dotNode,
                                                       std::string_view methodName,
                                                       const ASTNode   *argListNode,
                                                       size_t           errorLine,
                                                       size_t           errorColumn)
                                                       -> std::optional<TypeInfo>;
        [[nodiscard]] static auto lookupClassMethod(ClassEntry       &classInfo,
                                                    std::string_view  methodName)
                                                    -> const FunctionEntry *;
        [[nodiscard]] static auto extractMemberName(ASTNode  &memberNode,
                                                    ASTNode *&callNode) noexcept
                                                    -> std::string_view;
        [[nodiscard]] auto resolveClassMemberType(ClassEntry       &classInfo,
                                                  const ASTNode    &memberNode,
                                                  std::string_view  memberName,
                                                  ASTNode          *callNode,
                                                  std::string_view  ownerTypeName)
                                                  -> std::optional<TypeInfo>;
        void checkMemberVisibility(const SymbolEntry   *memberSym,
                                   const FunctionEntry *methodEntry,
                                   std::string_view     memberName,
                                   std::string_view     ownerTypeName,
                                   const ASTNode       &memberNode);
};

static_assert(!std::is_copy_constructible_v<TypeChecker>, "TypeChecker must not be copy-constructible");

#endif /* COMPILER_SEMANTIC_TYPECHECKER_HPP_ */
