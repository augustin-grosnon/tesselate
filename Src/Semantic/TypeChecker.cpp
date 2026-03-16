#include "AST/ASTFilters.hpp"
#include "AST/ASTNode.hpp"
#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTable.hpp"
#include "Semantic/TypeChecker.hpp"
#include "Utils/Ranges/Algorithms.hpp"
#include "Utils/Str/Str.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

TypeChecker::TypeChecker(SymbolTable &symbolTable, SemanticErrorCollector &errors)
    : symbolTable_(symbolTable)
    , errors_(errors)
{
}

void TypeChecker::setCurrentClassContext(std::string_view className)
{
    currentClassContext_ = className;
}

void TypeChecker::clearCurrentClassContext()
{
    currentClassContext_ = {};
}

auto TypeChecker::inferType(ASTNode &node) -> std::optional<TypeInfo>
{
    const auto idx = static_cast<size_t>(std::to_underlying(node.getType()));
    return (idx < inferTypeDispatchTable_.size())
        ? inferTypeDispatchTable_[idx](*this, node)
        : inferTypeUnknown(*this, node);
}

auto TypeChecker::inferTypeUnknown(TypeChecker &typeChecker, ASTNode &node) -> std::optional<TypeInfo>
{
    (void)typeChecker;
    return inferTypeImpl(node);
}

auto TypeChecker::inferTypeImpl(ASTNode &node) -> std::optional<TypeInfo>
{
    (void)node;
    return std::nullopt;
}

auto TypeChecker::inferTypeImpl(IntLitNode &node) -> std::optional<TypeInfo>
{
    (void)node;
    return makeScalarTypeInfo("integer");
}

auto TypeChecker::inferTypeImpl(FloatLitNode &node) -> std::optional<TypeInfo>
{
    (void)node;
    return makeScalarTypeInfo("float");
}

auto TypeChecker::inferTypeImpl(IdNode &node) -> std::optional<TypeInfo>
{
    return inferIdentifierType(node);
}

auto TypeChecker::inferTypeImpl(AddOpNode &node) -> std::optional<TypeInfo>
{
    return inferArithmeticType(node);
}

auto TypeChecker::inferTypeImpl(MultOpNode &node) -> std::optional<TypeInfo>
{
    return inferArithmeticType(node);
}

auto TypeChecker::inferTypeImpl(RelExprNode &node) -> std::optional<TypeInfo>
{
    (void)node;
    return makeScalarTypeInfo("integer");
}

auto TypeChecker::inferTypeImpl(RelOpNode &node) -> std::optional<TypeInfo>
{
    (void)node;
    return makeScalarTypeInfo("integer");
}

auto TypeChecker::inferTypeImpl(NotNode &node) -> std::optional<TypeInfo>
{
    (void)node;
    return makeScalarTypeInfo("integer");
}

auto TypeChecker::inferTypeImpl(SignNode &node) -> std::optional<TypeInfo>
{
    if (!node.getChildren().empty())
    {
        return inferType(*node.getChildren().front());
    }
    return std::nullopt;
}

auto TypeChecker::inferTypeImpl(FCallNode &node) -> std::optional<TypeInfo>
{
    return inferFunctionCallType(node);
}

auto TypeChecker::inferTypeImpl(DotNode &node) -> std::optional<TypeInfo>
{
    return inferMemberAccessType(node);
}

auto TypeChecker::inferIdentifierType(ASTNode &node) -> std::optional<TypeInfo>
{
    const std::string_view name = node.getData();
    if (name.empty()) { return std::nullopt; }

    SymbolEntry *sym = symbolTable_.lookupSymbol(name, node.getLine());
    if (sym == nullptr)
    {
        const auto [line, column] = std::pair{node.getLine(), node.getColumn()};
        errors_.undeclaredVariable(name, line, column);
        return std::nullopt;
    }

    TypeInfo info = makeTypeInfo(*sym);
    return info;
}

