#include "Semantic/SemanticAnalyzer.hpp"
#include "AST/ASTNode.hpp"
#include "Memory/Arena.hpp"
#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTable.hpp"
#include "Semantic/TypeChecker.hpp"
#include <algorithm>
#include <format>
#include <ranges>
#include <string_view>
#include <unordered_set>
#include <utility>

SemanticAnalyzer::SemanticAnalyzer(ASTNode *root, Arena &arena)
    : arena_(arena)
    , symbolTable_(arena)
    , errorCollector_(arena)
    , typeChecker_(symbolTable_, errorCollector_)
{
    if (root != nullptr) { analyze(root); }
}

void SemanticAnalyzer::analyze(ASTNode *root)
{
    visitNode(*root);
    checkCircularInheritance();
}

void SemanticAnalyzer::visitNode(ASTNode &node)
{
    switch (node.getType())
    {
        case ASTNodeType::Prog:           visitProgram(node);       return;
        case ASTNodeType::ClassDecl:      visitClass(node);         return;
        case ASTNodeType::FuncDef:        visitFunctionDef(node);   return;
        case ASTNodeType::FuncDecl:       visitMemberFuncDecl(node);return;
        case ASTNodeType::VarDecl:        visitVarDecl(node);       return;
        case ASTNodeType::AssignStat:     visitAssignment(node);    return;
        case ASTNodeType::IfStat:         visitIfStatement(node);   return;
        case ASTNodeType::WhileStat:      visitWhileStatement(node);return;
        case ASTNodeType::ReturnStat:     visitReturnStatement(node);return;
        case ASTNodeType::GetStat:
        case ASTNodeType::PutStat:        visitIOStatement(node);   return;
        case ASTNodeType::FCall:          visitFunctionCall(node);  return;
        case ASTNodeType::Dot:            visitMemberAccess(node);  return;
        case ASTNodeType::StatBlock:      visitStatBlock(node);     return;
        case ASTNodeType::FuncDefList:
            for (ASTNode *child : node.getChildren())
            {
                if (child != nullptr) { visitNode(*child); }
            }
            return;
        case ASTNodeType::Id:
        {
            typeChecker_.inferType(node);
            const std::string_view name = node.getData();
            if (!name.empty())
            {
                symbolTable_.addReference(name, node.getLine(), node.getColumn(),
                                          name.size(), ReferenceEntry::Kind::Read);
            }
            return;
        }
        default:
            typeChecker_.inferType(node);
            for (ASTNode *child : node.getChildren())
            {
                if (child != nullptr) { visitNode(*child); }
            }
            return;
    }
}

void SemanticAnalyzer::visitProgram(ASTNode &node)
{
    validatedClassDecls_.clear();

    for (ASTNode *child : node.getChildren())
    {
        if (child == nullptr) { continue; }
        if (child->getType() == ASTNodeType::ClassList)
        {
            for (ASTNode *classNode : child->getChildren())
            {
                if (classNode != nullptr && classNode->getType() == ASTNodeType::ClassDecl)
                {
                    preRegisterClass(*classNode);
                }
            }
        }
    }

    for (ASTNode *child : node.getChildren())
    {
        if (child == nullptr) { continue; }
        if (child->getType() == ASTNodeType::StatBlock)
        {
            visitMainBody(*child);
        }
        else
        {
            visitNode(*child);
        }
    }
}

void SemanticAnalyzer::visitMainBody(ASTNode &node)
{
    auto *mainEntry = arena_.create<FunctionEntry>();
    mainEntry->name       = arena_.copyStr("main");
    mainEntry->returnType = arena_.copyStr("");
    mainEntry->parameters = {};
    mainEntry->line       = node.getLine();
    mainEntry->column     = node.getColumn();

    symbolTable_.addFunction(mainEntry);
    symbolTable_.enterScope("main", ScopeKind::Function, node.getLine());

    currentFunction_ = "main";
    visitStatBlock(node);
    symbolTable_.exitScope(node.getLine());
    currentFunction_ = {};
}

void SemanticAnalyzer::preRegisterClass(ASTNode &node)
{
    const std::string_view className = findChildData(node, ASTNodeType::Id);
    if (className.empty()) { return; }

    if (symbolTable_.lookupClass(className) != nullptr)
    {
        const auto [line, column] = resolvePosition(&node);
        errorCollector_.duplicateDeclaration(className, line, column, 0);
        return;
    }

    auto *entry = arena_.create<ClassEntry>();
    entry->name    = arena_.copyStr(className);
    entry->inherits = extractInheritance(node, arena_);
    entry->line    = node.getLine();
    entry->column  = node.getColumn();
    symbolTable_.addClass(entry);
}

