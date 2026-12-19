#include "Semantic/SemanticAnalyzer.hpp"

#include "AST/ASTFilters.hpp"
#include "AST/ASTNode.hpp"
#include "Memory/Arena.hpp"
#include "Semantic/SemanticError.hpp"
#include "Semantic/SymbolTable.hpp"
#include "Semantic/TypeChecker.hpp"
#include "Utils/Ranges/Algorithms.hpp"
#include "Utils/Ranges/Collectors.hpp"
#include "Utils/Ranges/Filters.hpp"
#include "Utils/Ranges/Transforms.hpp"
#include "Utils/Str/Str.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

auto SemanticAnalyzer::errors() const noexcept -> std::span<const SemanticError>
{
    return errorCollector_.errors();
}

auto SemanticAnalyzer::symbolTable() const noexcept -> const SymbolTable&
{
    return symbolTable_;
}

auto SemanticAnalyzer::symbolTable() noexcept -> SymbolTable&
{
    return symbolTable_;
}

auto SemanticAnalyzer::hasErrors() const noexcept -> bool
{
    return errorCollector_.hasErrors();
}

SemanticAnalyzer::SemanticAnalyzer(
    ASTNode* root, Arena& arena
)
    : arena_(arena)
    , interner_(arena)
    , symbolTable_(arena)
    , errorCollector_(arena)
    , typeChecker_(symbolTable_, errorCollector_)
    , validatedClassDecls_(arena.resource())
    , preRegisteredFunctionDefs_(arena.resource())
{
    if (root != nullptr)
    {
        analyze(root);
    }
}

void SemanticAnalyzer::analyze(
    ASTNode* root
)
{
    root->accept(*this);
    validateMemberShadowing();
    checkUndefinedMemberMethodDeclarations();
    checkCircularInheritance();
    checkCircularClassDependencies();
}

auto SemanticAnalyzer::functionSignaturesMatch(
    const FunctionEntry& lhs, const FunctionEntry& rhs
) noexcept -> bool
{
    if (lhs.returnType != rhs.returnType)
    {
        return false;
    }
    if (lhs.parameters.size() != rhs.parameters.size())
    {
        return false;
    }

    return std::ranges::all_of(
        std::views::zip(lhs.parameters, rhs.parameters), [](const auto& zipped) -> bool {
            const auto& [lp, rp] = zipped;
            return lp.type == rp.type && std::ranges::equal(lp.dimensions, rp.dimensions);
        }
    );
}

auto SemanticAnalyzer::findInheritedMemberOwner(
    const ClassEntry& classInfo,
    std::string_view memberName,
    std::unordered_set<std::string_view>& visited
) const -> std::string_view
{
    if (visited.contains(classInfo.name))
    {
        return {};
    }
    visited.insert(classInfo.name);

    for (const std::string_view parentName : classInfo.inherits)
    {
        const ClassEntry* parent = symbolTable_.lookupClass(parentName);
        if (parent == nullptr)
        {
            continue;
        }
        if (visited.contains(parent->name))
        {
            continue;
        }

        if (parent->members.contains(memberName))
        {
            return parent->name;
        }

        if (const std::string_view owner = findInheritedMemberOwner(*parent, memberName, visited);
            !owner.empty())
        {
            return owner;
        }
    }

    return {};
}

auto SemanticAnalyzer::findInheritedMethodOwner(
    const ClassEntry& classInfo,
    const FunctionEntry& methodSig,
    std::unordered_set<std::string_view>& visited
) const -> std::string_view
{
    if (visited.contains(classInfo.name))
    {
        return {};
    }
    visited.insert(classInfo.name);

    for (const std::string_view parentName : classInfo.inherits)
    {
        const ClassEntry* parent = symbolTable_.lookupClass(parentName);
        if (parent == nullptr)
        {
            continue;
        }
        if (visited.contains(parent->name))
        {
            continue;
        }

        bool hasMatchingSignature = false;
        if (auto it = parent->methods.find(methodSig.name);
            it != parent->methods.end() && (*it).second != nullptr)
        {
            hasMatchingSignature = functionSignaturesMatch(*(*it).second, methodSig);
        }

        if (!hasMatchingSignature)
        {
            hasMatchingSignature = std::ranges::any_of(
                parent->overloadedMethods, [&](const FunctionEntry* candidate) -> bool {
                    return candidate != nullptr && candidate->name == methodSig.name &&
                           functionSignaturesMatch(*candidate, methodSig);
                }
            );
        }

        if (hasMatchingSignature)
        {
            return parent->name;
        }

        if (const std::string_view owner = findInheritedMethodOwner(*parent, methodSig, visited);
            !owner.empty())
        {
            return owner;
        }
    }

    return {};
}

void SemanticAnalyzer::visit(
    ASTNode& node
)
{
    typeChecker_.inferType(node);
    for (ASTNode* child : node.getChildren() | utils::ranges::nonNull)
    {
        child->accept(*this);
    }
}

void SemanticAnalyzer::visit(
    ProgNode& node
)
{
    validatedClassDecls_.clear();
    preRegisteredFunctionDefs_.clear();

    for (ASTNode* classList : ast::childrenOfType(node, ASTNodeType::ClassList))
    {
        for (ASTNode* classNode : ast::childrenOfType(*classList, ASTNodeType::ClassDecl))
        {
            preRegisterClass(*classNode);
        }
    }

    for (ASTNode* funcDefList : ast::childrenOfType(node, ASTNodeType::FuncDefList))
    {
        for (ASTNode* funcDefNode : ast::childrenOfType(*funcDefList, ASTNodeType::FuncDef))
        {
            preRegisterFunctionDefinition(*funcDefNode);
        }
    }

    for (ASTNode* child : ast::childrenOf(node))
    {
        if (child->getType() == ASTNodeType::StatBlock)
        {
            visitMainBody(*child);
        }
        else
        {
            child->accept(*this);
        }
    }
}