auto TypeChecker::inferArithmeticType(ASTNode &node) -> std::optional<TypeInfo>
{
    const auto children = node.getChildren();
    if (children.size() < 2) { return std::nullopt; }

    auto leftType  = inferType(*children[0]);
    auto rightType = inferType(*children[1]);

    if (!leftType || !rightType) { return std::nullopt; }

    if (!isNumericType(leftType->baseType) || !isNumericType(rightType->baseType))
    {
        const std::string_view badType = !isNumericType(leftType->baseType) ? leftType->baseType : rightType->baseType;
        std::string_view op = node.getData();
        if (op.empty()) { op = (node.getType() == ASTNodeType::AddOp) ? "+" : "*"; }
        errors_.invalidOperandType(op, badType, node.getLine(), node.getColumn());
        return std::nullopt;
    }

    const bool isFloat = (leftType->baseType == "float" || rightType->baseType == "float");
    return makeScalarTypeInfo(isFloat ? "float" : "integer");
}

auto TypeChecker::inferFunctionCallType(ASTNode &node) -> std::optional<TypeInfo>
{
    const ASTNode *funcNameNode = node.findFirstChild(ASTNodeType::Id);
    if (funcNameNode == nullptr || funcNameNode->getData().empty()) { return std::nullopt; }

    const std::string_view funcName   = funcNameNode->getData();
    const size_t           nameLine   = funcNameNode->getLine();
    const size_t           nameColumn = funcNameNode->getColumn();

    const ASTNode *argListNode = node.findFirstChild(ASTNodeType::AParams);
    const ASTNode *dotChild    = node.findFirstChild(ASTNodeType::Dot);

    if (dotChild != nullptr)
    {
        return resolveStandaloneMethodCall(*dotChild, funcName, argListNode, nameLine, nameColumn);
    }

    const SymbolEntry              *scopeSym   = symbolTable_.lookupSymbol(funcName, node.getLine());
    std::string_view                returnType;
    std::span<const ParameterEntry> parameters;

    if (scopeSym != nullptr &&
        (scopeSym->kind == SymbolKind::Function || scopeSym->kind == SymbolKind::Method))
    {
        returnType = scopeSym->returnType;
        parameters = scopeSym->parameters;
    }
    else
    {
        const FunctionEntry *funcEntry = symbolTable_.lookupFunction(funcName);
        if (funcEntry == nullptr)
        {
            errors_.undeclaredFunction(funcName, nameLine, nameColumn);
            return std::nullopt;
        }
        returnType = funcEntry->returnType;
        parameters = funcEntry->parameters;
    }

    validateArgumentList(parameters, argListNode, nameLine, nameColumn, funcName.size());

    return makeScalarTypeInfo(returnType);
}

auto TypeChecker::inferMemberAccessType(ASTNode &node) -> std::optional<TypeInfo>
{
    const auto children = node.getChildren();
    if (children.size() < 2) { return std::nullopt; }

    auto objectType = inferType(*children[0]);
    if (!objectType) { return std::nullopt; }

    ClassEntry *classInfo = symbolTable_.lookupClass(objectType->baseType);
    if (classInfo == nullptr)
    {
        errors_.add(SemanticErrorKind::InvalidMemberAccess,
                    std::format("Type '{}' has no members", objectType->baseType),
                    node.getLine(), node.getColumn(), objectType->baseType.size());
        return std::nullopt;
    }

    ASTNode          *memberNode = children[1];
    ASTNode          *callNode   = (children.size() > 2 && children[2]->getType() == ASTNodeType::FCall)
                                   ? children[2] : nullptr;

    const std::string_view memberName = extractMemberName(*memberNode, callNode);
    if (memberName.empty()) { return std::nullopt; }

    return resolveClassMemberType(*classInfo, *memberNode, memberName, callNode, objectType->baseType);
}

auto TypeChecker::checkAssignment(const TypeInfo &left, const TypeInfo &right,
                                  size_t line, size_t column, size_t length) -> bool
{
    if (!isTypeCompatible(left.baseType, right.baseType))
    {
        errors_.typeMismatch(left.baseType, right.baseType, line, column, length);
        return false;
    }

    if (left.isArray != right.isArray)
    {
        errors_.add(SemanticErrorKind::TypeMismatch, "Array type mismatch", line, column, length);
        return false;
    }

    if (left.isArray && right.isArray &&
        left.dimensions.size() != right.dimensions.size())
    {
        errors_.arrayDimensionMismatch(left.dimensions.size(), right.dimensions.size(),
                                       line, column, length);
        return false;
    }

    return true;
}