void SemanticAnalyzer::visitClass(ASTNode &node)
{
    const std::string_view className = findChildData(node, ASTNodeType::Id);
    if (className.empty()) { return; }

    ClassEntry *classInfo = symbolTable_.lookupClass(className);
    if (classInfo == nullptr) { return; }

    if (validatedClassDecls_.contains(className))
    {
        const auto [line, column] = resolvePosition(&node);
        errorCollector_.duplicateDeclaration(className, line, column, classInfo->line);
        return;
    }

    const auto classPos = resolvePosition(&node);
    validateClassInheritance(*classInfo, classPos.first, classPos.second);

    symbolTable_.enterScope(className, ScopeKind::Class, node.getLine());

    const ASTNode *membList = nullptr;
    for (const ASTNode *child : node.getChildren())
    {
        if (child != nullptr && child->getType() == ASTNodeType::MembList)
        {
            membList = child;
            break;
        }
    }

    if (membList != nullptr)
    {
        processClassMemberList(*membList, *classInfo);
    }

    symbolTable_.exitScope(node.getLine());
    validatedClassDecls_.insert(classInfo->name);
}

void SemanticAnalyzer::validateClassInheritance(ClassEntry &classInfo, size_t classLine, size_t classCol)
{
    for (const std::string_view parent : classInfo.inherits)
    {
        incrementClassReference(parent);
        const ClassEntry *parentEntry = symbolTable_.lookupClass(parent);
        const bool declaredBefore = validatedClassDecls_.contains(parent) ||
            (parentEntry != nullptr && parentEntry->line < classLine);

        if (parentEntry == nullptr || !declaredBefore)
        {
            errorCollector_.undeclaredClass(parent, classLine, classCol);
        }
    }
}

void SemanticAnalyzer::processClassMemberList(const ASTNode &membList, ClassEntry &classInfo)
{
    for (const ASTNode *membDeclNode : membList.getChildren())
    {
        if (membDeclNode == nullptr || membDeclNode->getType() != ASTNodeType::MembDecl) { continue; }
        if (membDeclNode->getChildren().empty()) { continue; }

        const Visibility vis = (membDeclNode->getData() == "private")
            ? Visibility::Private : Visibility::Public;

        for (ASTNode *memberNode : membDeclNode->getChildren())
        {
            if (memberNode == nullptr) { continue; }

            if (memberNode->getType() == ASTNodeType::VarDecl)
            {
                SymbolEntry *sym = processVarDecl(*memberNode, SymbolKind::Property);
                if (sym != nullptr)
                {
                    sym->visibility = vis;
                    sym->classOwner = classInfo.name;
                    auto *symCopy = arena_.create<SymbolEntry>(*sym);
                    classInfo.members.insertOrAssign(sym->name, symCopy);
                }
            }
            else if (memberNode->getType() == ASTNodeType::FuncDecl)
            {
                FunctionEntry *method = extractFunctionSignature(*memberNode);
                if (method != nullptr)
                {
                    method->visibility = vis;
                    if (classInfo.methods.contains(method->name))
                    {
                        const auto [line, col] = resolvePosition(memberNode);
                        const FunctionEntry *existing = (*classInfo.methods.find(method->name)).second;
                        errorCollector_.duplicateDeclaration(method->name, line, col, existing->line);
                    }
                    else
                    {
                        classInfo.methods.insertOrAssign(method->name, method);
                    }
                }
            }
        }
    }
}

void SemanticAnalyzer::visitMemberFuncDecl(ASTNode &node)
{
    FunctionEntry *sig = extractFunctionSignature(node);
    if (sig == nullptr || currentClass_.empty()) { return; }

    validateFunctionSignatureTypes(*sig, node);

    ClassEntry *classInfo = symbolTable_.lookupClass(currentClass_);
    if (classInfo == nullptr) { return; }

    if (!classInfo->methods.contains(sig->name))
    {
        classInfo->methods.insertOrAssign(sig->name, sig);
    }
}