void SemanticAnalyzer::visit(
    ClassDeclNode& node
)
{
    const std::string_view className = findChildData(node, ASTNodeType::Id);
    if (className.empty())
    {
        return;
    }

    ClassEntry* classInfo = symbolTable_.lookupClass(className);
    if (classInfo == nullptr)
    {
        return;
    }

    const bool isDuplicateDecl = validatedClassDecls_.contains(className);
    if (isDuplicateDecl)
    {
        const auto [line, column] = resolvePosition(&node);
        errorCollector_.duplicateDeclaration(className, line, column, classInfo->line);
    }

    const auto classPos = resolvePosition(&node);
    if (!isDuplicateDecl)
    {
        validateClassInheritance(*classInfo, classPos.first, classPos.second);
    }

    const bool previousDuplicateDeclState = processingDuplicateClassDecl_;
    processingDuplicateClassDecl_ = isDuplicateDecl;

    symbolTable_.enterScope(className, ScopeKind::Class, node.getLine());

    const ASTNode* membList = node.findFirstChild(ASTNodeType::MembList);
    if (membList != nullptr)
    {
        processClassMemberList(*membList, *classInfo);
    }

    symbolTable_.exitScope(node.getLine());
    processingDuplicateClassDecl_ = previousDuplicateDeclState;
    if (!isDuplicateDecl)
    {
        validatedClassDecls_.insert(classInfo->name);
    }
}

void SemanticAnalyzer::visit(
    FuncDefListNode& node
)
{
    for (ASTNode* child : node.getChildren() | utils::ranges::nonNull)
    {
        child->accept(*this);
    }
}

void SemanticAnalyzer::visit(
    FuncDefNode& node
)
{
    auto itPreRegistered = preRegisteredFunctionDefs_.find(&node);
    const bool isPreRegistered =
        itPreRegistered != preRegisteredFunctionDefs_.end() && itPreRegistered->second != nullptr;

    FunctionEntry* sig = isPreRegistered ? itPreRegistered->second : extractFunctionSignature(node);
    if (sig == nullptr)
    {
        return;
    }

    const bool isQualifiedMethodDefinition = utils::str::splitQualified(sig->name).has_value();

    std::vector<const FunctionEntry*> candidates;
    symbolTable_.collectFunctionsByName(sig->name, candidates);

    const auto isEarlier = [&](const FunctionEntry& lhs, const FunctionEntry& rhs) -> bool {
        if (lhs.line != rhs.line)
        {
            return lhs.line < rhs.line;
        }
        return lhs.column < rhs.column;
    };

    const FunctionEntry* duplicateMatch = nullptr;
    bool hasEarlierCandidate = false;
    for (const FunctionEntry* candidate : candidates)
    {
        if (candidate == nullptr || candidate == sig)
        {
            continue;
        }

        if (!isEarlier(*candidate, *sig))
        {
            continue;
        }

        hasEarlierCandidate = true;
        if (functionSignaturesMatch(*sig, *candidate))
        {
            duplicateMatch = candidate;
            break;
        }
    }

    if (duplicateMatch != nullptr)
    {
        errorCollector_.duplicateDeclaration(
            sig->name, sig->line, sig->column, duplicateMatch->line
        );
        return;
    }

    if (hasEarlierCandidate && !isQualifiedMethodDefinition)
    {
        const auto parts = utils::str::splitQualified(sig->name);
        errorCollector_.overloadedFunction(
            parts ? parts->second : sig->name,
            parts ? parts->first : std::string_view{},
            sig->line,
            sig->column
        );
    }

    validateFunctionSignatureTypes(*sig, node);

    if (currentClass_.empty())
    {
        validateMethodDefinition(*sig, node);
    }

    currentFunction_ = sig->name;
    currentFunctionSignature_ = sig;
    hasReturnStatement_ = false;

    if (!isPreRegistered)
    {
        symbolTable_.addFunction(sig);
    }
    symbolTable_.enterScope(sig->name, ScopeKind::Function, node.getLine());

    registerFunctionParameters(*sig);

    const std::string_view ownerClass = resolveMethodOwnerClass(sig->name);
    setupMethodContext(*sig, ownerClass);

    if (ASTNode* body =
            utils::ranges::firstOrNull(ast::childrenOfType(node, ASTNodeType::StatBlock))
                .value_or(nullptr))
    {
        visitFunctionBody(*body);
    }

    if (sig->returnType != "void" && !hasReturnStatement_)
    {
        errorCollector_.missingReturnStatement(sig->name, sig->line, sig->column);
    }

    typeChecker_.clearCurrentClassContext();
    symbolTable_.exitScope(node.getLine());
    currentFunction_ = {};
    currentFunctionSignature_ = nullptr;
}

void SemanticAnalyzer::visit(
    FuncDeclNode& node
)
{
    FunctionEntry* sig = extractFunctionSignature(node);
    if (sig == nullptr || currentClass_.empty())
    {
        return;
    }

    validateFunctionSignatureTypes(*sig, node);

    ClassEntry* classInfo = symbolTable_.lookupClass(currentClass_);
    if (classInfo == nullptr)
    {
        return;
    }

#ifndef HASHTABLE_USE_STD
    auto _ = classInfo->methods.emplace(sig->name, sig);
#else
    auto _ = classInfo->methods.emplace(sig->name, sig);
#endif /* HASHTABLE_USE_STD */
}

void SemanticAnalyzer::visit(
    VarDeclNode& node
)
{
    processVarDecl(node, SymbolKind::Variable);
}

void SemanticAnalyzer::visit(
    StatBlockNode& node
)
{
    bool foundReturn = false;
    for (ASTNode* child : node.getChildren() | utils::ranges::nonNull)
    {
        if (foundReturn)
        {
            const auto [line, column] = resolvePosition(child, &node);
            errorCollector_.unreachableCode(line, column, 1);
        }

        child->accept(*this);

        if (child->getType() == ASTNodeType::ReturnStat)
        {
            foundReturn = true;
        }
    }
}

void SemanticAnalyzer::visit(
    IdNode& node
)
{
    typeChecker_.inferType(node);
    const std::string_view name = node.getData();
    if (!name.empty())
    {
        symbolTable_.addReference(
            name, node.getLine(), node.getColumn(), name.size(), ReferenceEntry::Kind::Read
        );
    }
}

void SemanticAnalyzer::visit(
    AssignStatNode& node
)
{
    const auto children = node.getChildren();
    if (children.size() < 2)
    {
        return;
    }

    ASTNode& leftNode = *children[0];
    ASTNode& rightNode = normalizeMemberCallExpr(*children[1]);

    auto leftType = typeChecker_.inferType(leftNode);
    auto rightType = typeChecker_.inferType(rightNode);

    if (leftType && rightType)
    {
        const auto assignPos = resolvePosition(&leftNode, &node);
        typeChecker_.checkAssignment(*leftType, *rightType, assignPos.first, assignPos.second, 1);
    }

    if (leftNode.getType() == ASTNodeType::Id && !leftNode.getData().empty())
    {
        const auto leftPos = resolvePosition(&leftNode, &node);
        symbolTable_.addReference(
            leftNode.getData(),
            leftPos.first,
            leftPos.second,
            leftNode.getData().size(),
            ReferenceEntry::Kind::Write
        );
    }
}