auto TypeChecker::checkReturnType(std::string_view expectedType,
                                  const std::optional<TypeInfo> &actualType,
                                  size_t line, size_t column) -> bool
{
    if (!actualType)
    {
        if (expectedType != "void")
        {
            errors_.add(SemanticErrorKind::InvalidReturnType,
                        std::format("Expected return type '{}', got 'void'", expectedType),
                        line, column, 6);
            return false;
        }
        return true;
    }

    if (!isTypeCompatible(expectedType, actualType->baseType))
    {
        errors_.add(SemanticErrorKind::InvalidReturnType,
                    std::format("Expected return type '{}', got '{}'", expectedType, actualType->baseType),
                    line, column, 6);
        return false;
    }

    return true;
}

auto TypeChecker::checkArrayAccess(const TypeInfo &arrayType, size_t indexCount,
                                   size_t line, size_t column, size_t length) -> std::optional<TypeInfo>
{
    if (!arrayType.isArray)
    {
        errors_.nonArrayIndexed(arrayType.baseType, line, column, length);
        return std::nullopt;
    }

    if (indexCount > arrayType.dimensions.size())
    {
        errors_.arrayDimensionMismatch(arrayType.dimensions.size(), indexCount,
                                       line, column, length);
        return std::nullopt;
    }

    if (indexCount == arrayType.dimensions.size())
    {
        return makeScalarTypeInfo(arrayType.baseType);
    }

    TypeInfo result;
    result.baseType  = arrayType.baseType;
    result.isArray   = true;
    result.dimensions = std::vector<int>(
        arrayType.dimensions.begin() + static_cast<ptrdiff_t>(indexCount),
        arrayType.dimensions.end());
    return result;
}

auto TypeChecker::isTypeCompatible(std::string_view expected, std::string_view actual) noexcept -> bool
{
    if (expected == actual) { return true; }
    if (expected == "float" && actual == "integer") { return true; }
    return false;
}

auto TypeChecker::isNumericType(std::string_view type) noexcept -> bool
{
    return type == "integer" || type == "float";
}

auto TypeChecker::isBuiltInType(std::string_view type) noexcept -> bool
{
    return type == "integer" || type == "float" || type == "void";
}

auto TypeChecker::typeExists(std::string_view type) const noexcept -> bool
{
    return isBuiltInType(type) || symbolTable_.lookupClass(type) != nullptr;
}

void TypeChecker::validateArgumentList(std::span<const ParameterEntry> expectedParams,
                                       const ASTNode *argListNode,
                                       size_t errorLine, size_t errorColumn,
                                       size_t errorLength)
{
    const size_t actualCount   = (argListNode != nullptr) ? argListNode->getChildren().size() : 0;
    const size_t expectedCount = expectedParams.size();

    if (actualCount != expectedCount)
    {
        errors_.argumentCountMismatch(expectedCount, actualCount,
                                      errorLine, errorColumn, errorLength);
        return;
    }

    if (argListNode == nullptr) { return; }

    const auto argChildren = argListNode->getChildren();
    for (auto &&[param, argNode] : std::views::zip(expectedParams, argChildren))
    {
        auto argType = inferType(*argNode);
        if (!argType) { continue; }
        if (!isTypeCompatible(param.type, argType->baseType))
        {
            errors_.argumentTypeMismatch(
                param.name, param.type, argType->baseType,
                argNode->getLine(), argNode->getColumn(),
                std::max(argNode->getData().size(), size_t{1}));
        }
    }
}