void SemanticAnalyzer::visitFunctionDef(ASTNode &node)
{
    FunctionEntry *sig = extractFunctionSignature(node);
    if (sig == nullptr) { return; }

    validateFunctionSignatureTypes(*sig, node);

    if (currentClass_.empty())
    {
        validateMethodDefinition(*sig, node);
    }

    currentFunction_    = sig->name;
    hasReturnStatement_ = false;

    symbolTable_.addFunction(sig);
    symbolTable_.enterScope(sig->name, ScopeKind::Function, node.getLine());

    registerFunctionParameters(*sig);

    const std::string_view ownerClass = resolveMethodOwnerClass(sig->name);
    if (!ownerClass.empty())
    {
        if (symbolTable_.lookupClass(ownerClass) == nullptr)
        {
            errorCollector_.undeclaredClass(ownerClass, sig->line, sig->column);
        }
        addClassMembersToCurrentScope(ownerClass);
    }

    typeChecker_.setCurrentClassContext(ownerClass);

    for (ASTNode *child : node.getChildren())
    {
        if (child != nullptr && child->getType() == ASTNodeType::StatBlock)
        {
            visitFunctionBody(*child);
            break;
        }
    }

    if (sig->returnType != "void" && !hasReturnStatement_)
    {
        errorCollector_.missingReturnStatement(sig->name, sig->line, sig->column);
    }

    typeChecker_.clearCurrentClassContext();
    symbolTable_.exitScope(node.getLine());
    currentFunction_ = {};
}

void SemanticAnalyzer::validateMethodDefinition(const FunctionEntry &sig, ASTNode &node)
{
    const std::string_view funcName = sig.name;
    const size_t sepPos = funcName.find("::");
    if (sepPos == std::string_view::npos) { return; }

    const std::string_view defClass  = funcName.substr(0, sepPos);
    const std::string_view shortName = funcName.substr(sepPos + 2);
    ClassEntry *owner = symbolTable_.lookupClass(defClass);

    if (owner == nullptr)
    {
        const auto [line, col] = resolvePosition(&node);
        errorCollector_.undeclaredClass(defClass, line, col);
        return;
    }

    auto it = owner->methods.find(shortName);
    if (it == owner->methods.end()) { it = owner->methods.find(funcName); }

    if (it == owner->methods.end())
    {
        errorCollector_.orphanMethodDefinition(shortName, defClass, sig.line, sig.column);
        return;
    }

    const FunctionEntry *declared = (*it).second;

    if (declared->returnType != sig.returnType)
    {
        errorCollector_.signatureMismatch(
            shortName, defClass,
            std::format("return type declared as '{}', definition has '{}'",
                        declared->returnType, sig.returnType),
            sig.line, sig.column);
    }

    if (declared->parameters.size() != sig.parameters.size())
    {
        errorCollector_.signatureMismatch(
            shortName, defClass,
            std::format("declared with {} parameter(s), definition has {}",
                        declared->parameters.size(), sig.parameters.size()),
            sig.line, sig.column);
        return;
    }

    for (size_t i = 0; i < declared->parameters.size(); ++i)
    {
        if (declared->parameters[i].type != sig.parameters[i].type)
        {
            errorCollector_.signatureMismatch(
                shortName, defClass,
                std::format("parameter {}: declared as '{}', definition has '{}'",
                            i + 1,
                            declared->parameters[i].type,
                            sig.parameters[i].type),
                sig.line, sig.column);
        }
    }
}

void SemanticAnalyzer::registerFunctionParameters(const FunctionEntry &sig)
{
    for (const ParameterEntry &param : sig.parameters)
    {
        auto *paramSym = arena_.create<SymbolEntry>();
        paramSym->name       = param.name;
        paramSym->type       = param.type;
        paramSym->kind       = SymbolKind::Parameter;
        paramSym->line       = param.line;
        paramSym->column     = param.column;
        paramSym->length     = param.name.size();
        paramSym->isArray    = !param.dimensions.empty();
        paramSym->dimensions = param.dimensions;
        symbolTable_.addSymbol(paramSym);
    }
}

void SemanticAnalyzer::visitStatBlock(ASTNode &node)
{
    bool foundReturn = false;
    for (ASTNode *child : node.getChildren())
    {
        if (child == nullptr) { continue; }

        if (foundReturn)
        {
            errorCollector_.unreachableCode(child->getLine(), child->getColumn(), 1);
        }

        visitNode(*child);

        if (child->getType() == ASTNodeType::ReturnStat) { foundReturn = true; }
    }
}

