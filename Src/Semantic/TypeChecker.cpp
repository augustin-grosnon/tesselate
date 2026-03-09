#include "Semantic/TypeChecker.hpp"
#include "AST/ASTNode.hpp"
#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTable.hpp"
#include <format>
#include <optional>
#include <string_view>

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
    switch (node.getType())
    {
        case ASTNodeType::IntLit:
            return TypeInfo{"integer", false, {}, false, {}};

        case ASTNodeType::FloatLit:
            return TypeInfo{"float", false, {}, false, {}};

        case ASTNodeType::Id:
            return inferIdentifierType(node);

        case ASTNodeType::AddOp:
        case ASTNodeType::MultOp:
            return inferArithmeticType(node);

        case ASTNodeType::RelOp:
        case ASTNodeType::RelExpr:
        case ASTNodeType::Not:
            return TypeInfo{"integer", false, {}, false, {}};

        case ASTNodeType::Sign:
            if (!node.getChildren().empty())
            {
                return inferType(*node.getChildren().front());
            }
            return std::nullopt;

        case ASTNodeType::FCall:
            return inferFunctionCallType(node);

        case ASTNodeType::Dot:
            return inferMemberAccessType(node);

        default:
            return std::nullopt;
    }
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

    TypeInfo info;
    info.baseType   = sym->type;
    info.isArray    = sym->isArray;
    info.dimensions = std::vector<int>(sym->dimensions.begin(), sym->dimensions.end());
    info.isFunction = (sym->kind == SymbolKind::Function || sym->kind == SymbolKind::Method);
    info.returnType = sym->returnType;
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
        const std::string_view op = node.getData().empty()
            ? (node.getType() == ASTNodeType::AddOp ? "+" : "*")
            : node.getData();
        errors_.invalidOperandType(op, badType, node.getLine(), node.getColumn());
        return std::nullopt;
    }

    const bool isFloat = (leftType->baseType == "float" || rightType->baseType == "float");
    return TypeInfo{isFloat ? "float" : "integer", false, {}, false, {}};
}