auto TypeChecker::resolveStandaloneMethodCall(const ASTNode &dotNode,
                                              std::string_view methodName,
                                              const ASTNode   *argListNode,
                                              size_t           errorLine,
                                              size_t           errorColumn)
    -> std::optional<TypeInfo>
{
    const auto dotChildren = dotNode.getChildren();
    if (dotChildren.empty() || dotChildren[0] == nullptr) { return std::nullopt; }

    auto receiverType = inferType(*dotChildren[0]);
    if (!receiverType) { return std::nullopt; }

    ClassEntry *classInfo = symbolTable_.lookupClass(receiverType->baseType);
    if (classInfo == nullptr)
    {
        errors_.add(SemanticErrorKind::InvalidMemberAccess,
                    std::format("Type '{}' has no members", receiverType->baseType),
                    errorLine, errorColumn, methodName.size());
        return std::nullopt;
    }

    const FunctionEntry *methodEntry = lookupClassMethod(*classInfo, methodName);
    if (methodEntry == nullptr)
    {
        errors_.undefinedMember(methodName, receiverType->baseType, errorLine, errorColumn);
        return std::nullopt;
    }

    if (methodEntry->visibility == Visibility::Private && currentClassContext_ != receiverType->baseType)
    {
        errors_.privateMemberAccess(methodName, receiverType->baseType, errorLine, errorColumn);
    }

    validateArgumentList(methodEntry->parameters, argListNode, errorLine, errorColumn, methodName.size());

    return makeFuncTypeInfo(methodEntry->returnType);
}

auto TypeChecker::lookupClassMethod(ClassEntry &classInfo, std::string_view methodName)
    -> const FunctionEntry *
{
    auto it = classInfo.methods.find(methodName);
    if (it != classInfo.methods.end()) { return (*it).second; }

    const auto qualName = utils::str::qualifiedName(classInfo.name, methodName);
    it = classInfo.methods.find(std::string_view{qualName});
    return (it != classInfo.methods.end()) ? (*it).second : nullptr;
}

auto TypeChecker::extractMemberName(ASTNode &memberNode, ASTNode *&callNode) noexcept
    -> std::string_view
{
    if (memberNode.getType() == ASTNodeType::Id)
    {
        return memberNode.getData();
    }

    if (memberNode.getType() == ASTNodeType::FCall)
    {
        const auto idOpt = utils::ranges::firstOrNull(ast::childrenOfType(memberNode, ASTNodeType::Id));
        if (idOpt)
        {
            callNode = &memberNode;
            return (*idOpt)->getData();
        }
    }

    return {};
}

auto TypeChecker::resolveClassMemberType(ClassEntry       &classInfo,
                                         const ASTNode    &memberNode,
                                         std::string_view  memberName,
                                         ASTNode          *callNode,
                                         std::string_view  ownerTypeName)
    -> std::optional<TypeInfo>
{
    const SymbolEntry   *memberSym   = nullptr;
    const FunctionEntry *methodEntry = nullptr;

    const auto memberIt = classInfo.members.find(memberName);
    if (memberIt != classInfo.members.end()) { memberSym = (*memberIt).second; }

    if (memberSym == nullptr) { methodEntry = lookupClassMethod(classInfo, memberName); }

    if (memberSym == nullptr && methodEntry == nullptr)
    {
        errors_.undefinedMember(memberName, ownerTypeName,
                                memberNode.getLine(), memberNode.getColumn());
        return std::nullopt;
    }

    checkMemberVisibility(memberSym, methodEntry, memberName, ownerTypeName, memberNode);

    if (methodEntry != nullptr)
    {
        if (callNode != nullptr)
        {
            const auto *argList = callNode->findFirstChild(ASTNodeType::AParams);
            validateArgumentList(methodEntry->parameters, argList,
                                 memberNode.getLine(), memberNode.getColumn(), memberName.size());
        }
        return makeFuncTypeInfo(methodEntry->returnType);
    }

    return makeTypeInfo(*memberSym);
}

void TypeChecker::checkMemberVisibility(const SymbolEntry   *memberSym,
                                        const FunctionEntry *methodEntry,
                                        std::string_view     memberName,
                                        std::string_view     ownerTypeName,
                                        const ASTNode       &memberNode)
{
    Visibility vis = Visibility::Public;
    if (memberSym  != nullptr) { vis = memberSym->visibility;  }
    else if (methodEntry != nullptr) { vis = methodEntry->visibility; }

    if (vis == Visibility::Private && currentClassContext_ != ownerTypeName)
    {
        errors_.privateMemberAccess(memberName, ownerTypeName,
                                    memberNode.getLine(), memberNode.getColumn());
    }
}

// TODO: check if pipelines could help for anything here, not sure at all