void SemanticAnalyzer::visitFunctionBody(ASTNode &node)
{
    bool hasSeenReturn = false;

    for (ASTNode *child : node.getChildren())
    {
        if (child == nullptr) { continue; }

        if (hasSeenReturn && child->getType() != ASTNodeType::VarDecl)
        {
            errorCollector_.unreachableCode(child->getLine(), child->getColumn(), 1);
        }

        visitNode(*child);

        if (child->getType() == ASTNodeType::ReturnStat) { hasSeenReturn = true; }
    }
}

void SemanticAnalyzer::visitVarDecl(ASTNode &node)
{
    processVarDecl(node, SymbolKind::Variable);
}

auto SemanticAnalyzer::processVarDecl(ASTNode &node, SymbolKind kind) -> SymbolEntry *
{
    ASTNode *typeNode   = nullptr;
    ASTNode *idNode     = nullptr;
    ASTNode *dimListNode = nullptr;

    for (ASTNode *child : node.getChildren())
    {
        if (child == nullptr) { continue; }
        if (typeNode == nullptr && isValueTypeNode(*child)) { typeNode   = child; }
        if (idNode   == nullptr && child->getType() == ASTNodeType::Id)       { idNode     = child; }
        if (dimListNode == nullptr && child->getType() == ASTNodeType::DimList){ dimListNode = child; }
    }

    if (typeNode == nullptr || idNode == nullptr || idNode->getData().empty()) { return nullptr; }

    const std::string_view varType = extractTypeName(*typeNode);
    const std::string_view varName = idNode->getData();

    if (typeNode->getType() == ASTNodeType::Type)
    {
        const auto typePos = resolvePosition(typeNode, &node);
        if (!typeChecker_.typeExists(varType))
        {
            errorCollector_.undeclaredClass(varType, typePos.first, typePos.second);
        }
        else if (!typeChecker_.isBuiltInType(varType))
        {
            incrementClassReference(varType);
        }
    }

    const auto dimensions = extractDimensions(dimListNode, arena_);
    const auto idPos = resolvePosition(idNode, &node);

    SymbolEntry *existing = symbolTable_.lookupSymbolInScope(varName, symbolTable_.getCurrentScope());
    if (existing != nullptr)
    {
        errorCollector_.duplicateDeclaration(varName, idPos.first, idPos.second, existing->line);
        return nullptr;
    }

    auto *sym = arena_.create<SymbolEntry>();
    sym->name    = arena_.copyStr(varName);
    sym->type    = arena_.copyStr(varType);
    sym->kind    = kind;
    sym->line    = idPos.first;
    sym->column  = idPos.second;
    sym->length  = varName.size();
    sym->isArray = !dimensions.empty();
    sym->dimensions = dimensions;

    symbolTable_.addSymbol(sym);
    return sym;
}

void SemanticAnalyzer::visitAssignment(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.size() < 2) { return; }

    ASTNode &leftNode  = *children[0];
    ASTNode &rightNode = normalizeMemberCallExpr(*children[1]);

    auto leftType  = typeChecker_.inferType(leftNode);
    auto rightType = typeChecker_.inferType(rightNode);

    if (leftType && rightType)
    {
        const auto assignPos = resolvePosition(&leftNode, &node);
        typeChecker_.checkAssignment(*leftType, *rightType,
                                     assignPos.first, assignPos.second, 1);
    }

    if (leftNode.getType() == ASTNodeType::Id && !leftNode.getData().empty())
    {
        const auto leftPos = resolvePosition(&leftNode, &node);
        symbolTable_.addReference(leftNode.getData(), leftPos.first, leftPos.second,
                                  leftNode.getData().size(), ReferenceEntry::Kind::Write);
    }
}

void SemanticAnalyzer::visitIfStatement(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.empty()) { return; }

    if (children[0] != nullptr) { visitNode(*children[0]); }

    if (children.size() > 1 && children[1] != nullptr)
    {
        symbolTable_.enterScope("if-then", ScopeKind::Block, node.getLine());
        visitNode(*children[1]);
        symbolTable_.exitScope();
    }

    if (children.size() > 2 && children[2] != nullptr)
    {
        symbolTable_.enterScope("if-else", ScopeKind::Block, node.getLine());
        visitNode(*children[2]);
        symbolTable_.exitScope();
    }
}

