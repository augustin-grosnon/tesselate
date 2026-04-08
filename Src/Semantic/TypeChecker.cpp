#include "AST/ASTFilters.hpp"
#include "AST/ASTNode.hpp"
#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTable.hpp"
#include "Semantic/TypeChecker.hpp"
#include "Utils/Ranges/Algorithms.hpp"
#include "Utils/Str/Str.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <charconv>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

auto TypeChecker::parseInt64Literal(std::string_view text) -> std::optional<long long>
{
    long long value = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || ptr != text.data() + text.size())
    {
        return std::nullopt;
    }
    return value;
}

auto TypeChecker::parseScaledFixedPoint(std::string_view sv) -> ScaledParseResult
{
    constexpr long long scale = 1000;
    std::string_view t = utils::str::trim(sv);
    if (t.empty())
    {
        return {};
    }

    bool negative = false;
    if (t.front() == '+' || t.front() == '-')
    {
        negative = (t.front() == '-');
        t.remove_prefix(1);
    }

    const size_t dotPos = t.find('.');
    std::string_view intPart = (dotPos == std::string_view::npos) ? t : t.substr(0, dotPos);
    std::string_view fracPart = (dotPos == std::string_view::npos) ? std::string_view{} : t.substr(dotPos + 1);
    if (intPart.empty() && fracPart.empty())
    {
        return {};
    }

    unsigned __int128 intAcc = 0;
    for (const char c : intPart)
    {
        if (c < '0' || c > '9')
        {
            return {};
        }
        intAcc = (intAcc * 10) + static_cast<unsigned>(c - '0');
    }

    unsigned long long frac3 = 0;
    size_t fracDigitsUsed = 0;
    bool roundUp = false;
    for (size_t i = 0; i < fracPart.size(); ++i)
    {
        const char c = fracPart[i];
        if (c < '0' || c > '9')
        {
            return {};
        }

        if (i < 3)
        {
            frac3 = (frac3 * 10ULL) + static_cast<unsigned long long>(c - '0');
            ++fracDigitsUsed;
        }
        else if (i == 3)
        {
            roundUp = (c >= '5');
        }
    }

    while (fracDigitsUsed < 3)
    {
        frac3 *= 10ULL;
        ++fracDigitsUsed;
    }

    unsigned __int128 scaled = intAcc * static_cast<unsigned __int128>(scale) + frac3;
    if (roundUp)
    {
        ++scaled;
    }

    const unsigned __int128 limit = negative
                                        ? static_cast<unsigned __int128>(std::numeric_limits<long long>::max()) + 1U
                                        : static_cast<unsigned __int128>(std::numeric_limits<long long>::max());
    if (scaled > limit)
    {
        return {.value=std::nullopt, .overflow=true};
    }

    if (negative)
    {
        if (scaled == static_cast<unsigned __int128>(std::numeric_limits<long long>::max()) + 1U)
        {
            return {.value=std::numeric_limits<long long>::min(), .overflow=false};
        }
        return {.value=-static_cast<long long>(scaled), .overflow=false};
    }

    return {.value=static_cast<long long>(scaled), .overflow=false};
}