void SemanticAnalyzer::visit(
    IfStatNode& node
)
{
    const auto children = node.getChildren();
    if (children.empty())
    {
        return;
    }

    if (children[0] != nullptr)
    {
        children[0]->accept(*this);
    }

    if (children.size() > 1 && children[1] != nullptr)
    {
        symbolTable_.enterScope("if-then", ScopeKind::Block, node.getLine());
        children[1]->accept(*this);
        symbolTable_.exitScope();
    }

    if (children.size() > 2 && children[2] != nullptr)
    {
        symbolTable_.enterScope("if-else", ScopeKind::Block, node.getLine());
        children[2]->accept(*this);
        symbolTable_.exitScope();
    }
}

void SemanticAnalyzer::visit(
    WhileStatNode& node
)
{
    const auto children = node.getChildren();
    if (children.empty())
    {
        return;
    }

    if (children[0] != nullptr)
    {
        children[0]->accept(*this);
    }

    if (children.size() > 1 && children[1] != nullptr)
    {
        symbolTable_.enterScope("while", ScopeKind::Block, node.getLine());
        children[1]->accept(*this);
        symbolTable_.exitScope();
    }
}

void SemanticAnalyzer::visit(
    GetStatNode& node
)
{
    visitIOStatement(node);
}
void SemanticAnalyzer::visit(
    PutStatNode& node
)
{
    visitIOStatement(node);
}

void SemanticAnalyzer::visit(
    ReturnStatNode& node
)
{
    hasReturnStatement_ = true;

    if (currentFunctionSignature_ == nullptr)
    {
        return;
    }

    const FunctionEntry* funcSig = currentFunctionSignature_;
    if (funcSig == nullptr)
    {
        return;
    }

    ASTNode* returnExpr = utils::ranges::firstOrNull(ast::childrenOf(node)).value_or(nullptr);

    if (returnExpr != nullptr)
    {
        returnExpr->accept(*this);
    }

    std::optional<TypeInfo> returnType;
    if (returnExpr != nullptr)
    {
        if (returnExpr->getType() == ASTNodeType::Id && !returnExpr->getData().empty())
        {
            const SymbolEntry* sym =
                symbolTable_.lookupSymbol(returnExpr->getData(), returnExpr->getLine());
            if (sym != nullptr)
            {
                returnType = makeTypeInfo(*sym);
            }
        }
        else
        {
            returnType = typeChecker_.inferType(*returnExpr);
        }
    }

    const auto [retLine, retCol] = resolvePosition(&node);
    typeChecker_.checkReturnType(funcSig->returnType, returnType, retLine, retCol);
}

void SemanticAnalyzer::visit(
    FCallNode& node
)
{
    typeChecker_.inferType(node);

    const ASTNode* idChild = node.findFirstChild(ASTNodeType::Id);
    if (idChild != nullptr && !idChild->getData().empty())
    {
        incrementFunctionReference(idChild->getData());
        const auto [callLine, callCol] = resolvePosition(idChild, &node);
        symbolTable_.addReference(
            idChild->getData(),
            callLine,
            callCol,
            idChild->getData().size(),
            ReferenceEntry::Kind::Call
        );
    }
}

void SemanticAnalyzer::visit(
    DotNode& node
)
{
    typeChecker_.inferType(node);

    const auto children = node.getChildren();
    if (children.size() < 2)
    {
        return;
    }

    const ASTNode* receiver = children[0];
    const ASTNode* member = children[1];

    if (receiver == nullptr || member == nullptr)
    {
        return;
    }
    if (receiver->getType() != ASTNodeType::Id || receiver->getData().empty())
    {
        return;
    }
    if (member->getType() != ASTNodeType::Id || member->getData().empty())
    {
        return;
    }

    const SymbolEntry* recvSym =
        symbolTable_.lookupSymbol(receiver->getData(), receiver->getLine());
    if (recvSym == nullptr)
    {
        return;
    }

    ClassEntry* classInfo = symbolTable_.lookupClass(recvSym->type);
    if (classInfo == nullptr)
    {
        return;
    }

    const bool isMethodCall = children.size() > 2 && children[2]->getType() == ASTNodeType::FCall;
    if (isMethodCall)
    {
        incrementFunctionReference(utils::str::qualifiedName(recvSym->type, member->getData()));
        incrementMethodReference(*classInfo, member->getData());
    }
}

void SemanticAnalyzer::visitMainBody(
    ASTNode& node
)
{
    auto* mainEntry = arena_.create<FunctionEntry>();
    mainEntry->name = interner_.intern("main");
    mainEntry->returnType = interner_.intern("");
    mainEntry->parameters = {};
    mainEntry->line = node.getLine();
    mainEntry->column = node.getColumn();

    symbolTable_.addFunction(mainEntry);
    symbolTable_.enterScope("main", ScopeKind::Function, node.getLine());

    currentFunction_ = "main";
    currentFunctionSignature_ = mainEntry;
    node.accept(*this);
    symbolTable_.exitScope(node.getLine());
    currentFunction_ = {};
    currentFunctionSignature_ = nullptr;
}

void SemanticAnalyzer::preRegisterClass(
    ASTNode& node
)
{
    const std::string_view className = findChildData(node, ASTNodeType::Id);
    if (className.empty())
    {
        return;
    }

    if (symbolTable_.lookupClass(className) != nullptr)
    {
        return;
    }

    auto* entry = arena_.create<ClassEntry>();
    entry->name = interner_.intern(className);
    entry->inherits = extractInheritance(node, arena_);
    const ASTNode* idNode = node.findFirstChild(ASTNodeType::Id);
    const auto [line, col] = resolvePosition(idNode, &node);
    entry->line = line;
    entry->column = col;
    symbolTable_.addClass(entry);
}

void SemanticAnalyzer::preRegisterFunctionDefinition(
    ASTNode& node
)
{
    FunctionEntry* sig = extractFunctionSignature(node);
    if (sig == nullptr)
    {
        return;
    }

    preRegisteredFunctionDefs_.insert_or_assign(&node, sig);
    symbolTable_.addFunction(sig);
}