void SemanticAnalyzer::visitWhileStatement(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.empty()) { return; }

    if (children[0] != nullptr) { visitNode(*children[0]); }

    if (children.size() > 1 && children[1] != nullptr)
    {
        symbolTable_.enterScope("while", ScopeKind::Block, node.getLine());
        visitNode(*children[1]);
        symbolTable_.exitScope();
    }
}

void SemanticAnalyzer::visitReturnStatement(ASTNode &node)
{
    hasReturnStatement_ = true;

    if (currentFunction_.empty()) { return; }

    FunctionEntry *funcSig = symbolTable_.lookupFunction(currentFunction_);
    if (funcSig == nullptr) { return; }

    ASTNode *returnExpr = nullptr;
    for (ASTNode *child : node.getChildren())
    {
        if (child != nullptr) { returnExpr = child; break; }
    }

    if (returnExpr != nullptr) { visitNode(*returnExpr); }

    std::optional<TypeInfo> returnType;

    if (returnExpr != nullptr)
    {
        if (returnExpr->getType() == ASTNodeType::Id && !returnExpr->getData().empty())
        {
            const SymbolEntry *sym = symbolTable_.lookupSymbol(returnExpr->getData(), returnExpr->getLine());
            if (sym != nullptr)
            {
                TypeInfo info;
                info.baseType   = sym->type;
                info.isArray    = sym->isArray;
                info.dimensions = std::vector<int>(sym->dimensions.begin(), sym->dimensions.end());
                info.isFunction = (sym->kind == SymbolKind::Function || sym->kind == SymbolKind::Method);
                info.returnType = sym->returnType;
                returnType = std::move(info);
            }
        }
        else
        {
            returnType = typeChecker_.inferType(*returnExpr);
        }
    }

    const auto returnPos = resolvePosition(&node);
    typeChecker_.checkReturnType(funcSig->returnType, returnType, returnPos.first, returnPos.second);
}

void SemanticAnalyzer::visitIOStatement(ASTNode &node)
{
    for (ASTNode *child : node.getChildren())
    {
        if (child == nullptr) { continue; }
        ASTNode &normalized = normalizeMemberCallExpr(*child);
        typeChecker_.inferType(normalized);
        if (&normalized == child) { visitNode(*child); }
    }
}

void SemanticAnalyzer::visitFunctionCall(ASTNode &node)
{
    typeChecker_.inferType(node);

    for (ASTNode *child : node.getChildren())
    {
        if (child != nullptr && child->getType() == ASTNodeType::Id && !child->getData().empty())
        {
            incrementFunctionReference(child->getData());
            const auto callPos = resolvePosition(child, &node);
            symbolTable_.addReference(child->getData(), callPos.first, callPos.second,
                                      child->getData().size(), ReferenceEntry::Kind::Call);
            break;
        }
    }
}

void SemanticAnalyzer::visitMemberAccess(ASTNode &node)
{
    typeChecker_.inferType(node);

    const auto children = node.getChildren();
    if (children.size() < 2) { return; }

    ASTNode *receiver = children[0];
    ASTNode *member   = children[1];

    if (receiver == nullptr || member == nullptr) { return; }
    if (receiver->getType() != ASTNodeType::Id || receiver->getData().empty()) { return; }
    if (member->getType()   != ASTNodeType::Id || member->getData().empty())   { return; }

    const SymbolEntry *recvSym = symbolTable_.lookupSymbol(receiver->getData(), receiver->getLine());
    if (recvSym == nullptr) { return; }

    ClassEntry *classInfo = symbolTable_.lookupClass(recvSym->type);
    if (classInfo == nullptr) { return; }

    const bool isMethodCall = children.size() > 2 && children[2]->getType() == ASTNodeType::FCall;
    if (isMethodCall)
    {
        incrementFunctionReference(std::string_view{
            std::format("{}::{}", recvSym->type, member->getData())});
        incrementMethodReference(*classInfo, member->getData());
    }
}