auto TypeChecker::evalConstIntegerExpr(ASTNode &node) -> std::optional<long long>
{
    switch (node.getType())
    {
        case ASTNodeType::IntLit:
            return parseInt64Literal(node.getData());
        case ASTNodeType::Sign:
        {
            const auto children = node.getChildren();
            if (children.empty() || children[0] == nullptr)
            {
                return std::nullopt;
            }
            const auto value = evalConstIntegerExpr(*children[0]);
            if (!value.has_value())
            {
                return std::nullopt;
            }
            if (node.getSign() == SignKind::Minus)
            {
                if (*value == std::numeric_limits<long long>::min())
                {
                    return std::nullopt;
                }
                return -*value;
            }
            if (node.getSign() == SignKind::Plus)
            {
                return *value;
            }
            return std::nullopt;
        }
        case ASTNodeType::AddOp:
        {
            const auto children = node.getChildren();
            if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
            {
                return std::nullopt;
            }

            const auto lhs = evalConstIntegerExpr(*children[0]);
            const auto rhs = evalConstIntegerExpr(*children[1]);
            if (!lhs.has_value() || !rhs.has_value())
            {
                return std::nullopt;
            }

            if (node.getAddOp() == AddOpKind::Plus)
            {
                if ((*rhs > 0 && *lhs > std::numeric_limits<long long>::max() - *rhs)
                    || (*rhs < 0 && *lhs < std::numeric_limits<long long>::min() - *rhs))
                {
                    return std::nullopt;
                }
                return *lhs + *rhs;
            }
            if (node.getAddOp() == AddOpKind::Minus)
            {
                if ((*rhs < 0 && *lhs > std::numeric_limits<long long>::max() + *rhs)
                    || (*rhs > 0 && *lhs < std::numeric_limits<long long>::min() + *rhs))
                {
                    return std::nullopt;
                }
                return *lhs - *rhs;
            }
            return std::nullopt;
        }
        case ASTNodeType::MultOp:
        {
            const auto children = node.getChildren();
            if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
            {
                return std::nullopt;
            }

            const auto lhs = evalConstIntegerExpr(*children[0]);
            const auto rhs = evalConstIntegerExpr(*children[1]);
            if (!lhs.has_value() || !rhs.has_value())
            {
                return std::nullopt;
            }

            if (node.getMultOp() == MultOpKind::Mult)
            {
                const __int128 product = static_cast<__int128>(*lhs) * static_cast<__int128>(*rhs);
                if (product < static_cast<__int128>(std::numeric_limits<long long>::min())
                    || product > static_cast<__int128>(std::numeric_limits<long long>::max()))
                {
                    return std::nullopt;
                }
                return static_cast<long long>(product);
            }
            if (node.getMultOp() == MultOpKind::Div)
            {
                if (*rhs == 0)
                {
                    return std::nullopt;
                }
                if (*lhs == std::numeric_limits<long long>::min() && *rhs == -1)
                {
                    return std::nullopt;
                }
                return *lhs / *rhs;
            }
            return std::nullopt;
        }
        default:
            return std::nullopt;
    }
}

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
    assert(idx < inferTypeDispatchTable_.size() && "TypeChecker dispatch index must stay within the dispatch table bounds");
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
    const std::string_view s = node.getData();
    long long parsed = 0;
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), parsed);
    if (ec == std::errc::result_out_of_range)
    {
        errors_.add(SemanticErrorKind::InvalidOperation,
                    std::format("Integer literal '{}' is out of 64-bit range", s),
                    node.getLine(), node.getColumn(), std::max<size_t>(1, s.size()));
    }
    else if (ec != std::errc{} || ptr != s.data() + s.size())
    {
        errors_.add(SemanticErrorKind::InvalidOperation,
                    std::format("Invalid integer literal '{}'", s),
                    node.getLine(), node.getColumn(), std::max<size_t>(1, s.size()));
    }
    return makeScalarTypeInfo("integer");
}