void SemanticAnalyzer::validateClassInheritance(
    ClassEntry& classInfo, size_t classLine, size_t classCol
)
{
    std::unordered_set<std::string_view> seenParents;

    for (const std::string_view parent : classInfo.inherits)
    {
        if (parent == classInfo.name)
        {
            errorCollector_.selfInheritance(classInfo.name, classLine, classCol);
            continue;
        }

        if (seenParents.contains(parent))
        {
            errorCollector_.duplicateInheritance(classInfo.name, parent, classLine, classCol);
            continue;
        }

        for (const std::string_view previousParent : seenParents)
        {
            std::unordered_set<std::string_view> visited;
            if (hasInheritancePath(parent, previousParent, visited))
            {
                errorCollector_.redundantInheritance(
                    classInfo.name, previousParent, parent, classLine, classCol
                );
                break;
            }

            visited.clear();
            if (hasInheritancePath(previousParent, parent, visited))
            {
                errorCollector_.redundantInheritance(
                    classInfo.name, parent, previousParent, classLine, classCol
                );
                break;
            }
        }

        seenParents.insert(parent);
        incrementClassReference(parent);
        const ClassEntry* parentEntry = symbolTable_.lookupClass(parent);
        if (parentEntry == nullptr)
        {
            errorCollector_.undeclaredClass(parent, classLine, classCol);
        }
    }
}

void SemanticAnalyzer::processClassMemberList(
    const ASTNode& membList, ClassEntry& classInfo
)
{
    for (const ASTNode* membDeclNode :
         ast::childrenOfType(membList, ASTNodeType::MembDecl) | ast::withNonEmptyChildren)
    {
        const Visibility vis = (membDeclNode->getVisibility() == VisibilityKind::Private)
                                   ? Visibility::Private
                                   : Visibility::Public;

        for (ASTNode* memberNode : ast::childrenOf(*membDeclNode))
        {
            if (memberNode->getType() == ASTNodeType::VarDecl)
            {
                processMemberVarDecl(*memberNode, vis, classInfo);
            }
            else if (memberNode->getType() == ASTNodeType::FuncDecl)
            {
                processMemberMethodDecl(*memberNode, vis, classInfo);
            }
        }
    }

    if (processingDuplicateClassDecl_)
    {
        return;
    }

    for (const auto [memberName, memberSym] : classInfo.members)
    {
        if (memberSym == nullptr)
        {
            continue;
        }
        if (classInfo.methods.contains(memberName))
        {
            errorCollector_.classVariableShadowsMethod(
                memberName, classInfo.name, memberSym->line, memberSym->column
            );
            continue;
        }

        const bool shadowsOverloadedMethod = std::ranges::any_of(
            classInfo.overloadedMethods, [&](const FunctionEntry* method) -> bool {
                return method != nullptr && method->name == memberName;
            }
        );
        if (shadowsOverloadedMethod)
        {
            errorCollector_.classVariableShadowsMethod(
                memberName, classInfo.name, memberSym->line, memberSym->column
            );
        }
    }
}

void SemanticAnalyzer::processMemberVarDecl(
    ASTNode& memberNode, Visibility vis, ClassEntry& classInfo
)
{
    SymbolEntry* sym = processVarDecl(memberNode, SymbolKind::Property);
    if (sym == nullptr)
    {
        return;
    }

    sym->visibility = vis;
    sym->classOwner = classInfo.name;
    auto* symCopy = arena_.create<SymbolEntry>(*sym);
#ifndef HASHTABLE_USE_STD
    classInfo.members.insertOrAssign(sym->name, symCopy);
#else
    classInfo.members[sym->name] = symCopy;
#endif /* HASHTABLE_USE_STD */
}

void SemanticAnalyzer::processMemberMethodDecl(
    ASTNode& memberNode, Visibility vis, ClassEntry& classInfo
)
{
    FunctionEntry* method = extractFunctionSignature(memberNode);
    if (method == nullptr)
    {
        return;
    }
    method->visibility = vis;

    std::vector<const FunctionEntry*> existingCandidates;
    if (auto it = classInfo.methods.find(method->name);
        it != classInfo.methods.end() && (*it).second != nullptr)
    {
        existingCandidates.push_back((*it).second);
    }
    for (const FunctionEntry* candidate : classInfo.overloadedMethods)
    {
        if (candidate != nullptr && candidate->name == method->name)
        {
            existingCandidates.push_back(candidate);
        }
    }

    if (!existingCandidates.empty())
    {
        const auto [line, col] = resolvePosition(&memberNode);
        const bool hasExactSignature =
            std::ranges::any_of(existingCandidates, [&](const FunctionEntry* candidate) -> bool {
                return candidate != nullptr && functionSignaturesMatch(*method, *candidate);
            });

        if (hasExactSignature)
        {
            if (!processingDuplicateClassDecl_)
            {
                const FunctionEntry* existing = existingCandidates.front();
                errorCollector_.duplicateDeclaration(
                    method->name, line, col, existing != nullptr ? existing->line : line
                );
            }
            return;
        }

        errorCollector_.overloadedFunction(method->name, classInfo.name, line, col);
        classInfo.overloadedMethods.push_back(method);
        return;
    }

#ifndef HASHTABLE_USE_STD
    classInfo.methods.emplace(method->name, method);
#else
    classInfo.methods.emplace(method->name, method);
#endif /* HASHTABLE_USE_STD */
}