void SemanticAnalyzer::addClassMembersToCurrentScope(std::string_view className)
{
    ClassEntry *classInfo = symbolTable_.lookupClass(className);
    if (classInfo == nullptr) { return; }

    Scope *currentScope = symbolTable_.getCurrentScope();

    for (auto [memberName, memberSym] : classInfo->members)
    {
        if (symbolTable_.lookupSymbolInScope(memberName, currentScope) != nullptr) { continue; }

        auto *sym = arena_.create<SymbolEntry>();
        sym->name       = memberSym->name;
        sym->type       = memberSym->type;
        sym->kind       = SymbolKind::Property;
        sym->line       = memberSym->line;
        sym->column     = memberSym->column;
        sym->length     = memberSym->length;
        sym->isArray    = memberSym->isArray;
        sym->dimensions = memberSym->dimensions;
        sym->classOwner = className;
        symbolTable_.addSymbol(sym);
    }
}

void SemanticAnalyzer::validateFunctionSignatureTypes(const FunctionEntry &sig, ASTNode &node)
{
    const auto sigPos = resolvePosition(&node);

    if (!typeChecker_.isBuiltInType(sig.returnType) && !typeChecker_.typeExists(sig.returnType))
    {
        errorCollector_.undeclaredClass(sig.returnType,
                                        sig.line > 0 ? sig.line : sigPos.first,
                                        sig.column > 0 ? sig.column : sigPos.second);
    }
    else if (!typeChecker_.isBuiltInType(sig.returnType))
    {
        incrementClassReference(sig.returnType);
    }

    for (const ParameterEntry &param : sig.parameters)
    {
        if (!typeChecker_.isBuiltInType(param.type) && !typeChecker_.typeExists(param.type))
        {
            errorCollector_.undeclaredClass(param.type,
                                            param.line > 0 ? param.line : sig.line,
                                            param.column > 0 ? param.column : sig.column);
        }
        else if (!typeChecker_.isBuiltInType(param.type))
        {
            incrementClassReference(param.type);
        }
    }
}

auto SemanticAnalyzer::extractFunctionSignature(ASTNode &node) -> FunctionEntry *
{
    const ASTNode *scopeSpecNode = nullptr;
    const ASTNode *idNode        = nullptr;
    const ASTNode *returnTypeNode = nullptr;
    const ASTNode *paramListNode  = nullptr;

    for (const ASTNode *child : node.getChildren())
    {
        if (child == nullptr) { continue; }
        if (scopeSpecNode == nullptr && child->getType() == ASTNodeType::ScopeSpec) { scopeSpecNode = child; }
        if (idNode        == nullptr && child->getType() == ASTNodeType::Id)         { idNode        = child; }
        if (returnTypeNode == nullptr && isTypeNode(*child))                          { returnTypeNode = child; }
        if (paramListNode  == nullptr && child->getType() == ASTNodeType::FParamList){ paramListNode  = child; }
    }

    if (idNode == nullptr || idNode->getData().empty()) { return nullptr; }

    std::string_view funcName;
    if (scopeSpecNode != nullptr)
    {
        for (const ASTNode *child : scopeSpecNode->getChildren())
        {
            if (child != nullptr && child->getType() == ASTNodeType::Id && !child->getData().empty())
            {
                funcName = arena_.copyStr(std::format("{}::{}", child->getData(), idNode->getData()));
                break;
            }
        }
    }
    if (funcName.empty()) { funcName = arena_.copyStr(idNode->getData()); }

    const std::string_view returnType = returnTypeNode ? extractTypeName(*returnTypeNode) : "void";

    std::vector<ParameterEntry *> paramPtrs;
    if (paramListNode != nullptr)
    {
        for (ASTNode *paramNode : paramListNode->getChildren())
        {
            if (paramNode != nullptr)
            {
                ParameterEntry *p = extractParameter(*paramNode);
                if (p != nullptr) { paramPtrs.push_back(p); }
            }
        }
    }

    auto *paramsBuf = static_cast<ParameterEntry *>(
        arena_.allocate(sizeof(ParameterEntry) * paramPtrs.size(), alignof(ParameterEntry)));
    for (size_t i = 0; i < paramPtrs.size(); ++i) { paramsBuf[i] = *paramPtrs[i]; }

    auto *entry = arena_.create<FunctionEntry>();
    entry->name       = funcName;
    entry->returnType = arena_.copyStr(returnType);
    entry->parameters = std::span{paramsBuf, paramPtrs.size()};
    entry->line       = idNode->getLine();
    entry->column     = idNode->getColumn();
    return entry;
}