auto TypeChecker::inferTypeImpl(FloatLitNode &node) -> std::optional<TypeInfo>
{
    const std::string_view s = node.getData();
    const auto scaled = parseScaledFixedPoint(s);
    if (scaled.overflow)
    {
        errors_.add(SemanticErrorKind::InvalidOperation,
                    std::format("Float literal '{}' is out of 64-bit fixed-point range", s),
                    node.getLine(), node.getColumn(), std::max<size_t>(1, s.size()));
    }
    else if (!scaled.value.has_value())
    {
        errors_.add(SemanticErrorKind::InvalidOperation,
                    std::format("Invalid float literal '{}'", s),
                    node.getLine(), node.getColumn(), std::max<size_t>(1, s.size()));
    }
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
    const auto children = node.getChildren();
    if (children.size() < 3)
    {
        return makeScalarTypeInfo("integer");
    }

    ASTNode *lhs = nullptr;
    ASTNode *rhs = nullptr;

    if (children[1] != nullptr && children[1]->getType() == ASTNodeType::RelOp)
    {
        lhs = children[0];
        rhs = children[2];
    }
    else if (children[2] != nullptr && children[2]->getType() == ASTNodeType::RelOp)
    {
        lhs = children[0];
        rhs = children[1];
    }

    if (lhs == nullptr || rhs == nullptr)
    {
        return makeScalarTypeInfo("integer");
    }

    auto leftType = inferType(*lhs);
    auto rightType = inferType(*rhs);
    if (!leftType || !rightType)
    {
        return makeScalarTypeInfo("integer");
    }

    const auto [line, column] = resolveNodePosition(node);
    if (leftType->isArray || rightType->isArray)
    {
        errors_.typeMismatch(leftType->baseType, rightType->baseType, line, column, 1);
        return makeScalarTypeInfo("integer");
    }

    if (leftType->baseType != rightType->baseType)
    {
        errors_.typeMismatch(leftType->baseType, rightType->baseType, line, column, 1);
    }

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

auto TypeChecker::inferTypeImpl(DataMemberNode &node) -> std::optional<TypeInfo>
{
    const auto children = node.getChildren();
    if (children.empty() || children[0] == nullptr) { return std::nullopt; }

    auto baseType = inferType(*children[0]);
    if (!baseType) { return std::nullopt; }

    ASTNode *indexListNode = (children.size() > 1) ? children[1] : nullptr;
    const auto [line, column] = resolveNodePosition(node);
    validateArrayIndices(indexListNode, line, column,
                         children[0]->getData().empty() ? size_t{1} : children[0]->getData().size(),
                         baseType->dimensions);

    const size_t indexCount = (indexListNode != nullptr) ? indexListNode->getChildren().size() : 0;
    return checkArrayAccess(*baseType, indexCount, line, column,
                            children[0]->getData().empty() ? size_t{1} : children[0]->getData().size());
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

    const auto [line, column] = resolveNodePosition(node);

    if (!isNumericType(leftType->baseType) || !isNumericType(rightType->baseType))
    {
        const std::string_view badType = !isNumericType(leftType->baseType) ? leftType->baseType : rightType->baseType;
        std::string_view op;
        if (node.getType() == ASTNodeType::AddOp)
        {
            op = enumName(node.getAddOp());
            if (op.empty()) { op = "+"; }
        }
        else
        {
            op = enumName(node.getMultOp());
            if (op.empty()) { op = "*"; }
        }
        errors_.invalidOperandType(op, badType, line, column);
        return std::nullopt;
    }

    if (leftType->baseType != rightType->baseType)
    {
        errors_.typeMismatch(leftType->baseType, rightType->baseType, line, column, 1);
        return std::nullopt;
    }

    return makeScalarTypeInfo(leftType->baseType);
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
        std::vector<const FunctionEntry *> candidates;
        symbolTable_.collectFunctionsByName(funcName, candidates);
        if (candidates.empty())
        {
            errors_.undeclaredFunction(funcName, nameLine, nameColumn);
            return std::nullopt;
        }

        const FunctionEntry *funcEntry = resolveOverloadedFunctionCandidate(candidates,
                                                                            argListNode,
                                                                            nameLine,
                                                                            nameColumn,
                                                                            funcName,
                                                                            false,
                                                                            {});
        if (funcEntry == nullptr) { return std::nullopt; }
        returnType = funcEntry->returnType;
        parameters = funcEntry->parameters;
    }

    validateArgumentList(parameters, argListNode, nameLine, nameColumn, funcName.size());

    return makeScalarTypeInfo(returnType);
}

auto TypeChecker::argumentsMatchParameters(std::span<const ParameterEntry> expectedParams,
                                           const ASTNode *argListNode)
    -> bool
{
    const size_t actualCount = (argListNode != nullptr) ? argListNode->getChildren().size() : 0;
    if (actualCount != expectedParams.size()) { return false; }
    if (argListNode == nullptr) { return expectedParams.empty(); }

    const auto argChildren = argListNode->getChildren();
    for (auto &&[param, argNode] : std::views::zip(expectedParams, argChildren))
    {
        auto argType = inferType(*argNode);
        if (!argType) { return false; }

        if (!param.dimensions.empty())
        {
            if (!argType->isArray) { return false; }
            if (argType->dimensions.size() != param.dimensions.size()) { return false; }
        }

        if (!isAssignableType(param.type, argType->baseType)) { return false; }
    }

    return true;
}

