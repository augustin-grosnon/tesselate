#ifndef COMPILER_SEMANTIC_TYPECHECKER_HPP_
#define COMPILER_SEMANTIC_TYPECHECKER_HPP_

#include "AST/ASTNode.hpp"
#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTable.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

class ASTNode;
class IntLitNode;
class FloatLitNode;
class IdNode;
class AddOpNode;
class MultOpNode;
class RelExprNode;
class RelOpNode;
class NotNode;
class SignNode;
class FCallNode;
class DotNode;
class DataMemberNode;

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

        [[nodiscard]] auto isAssignableType(std::string_view expected, std::string_view actual) const -> bool;

    private:
        struct FloatParseResult
        {
            std::optional<long double> value;
            bool overflow = false;
        };

        using InferTypeDispatchFn = auto (*)(TypeChecker &typeChecker, ASTNode &node) -> std::optional<TypeInfo>;

        SymbolTable            &symbolTable_;
        SemanticErrorCollector &errors_;
        std::string_view        currentClassContext_;

        template<typename Node>
        [[nodiscard]] static auto inferTypeAs(TypeChecker &typeChecker, ASTNode &node) -> std::optional<TypeInfo>
        {
            return typeChecker.inferTypeImpl(static_cast<Node&>(node));
        }

        [[nodiscard]] static auto inferTypeUnknown(TypeChecker &typeChecker, ASTNode &node) -> std::optional<TypeInfo>;

        [[nodiscard]] static auto inferTypeImpl(ASTNode &node)         -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferTypeImpl(IntLitNode &node)      -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferTypeImpl(FloatLitNode &node)    -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferTypeImpl(IdNode &node)          -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferTypeImpl(AddOpNode &node)       -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferTypeImpl(MultOpNode &node)      -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferTypeImpl(RelExprNode &node)     -> std::optional<TypeInfo>;
        [[nodiscard]] static auto inferTypeImpl(RelOpNode &node)       -> std::optional<TypeInfo>;
        [[nodiscard]] static auto inferTypeImpl(NotNode &node)         -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferTypeImpl(SignNode &node)        -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferTypeImpl(FCallNode &node)       -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferTypeImpl(DotNode &node)         -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferTypeImpl(DataMemberNode &node)  -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferIdentifierType(ASTNode &node)   -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferArithmeticType(ASTNode &node)   -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferFunctionCallType(ASTNode &node) -> std::optional<TypeInfo>;
        [[nodiscard]] auto        inferMemberAccessType(ASTNode &node) -> std::optional<TypeInfo>;

        static constexpr auto inferTypeDispatchTable_ = []
        -> std::array<InferTypeDispatchFn, static_cast<size_t>(ASTNodeType::Unknown) + 1> {
            std::array<InferTypeDispatchFn, static_cast<size_t>(ASTNodeType::Unknown) + 1> table{};
            table.fill(&TypeChecker::inferTypeUnknown);

            table[static_cast<size_t>(ASTNodeType::IntLit)]     = &TypeChecker::inferTypeAs<IntLitNode>;
            table[static_cast<size_t>(ASTNodeType::FloatLit)]   = &TypeChecker::inferTypeAs<FloatLitNode>;
            table[static_cast<size_t>(ASTNodeType::Id)]         = &TypeChecker::inferTypeAs<IdNode>;
            table[static_cast<size_t>(ASTNodeType::AddOp)]      = &TypeChecker::inferTypeAs<AddOpNode>;
            table[static_cast<size_t>(ASTNodeType::MultOp)]     = &TypeChecker::inferTypeAs<MultOpNode>;
            table[static_cast<size_t>(ASTNodeType::RelExpr)]    = &TypeChecker::inferTypeAs<RelExprNode>;
            table[static_cast<size_t>(ASTNodeType::RelOp)]      = &TypeChecker::inferTypeAs<RelOpNode>;
            table[static_cast<size_t>(ASTNodeType::Not)]        = &TypeChecker::inferTypeAs<NotNode>;
            table[static_cast<size_t>(ASTNodeType::Sign)]       = &TypeChecker::inferTypeAs<SignNode>;
            table[static_cast<size_t>(ASTNodeType::FCall)]      = &TypeChecker::inferTypeAs<FCallNode>;
            table[static_cast<size_t>(ASTNodeType::Dot)]        = &TypeChecker::inferTypeAs<DotNode>;
            table[static_cast<size_t>(ASTNodeType::DataMember)] = &TypeChecker::inferTypeAs<DataMemberNode>;

            return table;
        }();

        static_assert(inferTypeDispatchTable_.size() == static_cast<size_t>(ASTNodeType::Unknown) + 1,
                      "TypeChecker dispatch table size must match ASTNodeType");
        static_assert(inferTypeDispatchTable_[static_cast<size_t>(ASTNodeType::Unknown)] == &TypeChecker::inferTypeUnknown,
                      "TypeChecker unknown-node dispatch must stay mapped to inferTypeUnknown");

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
        auto resolveOverloadedFunctionCandidate(std::span<const FunctionEntry * const> candidates,
                                                const ASTNode *argListNode,
                                                size_t errorLine,
                                                size_t errorColumn,
                                                std::string_view callableName,
                                                bool memberCall,
                                                std::string_view ownerTypeName)
                                                -> const FunctionEntry *;
        auto argumentsMatchParameters(std::span<const ParameterEntry> expectedParams,
                                      const ASTNode *argListNode)
                                      -> bool;
        [[nodiscard]] static auto functionSignaturesMatch(const FunctionEntry &lhs,
                                                          const FunctionEntry &rhs) noexcept
                                                          -> bool;
        [[nodiscard]] auto classInheritsFrom(std::string_view childClass,
                                             std::string_view parentClass,
                                             std::unordered_set<std::string_view> &visited) const
                                             -> bool;
        [[nodiscard]] static auto lookupClassMethod(const ClassEntry &classInfo,
                                std::string_view  methodName)
                                -> const FunctionEntry *;
        [[nodiscard]] static auto lookupClassMember(const ClassEntry &classInfo,
                                std::string_view  memberName)
                                -> const SymbolEntry *;
        void collectMethodCandidates(const ClassEntry                      &classInfo,
                         std::string_view                       methodName,
                         std::vector<const FunctionEntry *>    &entries,
                         std::vector<std::string_view>         &owners,
                         std::unordered_set<std::string_view>  &visited) const;
        void collectMemberCandidates(const ClassEntry                      &classInfo,
                         std::string_view                       memberName,
                         std::vector<const SymbolEntry *>      &entries,
                         std::vector<std::string_view>         &owners,
                         std::unordered_set<std::string_view>  &visited) const;
        [[nodiscard]] auto resolveMethodInHierarchy(const ClassEntry &classInfo,
                                std::string_view   methodName,
                                const ASTNode     *argListNode,
                                size_t             line,
                                size_t             column,
                                std::string_view  &ownerClass,
                                bool              &hasDiagnostic)
                                -> const FunctionEntry *;
        [[nodiscard]] auto resolveMemberInHierarchy(const ClassEntry &classInfo,
                                std::string_view   memberName,
                                size_t             line,
                                size_t             column,
                                std::string_view  &ownerClass,
                                bool              &hasDiagnostic)
                                -> const SymbolEntry *;
        [[nodiscard]] static auto extractMemberName(ASTNode  &memberNode,
                                                    ASTNode *&callNode) noexcept
                                                    -> std::string_view;
        [[nodiscard]] static auto resolveNodePosition(const ASTNode &node) noexcept -> std::pair<size_t, size_t>;
        [[nodiscard]] static auto parseInt64Literal(std::string_view sv) -> std::optional<int64_t>;
        [[nodiscard]] static auto parseFloatLiteral(std::string_view sv) -> FloatParseResult;
        [[nodiscard]] static auto evalConstIntegerExpr(ASTNode &node) -> std::optional<int64_t>;
        void validateArrayIndices(ASTNode *indexListNode,
                                  size_t fallbackLine, size_t fallbackColumn, size_t fallbackLength,
                                  std::span<const int> expectedDimensions = {});
        [[nodiscard]] auto resolveClassMemberType(ClassEntry       &classInfo,
                                                  ASTNode          &memberNode,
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