auto SemanticAnalyzer::extractParameter(ASTNode &node) -> ParameterEntry *
{
    if (node.getType() != ASTNodeType::FParam) { return nullptr; }

    const ASTNode *typeNode    = nullptr;
    const ASTNode *idNode      = nullptr;
    const ASTNode *dimListNode = nullptr;

    for (const ASTNode *child : node.getChildren())
    {
        if (child == nullptr) { continue; }
        if (typeNode    == nullptr && child->getType() == ASTNodeType::Type)    { typeNode    = child; }
        if (idNode      == nullptr && child->getType() == ASTNodeType::Id)       { idNode      = child; }
        if (dimListNode == nullptr && child->getType() == ASTNodeType::DimList) { dimListNode = child; }
    }

    if (typeNode == nullptr || idNode == nullptr || idNode->getData().empty()) { return nullptr; }

    auto *param = arena_.create<ParameterEntry>();
    param->name       = arena_.copyStr(idNode->getData());
    param->type       = arena_.copyStr(extractTypeName(*typeNode));
    param->line       = idNode->getLine();
    param->column     = idNode->getColumn();
    param->dimensions = extractDimensions(dimListNode, arena_);
    return param;
}

auto SemanticAnalyzer::resolveMethodOwnerClass(std::string_view funcName) const -> std::string_view
{
    if (!currentClass_.empty()) { return currentClass_; }

    const size_t sepPos = funcName.find("::");
    if (sepPos != std::string_view::npos && sepPos > 0)
    {
        return funcName.substr(0, sepPos);
    }

    return {};
}

void SemanticAnalyzer::incrementClassReference(std::string_view className)
{
    if (className.empty() || typeChecker_.isBuiltInType(className)) { return; }
    ClassEntry *entry = symbolTable_.lookupClass(className);
    if (entry != nullptr) { ++entry->referenceCount; }
}

void SemanticAnalyzer::incrementFunctionReference(std::string_view funcName)
{
    FunctionEntry *entry = symbolTable_.lookupFunction(funcName);
    if (entry != nullptr) { ++entry->referenceCount; return; }

    const size_t sepPos = funcName.find("::");
    if (sepPos == std::string_view::npos) { return; }

    const std::string_view className  = funcName.substr(0, sepPos);
    const std::string_view methodName = funcName.substr(sepPos + 2);
    ClassEntry *classInfo = symbolTable_.lookupClass(className);
    if (classInfo == nullptr) { return; }
    incrementMethodReference(*classInfo, methodName);
}

void SemanticAnalyzer::incrementMethodReference(ClassEntry &classInfo, std::string_view methodName)
{
    auto it = classInfo.methods.find(methodName);
    if (it == classInfo.methods.end())
    {
        const std::string_view qualName = arena_.copyStr(
            std::format("{}::{}", classInfo.name, methodName));
        it = classInfo.methods.find(qualName);
    }
    if (it != classInfo.methods.end()) { ++(*it).second->referenceCount; }
}

void SemanticAnalyzer::checkCircularInheritance()
{
    for (const ClassEntry *entry : symbolTable_.allClasses())
    {
        std::unordered_set<std::string_view> visited;
        if (hasCircularInheritance(entry->name, visited))
        {
            errorCollector_.circularInheritance(entry->name, entry->line, entry->column);
        }
    }
}

auto SemanticAnalyzer::hasCircularInheritance(std::string_view className,
                                              std::unordered_set<std::string_view> &visited) const -> bool
{
    if (visited.contains(className)) { return true; }
    visited.insert(className);

    const ClassEntry *entry = symbolTable_.lookupClass(className);
    if (entry == nullptr) { visited.erase(className); return false; }

    for (const std::string_view parent : entry->inherits)
    {
        if (hasCircularInheritance(parent, visited)) { return true; }
    }

    visited.erase(className);
    return false;
}

auto SemanticAnalyzer::normalizeMemberCallExpr(ASTNode &node) -> ASTNode &
{
    if (node.getType() != ASTNodeType::StatBlock) { return node; }
    const auto children = node.getChildren();
    if (children.size() < 2) { return node; }

    ASTNode *dotNode = nullptr;
    ASTNode *recvNode = nullptr;

    for (ASTNode *child : children)
    {
        if (child == nullptr) { continue; }
        if (dotNode  == nullptr && child->getType() == ASTNodeType::Dot)  { dotNode  = child; }
        if (recvNode == nullptr && child->getType() == ASTNodeType::Id)   { recvNode = child; }
    }

    if (dotNode == nullptr || recvNode == nullptr) { return node; }
    const auto dotChildren = dotNode->getChildren();
    if (dotChildren.size() < 2) { return node; }

    ASTNode *maybeMethod = dotChildren[0];
    ASTNode *maybeCall   = dotChildren[1];

    if (maybeMethod == nullptr || maybeMethod->getType() != ASTNodeType::Id) { return node; }
    if (maybeCall   == nullptr || maybeCall->getType()   != ASTNodeType::FCall) { return node; }

    return *dotNode;
}