void SemanticAnalyzer::validateMethodDefinition(
    const FunctionEntry& sig, ASTNode& node
)
{
    const std::string_view funcName = sig.name;
    const auto parts = utils::str::splitQualified(funcName);
    if (!parts)
    {
        return;
    }
    const auto [defClass, shortName] = *parts;
    ClassEntry* owner = symbolTable_.lookupClass(defClass);

    if (owner == nullptr)
    {
        const auto [line, col] = resolvePosition(&node);
        errorCollector_.undeclaredClass(defClass, line, col);
        return;
    }

    std::vector<const FunctionEntry*> declaredCandidates;
    if (auto it = owner->methods.find(shortName);
        it != owner->methods.end() && (*it).second != nullptr)
    {
        declaredCandidates.push_back((*it).second);
    }
    else if (
        auto qit = owner->methods.find(funcName);
        qit != owner->methods.end() && (*qit).second != nullptr)
    {
        declaredCandidates.push_back((*qit).second);
    }

    for (const FunctionEntry* candidate : owner->overloadedMethods)
    {
        if (candidate != nullptr && candidate->name == shortName)
        {
            declaredCandidates.push_back(candidate);
        }
    }

    if (declaredCandidates.empty())
    {
        errorCollector_.orphanMethodDefinition(shortName, defClass, sig.line, sig.column);
        return;
    }

    const FunctionEntry* declared = nullptr;
    for (const FunctionEntry* candidate : declaredCandidates)
    {
        if (candidate != nullptr && functionSignaturesMatch(*candidate, sig))
        {
            declared = candidate;
            break;
        }
    }

    if (declared == nullptr)
    {
        errorCollector_.signatureMismatch(
            shortName,
            defClass,
            "no matching declaration found for this overload",
            sig.line,
            sig.column
        );
        return;
    }

    if (declared->returnType != sig.returnType)
    {
        errorCollector_.signatureMismatch(
            shortName,
            defClass,
            std::format(
                "return type declared as '{}', definition has '{}'",
                declared->returnType,
                sig.returnType
            ),
            sig.line,
            sig.column
        );
    }

    if (declared->parameters.size() != sig.parameters.size())
    {
        errorCollector_.signatureMismatch(
            shortName,
            defClass,
            std::format(
                "declared with {} parameter(s), definition has {}",
                declared->parameters.size(),
                sig.parameters.size()
            ),
            sig.line,
            sig.column
        );
        return;
    }

    for (auto&& [idx, params] :
         std::views::enumerate(std::views::zip(declared->parameters, sig.parameters)))
    {
        const auto& [decPar, sigPar] = params;
        if (decPar.type != sigPar.type)
        {
            errorCollector_.signatureMismatch(
                shortName,
                defClass,
                std::format(
                    "parameter {}: declared as '{}', definition has '{}'",
                    idx + 1,
                    decPar.type,
                    sigPar.type
                ),
                sig.line,
                sig.column
            );
        }
    }
}

void SemanticAnalyzer::registerFunctionParameters(
    const FunctionEntry& sig
)
{
    for (const ParameterEntry& param : sig.parameters)
    {
        auto* paramSym = arena_.create<SymbolEntry>();
        paramSym->name = param.name;
        paramSym->type = param.type;
        paramSym->kind = SymbolKind::Parameter;
        paramSym->line = param.line;
        paramSym->column = param.column;
        paramSym->length = param.name.size();
        paramSym->isArray = !param.dimensions.empty();
        paramSym->dimensions = param.dimensions;
        symbolTable_.addSymbol(paramSym);
    }
}

void SemanticAnalyzer::setupMethodContext(
    const FunctionEntry& sig, std::string_view ownerClass
)
{
    if (!ownerClass.empty())
    {
        if (symbolTable_.lookupClass(ownerClass) == nullptr)
        {
            errorCollector_.undeclaredClass(ownerClass, sig.line, sig.column);
        }
        addClassMembersToCurrentScope(ownerClass);
    }
    typeChecker_.setCurrentClassContext(ownerClass);
}

void SemanticAnalyzer::visitFunctionBody(
    ASTNode& node
)
{
    bool hasSeenReturn = false;

    for (ASTNode* child : node.getChildren() | utils::ranges::nonNull)
    {

        if (hasSeenReturn && child->getType() != ASTNodeType::VarDecl)
        {
            const auto [line, column] = resolvePosition(child, &node);
            errorCollector_.unreachableCode(line, column, 1);
        }

        child->accept(*this);

        if (child->getType() == ASTNodeType::ReturnStat)
        {
            hasSeenReturn = true;
        }
    }
}

auto SemanticAnalyzer::processVarDecl(
    ASTNode& node, SymbolKind kind
) -> SymbolEntry*
{
    const auto typeNodeOpt = utils::ranges::findFirst(
        node.getChildren() | utils::ranges::nonNull,
        [](ASTNode* c) -> bool { return isValueTypeNode(*c); }
    );
    const ASTNode* typeNode = typeNodeOpt.value_or(nullptr);
    const ASTNode* idNode = node.findFirstChild(ASTNodeType::Id);
    const ASTNode* dimListNode = node.findFirstChild(ASTNodeType::DimList);

    if (typeNode == nullptr || idNode == nullptr || idNode->getData().empty())
    {
        return nullptr;
    }

    const std::string_view varType = extractTypeName(*typeNode);
    const std::string_view varName = idNode->getData();

    if (typeNode->getType() == ASTNodeType::Type)
    {
        const auto typePos = resolvePosition(typeNode, &node);
        if (!typeChecker_.typeExists(varType))
        {
            errorCollector_.undeclaredClass(varType, typePos.first, typePos.second);
        }
        else if (!TypeChecker::isBuiltInType(varType))
        {
            incrementClassReference(varType);
        }
    }

    const auto dimensions = extractDimensions(dimListNode, arena_);
    const auto idPos = resolvePosition(idNode, &node);

    std::string_view ownerClass;
    bool shadowsClassMember = false;
    if (kind == SymbolKind::Variable)
    {
        ownerClass = resolveMethodOwnerClass(currentFunction_);
    }

    const SymbolEntry* existing =
        SymbolTable::lookupSymbolInScope(varName, symbolTable_.getCurrentScope());
    if (existing != nullptr)
    {
        if (kind == SymbolKind::Variable && !ownerClass.empty() &&
            existing->kind == SymbolKind::Property)
        {
            errorCollector_.localVariableShadowsClassMember(
                varName, ownerClass, idPos.first, idPos.second
            );
            shadowsClassMember = true;
        }
        else
        {
            errorCollector_.duplicateDeclaration(
                varName, idPos.first, idPos.second, existing->line
            );
            return nullptr;
        }
    }

    if (kind == SymbolKind::Variable)
    {
        std::vector<const FunctionEntry*> candidates;
        symbolTable_.collectFunctionsByName(varName, candidates);
        if (!candidates.empty())
        {
            errorCollector_.localVariableShadowsFunction(varName, idPos.first, idPos.second);
        }

        if (!ownerClass.empty() && !shadowsClassMember)
        {
            const ClassEntry* classInfo = symbolTable_.lookupClass(ownerClass);
            if (classInfo != nullptr && classInfo->members.contains(varName))
            {
                errorCollector_.localVariableShadowsClassMember(
                    varName, ownerClass, idPos.first, idPos.second
                );
            }
        }
    }

    auto* sym = arena_.create<SymbolEntry>();
    sym->name = interner_.intern(varName);
    sym->type = interner_.intern(varType);
    sym->kind = kind;
    sym->line = idPos.first;
    sym->column = idPos.second;
    sym->length = varName.size();
    sym->isArray = !dimensions.empty();
    sym->dimensions = dimensions;

    if (kind == SymbolKind::Variable)
    {
        sym->classOwner = ownerClass;
    }

    if (shadowsClassMember)
    {
#ifndef HASHTABLE_USE_STD
        symbolTable_.getCurrentScope()->symbols.insertOrAssign(sym->name, sym);
#else
        symbolTable_.getCurrentScope()->symbols[sym->name] = sym;
#endif /* HASHTABLE_USE_STD */
    }
    else
    {
        symbolTable_.addSymbol(sym);
    }
    return sym;
}