auto TypeChecker::inferFunctionCallType(ASTNode &node) -> std::optional<TypeInfo>
{
    const auto children = node.getChildren();

    const ASTNode *funcNameNode = nullptr;
    for (const ASTNode *child : children)
    {
        if (child && child->getType() == ASTNodeType::Id)
        {
            funcNameNode = child;
            break;
        }
    }

    if (funcNameNode == nullptr || funcNameNode->getData().empty()) { return std::nullopt; }

    const std::string_view funcName = funcNameNode->getData();
    const size_t nameLine   = funcNameNode->getLine();
    const size_t nameColumn = funcNameNode->getColumn();

    const SymbolEntry *scopeSym = symbolTable_.lookupSymbol(funcName, node.getLine());
    std::string_view returnType;
    std::span<const ParameterEntry> parameters;

    if (scopeSym != nullptr &&
        (scopeSym->kind == SymbolKind::Function || scopeSym->kind == SymbolKind::Method))
    {
        returnType  = scopeSym->returnType;
        parameters  = scopeSym->parameters;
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

    const ASTNode *argListNode = nullptr;
    for (const ASTNode *child : children)
    {
        if (child && child->getType() == ASTNodeType::AParams)
        {
            argListNode = child;
            break;
        }
    }

    const size_t actualArgCount = argListNode ? argListNode->getChildren().size() : 0;
    const size_t expectedArgCount = parameters.size();

    if (actualArgCount != expectedArgCount)
    {
        errors_.argumentCountMismatch(expectedArgCount, actualArgCount,
                                      nameLine, nameColumn, funcName.size());
    }
    else if (argListNode != nullptr)
    {
        const auto argChildren = argListNode->getChildren();
        for (size_t i = 0; i < actualArgCount; ++i)
        {
            auto argType = inferType(*argChildren[i]);
            if (!argType) { continue; }
            if (!isTypeCompatible(parameters[i].type, argType->baseType))
            {
                errors_.argumentTypeMismatch(
                    parameters[i].name, parameters[i].type, argType->baseType,
                    argChildren[i]->getLine(), argChildren[i]->getColumn(),
                    std::max(argChildren[i]->getData().size(), size_t{1}));
            }
        }
    }

    return TypeInfo{returnType, false, {}, false, {}};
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

    const ASTNode &memberNode  = *children[1];
    const bool     isCallExpr  = children.size() > 2 && children[2]->getType() == ASTNodeType::FCall;
    ASTNode *      callNode    = isCallExpr ? children[2] : nullptr;

    std::string_view memberName;
    if (memberNode.getType() == ASTNodeType::Id)
    {
        memberName = memberNode.getData();
    }
    else if (memberNode.getType() == ASTNodeType::FCall)
    {
        for (const ASTNode *child : memberNode.getChildren())
        {
            if (child && child->getType() == ASTNodeType::Id)
            {
                memberName = child->getData();
                callNode   = children[1];
                break;
            }
        }
    }

    if (memberName.empty()) { return std::nullopt; }

    const SymbolEntry   *memberSym    = nullptr;
    const FunctionEntry *methodEntry  = nullptr;

    auto memberIt = classInfo->members.find(memberName);
    if (memberIt != classInfo->members.end()) { memberSym = (*memberIt).second; }

    if (memberSym == nullptr)
    {
        auto methodIt = classInfo->methods.find(memberName);
        if (methodIt == classInfo->methods.end())
        {
            const std::string_view qualName = std::string_view{std::format("{}::{}", objectType->baseType, memberName)};
            methodIt = classInfo->methods.find(qualName);
        }
        if (methodIt != classInfo->methods.end()) { methodEntry = (*methodIt).second; }
    }

    if (memberSym == nullptr && methodEntry == nullptr)
    {
        errors_.undefinedMember(memberName, objectType->baseType,
                                memberNode.getLine(), memberNode.getColumn());
        return std::nullopt;
    }

    const Visibility vis = memberSym ? memberSym->visibility
                                     : (methodEntry ? methodEntry->visibility : Visibility::Public);
    if (vis == Visibility::Private && currentClassContext_ != objectType->baseType)
    {
        errors_.privateMemberAccess(memberName, objectType->baseType,
                                    memberNode.getLine(), memberNode.getColumn());
    }

    if (methodEntry != nullptr)
    {
        if (callNode != nullptr)
        {
            const ASTNode *argList = nullptr;
            for (const ASTNode *child : callNode->getChildren())
            {
                if (child && child->getType() == ASTNodeType::AParams)
                {
                    argList = child;
                    break;
                }
            }

            const size_t actualArgs   = argList ? argList->getChildren().size() : 0;
            const size_t expectedArgs = methodEntry->parameters.size();

            if (actualArgs != expectedArgs)
            {
                errors_.argumentCountMismatch(expectedArgs, actualArgs,
                                              memberNode.getLine(), memberNode.getColumn(),
                                              memberName.size());
            }
            else if (argList != nullptr)
            {
                const auto argChildren = argList->getChildren();
                for (size_t i = 0; i < actualArgs; ++i)
                {
                    auto argType = inferType(*argChildren[i]);
                    if (!argType) { continue; }
                    if (!isTypeCompatible(methodEntry->parameters[i].type, argType->baseType))
                    {
                        errors_.argumentTypeMismatch(
                            methodEntry->parameters[i].name,
                            methodEntry->parameters[i].type,
                            argType->baseType,
                            argChildren[i]->getLine(), argChildren[i]->getColumn(),
                            std::max(argChildren[i]->getData().size(), size_t{1}));
                    }
                }
            }
        }

        return TypeInfo{methodEntry->returnType, false, {}, true, methodEntry->returnType};
    }

    return TypeInfo{memberSym->type, memberSym->isArray,
                    std::vector<int>(memberSym->dimensions.begin(), memberSym->dimensions.end()),
                    false, {}};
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
        return TypeInfo{arrayType.baseType, false, {}, false, {}};
    }

    TypeInfo result;
    result.baseType  = arrayType.baseType;
    result.isArray   = true;
    result.dimensions = std::vector<int>(
        arrayType.dimensions.begin() + static_cast<ptrdiff_t>(indexCount),
        arrayType.dimensions.end());
    return result;
}

auto TypeChecker::isTypeCompatible(std::string_view expected, std::string_view actual) const noexcept -> bool
{
    if (expected == actual) { return true; }
    if (expected == "float" && actual == "integer") { return true; }
    return false;
}

auto TypeChecker::isNumericType(std::string_view type) const noexcept -> bool
{
    return type == "integer" || type == "float";
}

auto TypeChecker::isBuiltInType(std::string_view type) const noexcept -> bool
{
    return type == "integer" || type == "float" || type == "void";
}

auto TypeChecker::typeExists(std::string_view type) const noexcept -> bool
{
    return isBuiltInType(type) || symbolTable_.lookupClass(type) != nullptr;
}