auto SemanticAnalyzer::resolvePosition(const ASTNode *node, const ASTNode *fallback)
    -> std::pair<size_t, size_t>
{
    const auto findFirst = [](const ASTNode *n) -> std::pair<size_t, size_t>
    {
        if (n == nullptr) { return {0, 0}; }
        if (n->getLine() > 0) { return {n->getLine(), n->getColumn() > 0 ? n->getColumn() : 1}; }
        for (const ASTNode *child : n->getChildren())
        {
            if (child == nullptr) { continue; }
            const auto pos = [child]() -> std::pair<size_t, size_t>
            {
                if (child->getLine() > 0)
                {
                    return {child->getLine(), child->getColumn() > 0 ? child->getColumn() : 1};
                }
                return {0, 0};
            }();
            if (pos.first > 0) { return pos; }
        }
        return {0, 0};
    };

    auto pos = findFirst(node);
    if (pos.first > 0) { return pos; }
    pos = findFirst(fallback);
    if (pos.first > 0) { return pos; }
    return {1, 1};
}

auto SemanticAnalyzer::findChildData(const ASTNode &node, ASTNodeType type) -> std::string_view
{
    for (const ASTNode *child : node.getChildren())
    {
        if (child != nullptr && child->getType() == type) { return child->getData(); }
    }
    return {};
}

auto SemanticAnalyzer::extractInheritance(const ASTNode &node, Arena &arena)
    -> std::span<const std::string_view>
{
    const ASTNode *inherList = nullptr;
    for (const ASTNode *child : node.getChildren())
    {
        if (child != nullptr && child->getType() == ASTNodeType::InherList)
        {
            inherList = child;
            break;
        }
    }
    if (inherList == nullptr) { return {}; }

    std::vector<std::string_view> names;
    for (const ASTNode *child : inherList->getChildren())
    {
        if (child != nullptr && child->getType() == ASTNodeType::Id && !child->getData().empty())
        {
            names.push_back(arena.copyStr(child->getData()));
        }
    }

    if (names.empty()) { return {}; }

    auto *buf = static_cast<std::string_view *>(
        arena.allocate(sizeof(std::string_view) * names.size(), alignof(std::string_view)));
    for (size_t i = 0; i < names.size(); ++i) { buf[i] = names[i]; }
    return {buf, names.size()};
}

auto SemanticAnalyzer::extractDimensions(const ASTNode *dimListNode, Arena &arena)
    -> std::span<const int>
{
    if (dimListNode == nullptr) { return {}; }

    std::vector<int> dims;
    for (const ASTNode *child : dimListNode->getChildren())
    {
        if (child == nullptr || child->getType() != ASTNodeType::Dim) { continue; }
        const std::string_view data = child->getData();
        if (data.empty()) { dims.push_back(0); continue; }
        int val = 0;
        for (const char c : data)
        {
            if (c >= '0' && c <= '9') { val = val * 10 + (c - '0'); }
        }
        dims.push_back(val);
    }

    if (dims.empty()) { return {}; }

    auto *buf = static_cast<int *>(arena.allocate(sizeof(int) * dims.size(), alignof(int)));
    for (size_t i = 0; i < dims.size(); ++i) { buf[i] = dims[i]; }
    return {buf, dims.size()};
}

auto SemanticAnalyzer::extractTypeName(const ASTNode &typeNode) noexcept -> std::string_view
{
    const std::string_view data = typeNode.getData();
    return data.empty() ? "unknown" : data;
}

auto SemanticAnalyzer::isTypeNode(const ASTNode &node) noexcept -> bool
{
    return node.getType() == ASTNodeType::Type;
}

auto SemanticAnalyzer::isValueTypeNode(const ASTNode &node) noexcept -> bool
{
    return isTypeNode(node) && node.getData() != "void";
}