void SemanticAnalyzer::visitIOStatement(
    ASTNode& node
)
{
    for (ASTNode* child : node.getChildren() | utils::ranges::nonNull)
    {
        ASTNode& normalized = normalizeMemberCallExpr(*child);
        auto type = typeChecker_.inferType(normalized);
        if (node.getType() == ASTNodeType::PutStat && type.has_value())
        {
            if (type->baseType == "void")
            {
                const auto [line, column] = resolvePosition(&normalized, &node);
                errorCollector_.invalidOperandType("write", type->baseType, line, column);
            }
        }
        if (&normalized == child)
        {
            child->accept(*this);
        }
    }
}

void SemanticAnalyzer::addClassMembersToCurrentScope(
    std::string_view className
)
{
    const ClassEntry* classInfo = symbolTable_.lookupClass(className);
    if (classInfo == nullptr)
    {
        return;
    }

    Scope* currentScope = symbolTable_.getCurrentScope();
    std::pmr::unordered_set<std::string_view> visited(arena_.resource());
    addClassMembersRecursive(classInfo, currentScope, visited);
}

void SemanticAnalyzer::addClassMembersRecursive(
    const ClassEntry* classInfo,
    Scope* currentScope,
    std::pmr::unordered_set<std::string_view>& visited
)
{
    if (classInfo == nullptr || visited.contains(classInfo->name))
    {
        return;
    }
    visited.insert(classInfo->name);

    for (const std::string_view parentName : classInfo->inherits)
    {
        const ClassEntry* parent = symbolTable_.lookupClass(parentName);
        if (parent != nullptr)
        {
            addClassMembersRecursive(parent, currentScope, visited);
        }
    }

    for (auto [memberName, memberSym] : classInfo->members)
    {
        if (SymbolTable::lookupSymbolInScope(memberName, currentScope) != nullptr)
        {
            continue;
        }

        auto* sym = arena_.create<SymbolEntry>();
        sym->name = memberSym->name;
        sym->type = memberSym->type;
        sym->kind = SymbolKind::Property;
        sym->line = memberSym->line;
        sym->column = memberSym->column;
        sym->length = memberSym->length;
        sym->isArray = memberSym->isArray;
        sym->dimensions = memberSym->dimensions;
        sym->visibility = memberSym->visibility;
        sym->classOwner = classInfo->name;
        symbolTable_.addSymbol(sym);
    }
}

void SemanticAnalyzer::validateFunctionSignatureTypes(
    const FunctionEntry& sig, ASTNode& node
)
{
    const auto sigPos = resolvePosition(&node);

    if (!TypeChecker::isBuiltInType(sig.returnType) && !typeChecker_.typeExists(sig.returnType))
    {
        errorCollector_.undeclaredClass(
            sig.returnType,
            sig.line > 0 ? sig.line : sigPos.first,
            sig.column > 0 ? sig.column : sigPos.second
        );
    }
    else if (!TypeChecker::isBuiltInType(sig.returnType))
    {
        incrementClassReference(sig.returnType);
    }

    for (const ParameterEntry& param : sig.parameters)
    {
        if (!TypeChecker::isBuiltInType(param.type) && !typeChecker_.typeExists(param.type))
        {
            errorCollector_.undeclaredClass(
                param.type,
                param.line > 0 ? param.line : sig.line,
                param.column > 0 ? param.column : sig.column
            );
        }
        else if (!TypeChecker::isBuiltInType(param.type))
        {
            incrementClassReference(param.type);
        }
    }
}

auto SemanticAnalyzer::extractFunctionSignature(
    ASTNode& node
) -> FunctionEntry*
{
    const ASTNode* scopeSpecNode = node.findFirstChild(ASTNodeType::ScopeSpec);
    const ASTNode* idNode = node.findFirstChild(ASTNodeType::Id);
    const ASTNode* returnTypeNode = node.findFirstChild(ASTNodeType::Type);
    const ASTNode* paramListNode = node.findFirstChild(ASTNodeType::FParamList);

    if (idNode == nullptr || idNode->getData().empty())
    {
        return nullptr;
    }

    std::string_view funcName;
    if (scopeSpecNode != nullptr)
    {
        const auto scopeIdOpt = utils::ranges::firstOrNull(
            ast::childrenOfType(*scopeSpecNode, ASTNodeType::Id) | ast::withNonEmptyData
        );
        if (scopeIdOpt)
        {
            funcName = interner_.intern(
                utils::str::qualifiedName((*scopeIdOpt)->getData(), idNode->getData())
            );
        }
    }
    if (funcName.empty())
    {
        funcName = interner_.intern(idNode->getData());
    }

    const std::string_view returnType =
        (returnTypeNode != nullptr) ? extractTypeName(*returnTypeNode) : "void";

    auto params = (paramListNode != nullptr)
                      ? utils::ranges::toVector(
                            ast::childrenOf(*paramListNode) |
                            std::views::transform([&](ASTNode* n) -> ParameterEntry* {
                                return extractParameter(*n);
                            }) |
                            utils::ranges::nonNull | utils::ranges::deref
                        )
                      : std::vector<ParameterEntry>{};

    auto* entry = arena_.create<FunctionEntry>();
    entry->name = funcName;
    entry->returnType = interner_.intern(returnType);
    entry->parameters = arena_.copyVec(params);
    entry->line = idNode->getLine();
    entry->column = idNode->getColumn();
    return entry;
}

auto SemanticAnalyzer::extractParameter(
    ASTNode& node
) -> ParameterEntry*
{
    if (node.getType() != ASTNodeType::FParam)
    {
        return nullptr;
    }

    const ASTNode* typeNode = node.findFirstChild(ASTNodeType::Type);
    const ASTNode* idNode = node.findFirstChild(ASTNodeType::Id);
    const ASTNode* dimListNode = node.findFirstChild(ASTNodeType::DimList);

    if (typeNode == nullptr || idNode == nullptr || idNode->getData().empty())
    {
        return nullptr;
    }

    auto* param = arena_.create<ParameterEntry>();
    param->name = interner_.intern(idNode->getData());
    param->type = interner_.intern(extractTypeName(*typeNode));
    param->line = idNode->getLine();
    param->column = idNode->getColumn();
    param->dimensions = extractDimensions(dimListNode, arena_);
    return param;
}