auto TypeChecker::resolveOverloadedFunctionCandidate(std::span<const FunctionEntry * const> candidates,
                                                     const ASTNode *argListNode,
                                                     size_t errorLine,
                                                     size_t errorColumn,
                                                     std::string_view callableName,
                                                     bool memberCall,
                                                     std::string_view ownerTypeName)
    -> const FunctionEntry *
{
    std::vector<const FunctionEntry *> matches;
    for (const FunctionEntry *candidate : candidates)
    {
        if (candidate != nullptr && argumentsMatchParameters(candidate->parameters, argListNode))
        {
            matches.push_back(candidate);
        }
    }

    if (matches.size() == 1) { return matches.front(); }

    if (matches.size() > 1)
    {
        if (memberCall)
        {
            errors_.add(SemanticErrorKind::InvalidMemberAccess,
                        std::format("Ambiguous member call '{}.{}'", ownerTypeName, callableName),
                        errorLine, errorColumn, callableName.size());
        }
        else
        {
            errors_.add(SemanticErrorKind::InvalidMethodCall,
                        std::format("Ambiguous function call '{}'", callableName),
                        errorLine, errorColumn, callableName.size());
        }
        return nullptr;
    }

    if (!candidates.empty() && candidates.front() != nullptr)
    {
        validateArgumentList(candidates.front()->parameters, argListNode,
                             errorLine, errorColumn, callableName.size());
    }

    return nullptr;
}

auto TypeChecker::functionSignaturesMatch(const FunctionEntry &lhs,
                                          const FunctionEntry &rhs) noexcept
    -> bool
{
    if (lhs.returnType != rhs.returnType) { return false; }
    if (lhs.parameters.size() != rhs.parameters.size()) { return false; }

    return std::ranges::all_of(std::views::zip(lhs.parameters, rhs.parameters),
                               [](const auto &zipped) -> bool
                               {
                                   const auto &[lp, rp] = zipped;
                                   return lp.type == rp.type && std::ranges::equal(lp.dimensions, rp.dimensions);
                               });
}