auto SemanticAnalyzer::resolveMethodOwnerClass(
    std::string_view funcName
) const -> std::string_view
{
    if (!currentClass_.empty())
    {
        return currentClass_;
    }

    if (const auto parts = utils::str::splitQualified(funcName); parts && !parts->first.empty())
    {
        return parts->first;
    }

    return {};
}

void SemanticAnalyzer::incrementClassReference(
    std::string_view className
)
{
    if (className.empty() || TypeChecker::isBuiltInType(className))
    {
        return;
    }
    ClassEntry* entry = symbolTable_.lookupClass(className);
    if (entry != nullptr)
    {
        ++entry->referenceCount;
    }
}

void SemanticAnalyzer::incrementFunctionReference(
    std::string_view funcName
)
{
    FunctionEntry* entry = symbolTable_.lookupFunction(funcName);
    if (entry != nullptr)
    {
        ++entry->referenceCount;
        return;
    }

    const auto parts = utils::str::splitQualified(funcName);
    if (!parts)
    {
        return;
    }
    const auto [className, methodName] = *parts;
    ClassEntry* classInfo = symbolTable_.lookupClass(className);
    if (classInfo == nullptr)
    {
        return;
    }
    incrementMethodReference(*classInfo, methodName);
}

void SemanticAnalyzer::incrementMethodReference(
    ClassEntry& classInfo, std::string_view methodName
)
{
    auto it = classInfo.methods.find(methodName);
    if (it == classInfo.methods.end())
    {
        const std::string_view qualName =
            interner_.intern(utils::str::qualifiedName(classInfo.name, methodName));
        it = classInfo.methods.find(qualName);
    }
    if (it != classInfo.methods.end())
    {
        ++(*it).second->referenceCount;
    }
}

void SemanticAnalyzer::validateMemberShadowing()
{
    for (const ClassEntry* const classInfo : symbolTable_.allClasses() | utils::ranges::nonNull)
    {
        std::unordered_set<std::string_view> visited;

        for (auto [memberName, memberSym] : classInfo->members)
        {
            visited.clear();
            if (const std::string_view inheritedFrom =
                    findInheritedMemberOwner(*classInfo, memberName, visited);
                !inheritedFrom.empty())
            {
                if (inheritedFrom != classInfo->name)
                {
                    errorCollector_.shadowedInheritedMember(
                        memberName,
                        classInfo->name,
                        inheritedFrom,
                        memberSym->line,
                        memberSym->column
                    );
                }
            }
        }

        for (auto [methodName, methodEntry] : classInfo->methods)
        {
            if (methodEntry == nullptr)
            {
                continue;
            }
            visited.clear();
            if (const std::string_view inheritedFrom =
                    findInheritedMethodOwner(*classInfo, *methodEntry, visited);
                !inheritedFrom.empty())
            {
                if (inheritedFrom != classInfo->name)
                {
                    errorCollector_.overriddenInheritedMethod(
                        methodName,
                        classInfo->name,
                        inheritedFrom,
                        methodEntry->line,
                        methodEntry->column
                    );
                }
            }
        }

        for (const FunctionEntry* methodEntry : classInfo->overloadedMethods)
        {
            if (methodEntry == nullptr)
            {
                continue;
            }
            visited.clear();
            if (const std::string_view inheritedFrom =
                    findInheritedMethodOwner(*classInfo, *methodEntry, visited);
                !inheritedFrom.empty())
            {
                if (inheritedFrom != classInfo->name)
                {
                    errorCollector_.overriddenInheritedMethod(
                        methodEntry->name,
                        classInfo->name,
                        inheritedFrom,
                        methodEntry->line,
                        methodEntry->column
                    );
                }
            }
        }
    }
}

void SemanticAnalyzer::checkCircularInheritance()
{
    for (const ClassEntry& entry :
         symbolTable_.allClasses() | utils::ranges::nonNull | utils::ranges::deref)
    {
        if (std::ranges::contains(entry.inherits, entry.name))
        {
            continue;
        }

        std::unordered_set<std::string_view> visited;
        if (hasCircularInheritance(entry.name, visited))
        {
            errorCollector_.circularInheritance(entry.name, entry.line, entry.column);
        }
    }
}

void SemanticAnalyzer::checkCircularClassDependencies()
{
    for (const ClassEntry& entry :
         symbolTable_.allClasses() | utils::ranges::nonNull | utils::ranges::deref)
    {
        for (const auto [_, memberSym] : entry.members)
        {
            if (memberSym != nullptr && memberSym->type == entry.name)
            {
                errorCollector_.selfMemberDependency(
                    entry.name, memberSym->name, memberSym->line, memberSym->column
                );
            }
        }

        std::unordered_set<std::string_view> visited;
        std::unordered_set<std::string_view> onPath;
        if (hasCircularClassDependency(entry.name, visited, onPath))
        {
            errorCollector_.circularClassDependency(entry.name, entry.line, entry.column);
        }
    }
}

void SemanticAnalyzer::checkUndefinedMemberMethodDeclarations()
{
    for (ClassEntry* cls : symbolTable_.allClasses() | utils::ranges::nonNull)
    {
        const auto hasDefinitionFor = [&](std::string_view methodName,
                                          const FunctionEntry& declaredMethod) -> bool {
            std::vector<const FunctionEntry*> candidates;
            const std::string_view qualified =
                interner_.intern(utils::str::qualifiedName(cls->name, methodName));
            symbolTable_.collectFunctionsByName(qualified, candidates);
            return std::ranges::any_of(candidates, [&](const FunctionEntry* candidate) -> bool {
                return candidate != nullptr && functionSignaturesMatch(*candidate, declaredMethod);
            });
        };

        for (const auto [methodName, declaredMethod] : cls->methods)
        {
            if (declaredMethod == nullptr)
            {
                continue;
            }

            if (!hasDefinitionFor(methodName, *declaredMethod))
            {
                errorCollector_.undefinedMethodDeclaration(
                    methodName, cls->name, declaredMethod->line, declaredMethod->column
                );
            }
        }

        for (const FunctionEntry* declaredMethod : cls->overloadedMethods)
        {
            if (declaredMethod == nullptr)
            {
                continue;
            }
            if (!hasDefinitionFor(declaredMethod->name, *declaredMethod))
            {
                errorCollector_.undefinedMethodDeclaration(
                    declaredMethod->name, cls->name, declaredMethod->line, declaredMethod->column
                );
            }
        }
    }
}

auto SemanticAnalyzer::hasCircularInheritance(
    std::string_view className, std::unordered_set<std::string_view>& visited
) const -> bool
{
    if (visited.contains(className))
    {
        return true;
    }
    visited.insert(className);

    const ClassEntry* entry = symbolTable_.lookupClass(className);
    if (entry == nullptr)
    {
        visited.erase(className);
        return false;
    }

    const bool circular =
        std::ranges::any_of(entry->inherits, [&](std::string_view parent) -> bool {
            return hasCircularInheritance(parent, visited);
        });
    visited.erase(className);
    return circular;
}

auto SemanticAnalyzer::hasInheritancePath(
    std::string_view startClass,
    std::string_view targetClass,
    std::unordered_set<std::string_view>& visited
) const -> bool
{
    if (startClass.empty() || targetClass.empty())
    {
        return false;
    }
    if (startClass == targetClass)
    {
        return true;
    }
    if (visited.contains(startClass))
    {
        return false;
    }
    visited.insert(startClass);

    const ClassEntry* entry = symbolTable_.lookupClass(startClass);
    if (entry == nullptr)
    {
        return false;
    }

    return std::ranges::any_of(entry->inherits, [&](std::string_view parent) -> bool {
        return hasInheritancePath(parent, targetClass, visited);
    });
}

auto SemanticAnalyzer::hasCircularClassDependency(
    std::string_view className,
    std::unordered_set<std::string_view>& visited,
    std::unordered_set<std::string_view>& onPath
) const -> bool
{
    if (onPath.contains(className))
    {
        return true;
    }
    if (visited.contains(className))
    {
        return false;
    }

    visited.insert(className);
    onPath.insert(className);

    const ClassEntry* entry = symbolTable_.lookupClass(className);
    if (entry == nullptr)
    {
        onPath.erase(className);
        return false;
    }

    for (const auto [_, memberSym] : entry->members)
    {
        if (memberSym == nullptr || memberSym->type.empty())
        {
            continue;
        }
        if (memberSym->type == className)
        {
            continue;
        }
        if (TypeChecker::isBuiltInType(memberSym->type))
        {
            continue;
        }
        if (symbolTable_.lookupClass(memberSym->type) == nullptr)
        {
            continue;
        }

        if (hasCircularClassDependency(memberSym->type, visited, onPath))
        {
            onPath.erase(className);
            return true;
        }
    }

    onPath.erase(className);
    return false;
}

auto SemanticAnalyzer::normalizeMemberCallExpr(
    ASTNode& node
) -> ASTNode&
{
    if (node.getType() != ASTNodeType::StatBlock || node.getChildren().size() < 2)
    {
        return node;
    }

    ASTNode* dotNode =
        utils::ranges::firstOrNull(ast::childrenOfType(node, ASTNodeType::Dot)).value_or(nullptr);
    const ASTNode* recvNode =
        utils::ranges::firstOrNull(ast::childrenOfType(node, ASTNodeType::Id)).value_or(nullptr);

    if (dotNode == nullptr || recvNode == nullptr)
    {
        return node;
    }
    const auto dotChildren = dotNode->getChildren();
    if (dotChildren.size() < 2)
    {
        return node;
    }

    const ASTNode* maybeMethod = dotChildren[0];
    const ASTNode* maybeCall = dotChildren[1];

    if (maybeMethod == nullptr || maybeMethod->getType() != ASTNodeType::Id)
    {
        return node;
    }
    if (maybeCall == nullptr || maybeCall->getType() != ASTNodeType::FCall)
    {
        return node;
    }

    return *dotNode;
}

auto SemanticAnalyzer::resolvePosition(
    const ASTNode* node, const ASTNode* fallback
) -> std::pair<size_t, size_t>
{
    const auto firstPos = [](const ASTNode* n) -> std::pair<size_t, size_t> {
        if (n == nullptr)
        {
            return {0, 0};
        }
        if (n->getLine() > 0)
        {
            return {n->getLine(), n->getColumn() > 0 ? n->getColumn() : 1};
        }
        for (const ASTNode* child : n->getChildren())
        {
            if (child != nullptr && child->getLine() > 0)
            {
                return {child->getLine(), child->getColumn() > 0 ? child->getColumn() : 1};
            }
        }
        return {0, 0};
    };

    if (const auto pos = firstPos(node); pos.first > 0)
    {
        return pos;
    }
    if (const auto pos = firstPos(fallback); pos.first > 0)
    {
        return pos;
    }
    return {1, 1};
}

auto SemanticAnalyzer::findChildData(
    const ASTNode& node, ASTNodeType type
) -> std::string_view
{
    for (const ASTNode* child : node.getChildren())
    {
        if (child != nullptr && child->getType() == type)
        {
            return child->getData();
        }
    }
    return {};
}

auto SemanticAnalyzer::extractInheritance(
    const ASTNode& node, Arena& arena
) -> std::span<const std::string_view>
{
    const ASTNode* inherList = node.findFirstChild(ASTNodeType::InherList);
    if (inherList == nullptr)
    {
        return {};
    }

    return arena.copyVec(
        utils::ranges::toVector(
            ast::childrenOfType(*inherList, ASTNodeType::Id) | ast::withNonEmptyData | ast::nodeData
        )
    );
}

auto SemanticAnalyzer::extractDimensions(
    const ASTNode* dimListNode, Arena& arena
) -> std::span<const int>
{
    if (dimListNode == nullptr)
    {
        return {};
    }

    return arena.copyVec(
        utils::ranges::toVector(ast::childrenOfType(*dimListNode, ASTNodeType::Dim) | ast::dimValue)
    );
}

auto SemanticAnalyzer::extractTypeName(
    const ASTNode& typeNode
) noexcept -> std::string_view
{
    const std::string_view data = typeNode.getData();
    return data.empty() ? "unknown" : data;
}

auto SemanticAnalyzer::isTypeNode(
    const ASTNode& node
) noexcept -> bool
{
    return node.getType() == ASTNodeType::Type;
}

auto SemanticAnalyzer::isValueTypeNode(
    const ASTNode& node
) noexcept -> bool
{
    return isTypeNode(node) && node.getTypeKind() != BuiltinTypeKind::Void;
}