auto TypeChecker::inferMemberAccessType(ASTNode &node) -> std::optional<TypeInfo>
{
    const auto children = node.getChildren();
    if (children.size() < 2) { return std::nullopt; }

    auto objectType = inferType(*children[0]);
    if (!objectType) { return std::nullopt; }

    ClassEntry *classInfo = symbolTable_.lookupClass(objectType->baseType);
    const auto receiverPos = resolveNodePosition(*children[0]);

    if (classInfo == nullptr)
    {
        errors_.add(SemanticErrorKind::InvalidMemberAccess,
                    std::format("Type '{}' has no members", objectType->baseType),
                    receiverPos.first, receiverPos.second,
                    children[0]->getData().empty() ? objectType->baseType.size() : children[0]->getData().size());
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
    if (!isAssignableType(left.baseType, right.baseType))
    {
        errors_.typeMismatch(left.baseType, right.baseType, line, column, length);
        return false;
    }

    if (left.isArray != right.isArray)
    {
        errors_.arrayDimensionMismatch(left.isArray ? left.dimensions.size() : 0,
                                       right.isArray ? right.dimensions.size() : 0,
                                       line, column, length);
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

    if (!isAssignableType(expectedType, actualType->baseType))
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

auto TypeChecker::isAssignableType(std::string_view expected, std::string_view actual) const -> bool
{
    if (expected == actual)
    {
        return true;
    }

    if (symbolTable_.lookupClass(expected) == nullptr || symbolTable_.lookupClass(actual) == nullptr)
    {
        return false;
    }

    std::unordered_set<std::string_view> visited;
    return classInheritsFrom(actual, expected, visited);
}

auto TypeChecker::isTypeCompatible(std::string_view expected, std::string_view actual) noexcept -> bool
{
    return expected == actual;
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

        if (!param.dimensions.empty())
        {
            if (!argType->isArray)
            {
                errors_.arrayDimensionMismatch(param.dimensions.size(), 0,
                                               argNode->getLine(), argNode->getColumn(),
                                               std::max(argNode->getData().size(), size_t{1}));
                continue;
            }

            if (argType->dimensions.size() != param.dimensions.size())
            {
                errors_.arrayDimensionMismatch(param.dimensions.size(), argType->dimensions.size(),
                                               argNode->getLine(), argNode->getColumn(),
                                               std::max(argNode->getData().size(), size_t{1}));
                continue;
            }
        }

        if (!isAssignableType(param.type, argType->baseType))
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

    std::string_view ownerClass;
    bool hasDiagnostic = false;
    const FunctionEntry *methodEntry = resolveMethodInHierarchy(*classInfo, methodName,
                                                                argListNode,
                                                                errorLine, errorColumn,
                                                                ownerClass,
                                                                hasDiagnostic);
    if (methodEntry == nullptr)
    {
        bool hasMemberDiagnostic = false;
        const SymbolEntry *memberEntry = resolveMemberInHierarchy(*classInfo,
                                                                   methodName,
                                                                   errorLine,
                                                                   errorColumn,
                                                                   ownerClass,
                                                                   hasMemberDiagnostic);
        if (memberEntry != nullptr)
        {
            errors_.add(SemanticErrorKind::InvalidMethodCall,
                        std::format("'{}' is not a method in class '{}'", methodName, receiverType->baseType),
                        errorLine, errorColumn, methodName.size());
            return std::nullopt;
        }

        if (!hasDiagnostic && !hasMemberDiagnostic)
        {
            errors_.undefinedMember(methodName, receiverType->baseType, errorLine, errorColumn);
        }
        return std::nullopt;
    }

    if (methodEntry->visibility == Visibility::Private && currentClassContext_ != ownerClass)
    {
        errors_.privateMemberAccess(methodName, ownerClass, errorLine, errorColumn);
    }

    validateArgumentList(methodEntry->parameters, argListNode, errorLine, errorColumn, methodName.size());

    return makeFuncTypeInfo(methodEntry->returnType);
}

auto TypeChecker::lookupClassMethod(const ClassEntry &classInfo, std::string_view methodName)
    -> const FunctionEntry *
{
    auto it = classInfo.methods.find(methodName);
    if (it != classInfo.methods.end()) { return (*it).second; }

    const auto qualName = utils::str::qualifiedName(classInfo.name, methodName);
    it = classInfo.methods.find(std::string_view{qualName});
    return (it != classInfo.methods.end()) ? (*it).second : nullptr;
}

auto TypeChecker::lookupClassMember(const ClassEntry &classInfo, std::string_view memberName)
    -> const SymbolEntry *
{
    auto it = classInfo.members.find(memberName);
    return (it != classInfo.members.end()) ? (*it).second : nullptr;
}

void TypeChecker::collectMethodCandidates(const ClassEntry                     &classInfo,
                                          std::string_view                      methodName,
                                          std::vector<const FunctionEntry *>   &entries,
                                          std::vector<std::string_view>        &owners,
                                          std::unordered_set<std::string_view> &visited) const
{
    if (visited.contains(classInfo.name)) { return; }
    visited.insert(classInfo.name);

    const auto tryAddEntry = [&](const FunctionEntry *entry)
    -> void {
        if (entry == nullptr) { return; }

        for (auto &&[idx, existing] : std::views::enumerate(entries))
        {
            if (existing == nullptr || !functionSignaturesMatch(*existing, *entry)) { continue; }

            std::unordered_set<std::string_view> relVisited;
            const std::string_view existingOwner = owners[static_cast<size_t>(idx)];

            if (classInheritsFrom(classInfo.name, existingOwner, relVisited))
            {
                entries[static_cast<size_t>(idx)] = entry;
                owners[static_cast<size_t>(idx)]  = classInfo.name;
                return;
            }

            relVisited.clear();
            if (classInheritsFrom(existingOwner, classInfo.name, relVisited))
            {
                return;
            }
        }

        entries.push_back(entry);
        owners.push_back(classInfo.name);
    };

    if (const FunctionEntry *entry = lookupClassMethod(classInfo, methodName); entry != nullptr)
    {
        tryAddEntry(entry);
    }

    for (const FunctionEntry *entry : classInfo.overloadedMethods)
    {
        if (entry == nullptr || entry->name != methodName) { continue; }
        tryAddEntry(entry);
    }

    for (const std::string_view parentName : classInfo.inherits)
    {
        const ClassEntry *parent = symbolTable_.lookupClass(parentName);
        if (parent != nullptr)
        {
            collectMethodCandidates(*parent, methodName, entries, owners, visited);
        }
    }
}

auto TypeChecker::classInheritsFrom(std::string_view childClass,
                                    std::string_view parentClass,
                                    std::unordered_set<std::string_view> &visited) const
    -> bool
{
    if (childClass.empty() || parentClass.empty()) { return false; }
    if (childClass == parentClass)                 { return true; }
    if (visited.contains(childClass))            { return false; }

    visited.insert(childClass);
    const ClassEntry *entry = symbolTable_.lookupClass(childClass);
    if (entry == nullptr) { return false; }

    return std::ranges::any_of(entry->inherits,
                               [&](std::string_view parent) -> bool
                               {
                                   return classInheritsFrom(parent, parentClass, visited);
                               });
}

void TypeChecker::collectMemberCandidates(const ClassEntry                     &classInfo,
                                          std::string_view                      memberName,
                                          std::vector<const SymbolEntry *>     &entries,
                                          std::vector<std::string_view>        &owners,
                                          std::unordered_set<std::string_view> &visited) const
{
    if (visited.contains(classInfo.name)) { return; }
    visited.insert(classInfo.name);

    if (const SymbolEntry *entry = lookupClassMember(classInfo, memberName); entry != nullptr)
    {
        if (std::ranges::find(entries, entry) == entries.end())
        {
            entries.push_back(entry);
            owners.push_back(classInfo.name);
        }
    }

    for (const std::string_view parentName : classInfo.inherits)
    {
        const ClassEntry *parent = symbolTable_.lookupClass(parentName);
        if (parent != nullptr)
        {
            collectMemberCandidates(*parent, memberName, entries, owners, visited);
        }
    }
}

auto TypeChecker::resolveMethodInHierarchy(const ClassEntry &classInfo,
                                           std::string_view   methodName,
                                           const ASTNode     *argListNode,
                                           size_t             line,
                                           size_t             column,
                                           std::string_view  &ownerClass,
                                           bool              &hasDiagnostic)
    -> const FunctionEntry *
{
    hasDiagnostic = false;

    std::vector<const FunctionEntry *> candidates;
    std::vector<std::string_view> owners;
    std::unordered_set<std::string_view> visited;

    collectMethodCandidates(classInfo, methodName, candidates, owners, visited);

    if (candidates.empty()) { return nullptr; }

    const FunctionEntry *selected = resolveOverloadedFunctionCandidate(candidates,
                                                                       argListNode,
                                                                       line,
                                                                       column,
                                                                       methodName,
                                                                       true,
                                                                       classInfo.name);
    if (selected == nullptr)
    {
        hasDiagnostic = true;
        return nullptr;
    }

    for (const auto [idx, candidate] : std::views::enumerate(candidates))
    {
        if (candidate == selected)
        {
            ownerClass = owners[static_cast<size_t>(idx)];
            break;
        }
    }

    return selected;
}

auto TypeChecker::resolveMemberInHierarchy(const ClassEntry &classInfo,
                                           std::string_view   memberName,
                                           size_t             line,
                                           size_t             column,
                                           std::string_view  &ownerClass,
                                           bool              &hasDiagnostic)
    -> const SymbolEntry *
{
    hasDiagnostic = false;

    if (const SymbolEntry *localEntry = lookupClassMember(classInfo, memberName); localEntry != nullptr)
    {
        ownerClass = classInfo.name;
        return localEntry;
    }

    std::vector<const SymbolEntry *> candidates;
    std::vector<std::string_view> owners;
    std::unordered_set<std::string_view> visited;

    for (const std::string_view parentName : classInfo.inherits)
    {
        const ClassEntry *parent = symbolTable_.lookupClass(parentName);
        if (parent != nullptr)
        {
            collectMemberCandidates(*parent, memberName, candidates, owners, visited);
        }
    }

    if (candidates.empty()) { return nullptr; }

    if (candidates.size() > 1)
    {
        errors_.add(SemanticErrorKind::InvalidMemberAccess,
                    std::format("Ambiguous member access '{}': inherited from multiple base classes in '{}'",
                                memberName, classInfo.name),
                    line, column, memberName.size());
        hasDiagnostic = true;
        return nullptr;
    }

    ownerClass = owners[0];
    return candidates[0];
}

auto TypeChecker::extractMemberName(ASTNode &memberNode, ASTNode *&callNode) noexcept
    -> std::string_view
{
    if (memberNode.getType() == ASTNodeType::DataMember)
    {
        const auto children = memberNode.getChildren();
        if (!children.empty() && children[0] != nullptr && children[0]->getType() == ASTNodeType::Id)
        {
            return children[0]->getData();
        }
        return {};
    }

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

auto TypeChecker::resolveNodePosition(const ASTNode &node) noexcept -> std::pair<size_t, size_t>
{
    if (node.getLine() > 0)
    {
        return {node.getLine(), node.getColumn() > 0 ? node.getColumn() : 1};
    }

    for (const ASTNode *child : node.getChildren())
    {
        if (child != nullptr && child->getLine() > 0)
        {
            return {child->getLine(), child->getColumn() > 0 ? child->getColumn() : 1};
        }
    }

    return {1, 1};
}

void TypeChecker::validateArrayIndices(ASTNode *indexListNode,
                                       size_t fallbackLine,
                                       size_t fallbackColumn,
                                       size_t fallbackLength,
                                       std::span<const int> expectedDimensions)
{
    if (indexListNode == nullptr) { return; }

    for (const auto [dimIdx, idxNode] : std::views::enumerate(indexListNode->getChildren()))
    {
        if (idxNode == nullptr) { continue; }

        ASTNode *expr = idxNode;
        const auto idxChildren = idxNode->getChildren();
        if (!idxChildren.empty() && idxChildren[0] != nullptr)
        {
            expr = idxChildren[0];
        }

        auto idxType = inferType(*expr);
        if (!idxType) { continue; }

        const auto [line, column] = resolveNodePosition(*expr);
        if (idxType->baseType != "integer" || idxType->isArray)
        {
            errors_.invalidArrayIndexType(idxType->baseType,
                                          line > 0 ? line : fallbackLine,
                                          column > 0 ? column : fallbackColumn,
                                          std::max(expr->getData().size(), fallbackLength));
            continue;
        }

        const auto dimIndex = static_cast<size_t>(dimIdx);
        if (!expectedDimensions.empty() && dimIndex < expectedDimensions.size())
        {
            const int declaredDim = expectedDimensions[dimIndex];
            const auto parsedIndex = evalConstIntegerExpr(*expr);
            if (parsedIndex.has_value() && declaredDim > 0 && (*parsedIndex < 0 || *parsedIndex >= declaredDim))
            {
                const long long clamped = std::clamp(*parsedIndex,
                                                     static_cast<long long>(std::numeric_limits<int>::min()),
                                                     static_cast<long long>(std::numeric_limits<int>::max()));
                errors_.arrayIndexOutOfBounds(static_cast<size_t>(dimIdx + 1),
                                              declaredDim - 1,
                                              static_cast<int>(clamped),
                                              line > 0 ? line : fallbackLine,
                                              column > 0 ? column : fallbackColumn,
                                              std::max(expr->getData().size(), fallbackLength));
            }
        }
    }
}

auto TypeChecker::resolveClassMemberType(ClassEntry       &classInfo,
                                         ASTNode          &memberNode,
                                         std::string_view  memberName,
                                         ASTNode          *callNode,
                                         std::string_view  ownerTypeName)
    -> std::optional<TypeInfo>
{
    auto [memberLine, memberCol] = resolveNodePosition(memberNode);
    if (callNode != nullptr)
    {
        if (const ASTNode *idNode = callNode->findFirstChild(ASTNodeType::Id);
            idNode != nullptr && idNode->getLine() > 0)
        {
            memberLine = idNode->getLine();
            memberCol  = idNode->getColumn() > 0 ? idNode->getColumn() : 1;
        }
    }

    if (callNode != nullptr)
    {
        const ASTNode *argList = callNode->findFirstChild(ASTNodeType::AParams);
        std::string_view methodOwner;
        bool hasMethodDiagnostic = false;
        const FunctionEntry *methodEntry = resolveMethodInHierarchy(classInfo, memberName,
                                                                    argList,
                                                                    memberLine, memberCol,
                                                                    methodOwner,
                                                                    hasMethodDiagnostic);
        if (methodEntry == nullptr)
        {
            bool hasMemberDiagnostic = false;
            const SymbolEntry *memberSym = resolveMemberInHierarchy(classInfo, memberName,
                                                                    memberLine, memberCol,
                                                                    methodOwner,
                                                                    hasMemberDiagnostic);
            if (memberSym != nullptr)
            {
                errors_.add(SemanticErrorKind::InvalidMethodCall,
                            std::format("'{}' is not a method in class '{}'", memberName, ownerTypeName),
                            memberLine, memberCol, memberName.size());
            }
            else if (!hasMethodDiagnostic && !hasMemberDiagnostic)
            {
                errors_.undefinedMember(memberName, ownerTypeName,
                                        memberLine, memberCol);
            }
            return std::nullopt;
        }

        checkMemberVisibility(nullptr, methodEntry, memberName, methodOwner, memberNode);

        validateArgumentList(methodEntry->parameters, argList,
                             memberLine, memberCol, memberName.size());
        return makeFuncTypeInfo(methodEntry->returnType);
    }

    std::string_view memberOwner;
    bool hasMemberDiagnostic = false;
    if (const SymbolEntry *memberSym = resolveMemberInHierarchy(classInfo, memberName,
                                                                 memberLine, memberCol,
                                                                 memberOwner,
                                                                 hasMemberDiagnostic);
        memberSym != nullptr)
    {
        checkMemberVisibility(memberSym, nullptr, memberName, memberOwner, memberNode);
        if (memberNode.getType() == ASTNodeType::DataMember)
        {
            const auto memberChildren = memberNode.getChildren();
            ASTNode *indexList = (memberChildren.size() > 1) ? memberChildren[1] : nullptr;
            const auto [line, column] = resolveNodePosition(memberNode);
            validateArrayIndices(indexList, line, column, memberName.size(), memberSym->dimensions);

            const size_t idxCount = (indexList != nullptr) ? indexList->getChildren().size() : 0;
            auto indexedType = checkArrayAccess(makeTypeInfo(*memberSym), idxCount, line, column, memberName.size());
            if (!indexedType) { return std::nullopt; }
            return indexedType;
        }
        return makeTypeInfo(*memberSym);
    }

    std::string_view methodOwner;
    bool hasMethodDiagnostic = false;
    if (const FunctionEntry *methodEntry = resolveMethodInHierarchy(classInfo, memberName,
                                                                     nullptr,
                                                                     memberLine, memberCol,
                                                                     methodOwner,
                                                                     hasMethodDiagnostic);
        methodEntry != nullptr)
    {
        checkMemberVisibility(nullptr, methodEntry, memberName, methodOwner, memberNode);
        return makeFuncTypeInfo(methodEntry->returnType);
    }

    if (!hasMemberDiagnostic && !hasMethodDiagnostic)
    {
        errors_.undefinedMember(memberName, ownerTypeName,
                                memberLine, memberCol);
    }
    return std::nullopt;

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
