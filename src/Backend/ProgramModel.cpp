#include "tesselate/Backend/ProgramModel.hpp"

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Frontend/SourceMap.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tesselate
{

namespace
{

[[nodiscard]] auto children(
    const ASTNode& node
) -> std::span<ASTNode* const>
{
    return node.getChildren();
}

[[nodiscard]] auto child(
    const ASTNode& node, ASTNodeType type
) -> ASTNode*
{
    return node.findFirstChild(type);
}

[[nodiscard]] auto signatureKey(
    const Function& function
) -> std::string
{
    std::string key = std::string(function.name) + "(";
    for (size_t i = 0; i < function.parameters.size(); ++i)
    {
        key += (i == 0 ? "" : ",") + function.parameters[i].second.token();
    }
    return key + ")";
}

} // namespace

ProgramModel::ProgramModel(
    const ASTNode& program
)
{
    collectClasses(program);
    collectFunctions(program);
}

auto ProgramModel::namedType(
    std::string_view name
) -> Type
{
    if (name == "int")
    {
        return {.kind = Type::Kind::Int, .name = {}, .dimensions = {}};
    }
    if (name == "float")
    {
        return {.kind = Type::Kind::Float, .name = {}, .dimensions = {}};
    }
    if (name == "void" || name.empty())
    {
        return {.kind = Type::Kind::Void, .name = {}, .dimensions = {}};
    }
    return {.kind = Type::Kind::Class, .name = name, .dimensions = {}};
}

auto ProgramModel::parseType(
    const ASTNode* typeNode, const ASTNode* dimensions
) -> Type
{
    Type type = namedType(typeNode != nullptr ? typeNode->getData() : "void");
    if (dimensions != nullptr)
    {
        for (const ASTNode* dimension : children(*dimensions))
        {
            int64_t size = unsizedDimension;
            const std::string_view text = dimension->getData();
            if (!text.empty())
            {
                std::from_chars(text.data(), text.data() + text.size(), size);
            }
            type.dimensions.push_back(size);
        }
    }
    return type;
}

auto ProgramModel::classNamed(
    std::string_view name
) const -> const Class&
{
    return classes_.at(name);
}

auto ProgramModel::classOrder() const -> const std::vector<std::string_view>&
{
    return classOrder_;
}

auto ProgramModel::functions() const -> const std::vector<Function>&
{
    return functions_;
}

auto ProgramModel::function(
    std::string_view symbol
) const -> const Function*
{
    const auto found = functionsBySymbol_.find(symbol);
    return found == functionsBySymbol_.end() ? nullptr : found->second;
}

auto ProgramModel::methodKeys() const -> std::set<std::string, std::less<>>
{
    std::set<std::string, std::less<>> keys;
    for (const Function& function : functions_)
    {
        if (!function.owner.empty())
        {
            keys.insert(function.key);
        }
    }
    return keys;
}

auto ProgramModel::resolveMethod(
    const Class& info, std::string_view key
) const -> const Function*
{
    for (const Function* method : info.methods)
    {
        if (method->key == key)
        {
            return method;
        }
    }
    for (const std::string_view base : info.bases)
    {
        if (const auto found = classes_.find(base); found != classes_.end())
        {
            if (const Function* method = resolveMethod(found->second, key))
            {
                return method;
            }
        }
    }
    return nullptr;
}

auto ProgramModel::field(
    const Class& info, std::string_view key
) -> const Field*
{
    const auto found = std::ranges::find(info.layout, key, &Field::key);
    return found == info.layout.end() ? nullptr : &*found;
}

void ProgramModel::collectClasses(
    const ASTNode& program
)
{
    for (const ASTNode* declaration : children(*children(program)[0]))
    {
        Class info;
        info.definition = declaration;
        info.name = child(*declaration, ASTNodeType::Id)->getData();
        if (const ASTNode* bases = child(*declaration, ASTNodeType::InherList))
        {
            for (const ASTNode* base : children(*bases))
            {
                info.bases.push_back(base->getData());
            }
        }
        for (const ASTNode* member : children(*child(*declaration, ASTNodeType::MembList)))
        {
            const ASTNode* variable = child(*member, ASTNodeType::VarDecl);
            if (variable == nullptr)
            {
                continue;
            }
            const std::string_view name = child(*variable, ASTNodeType::Id)->getData();
            info.ownFields.push_back(
                Field{
                    .key = std::string(info.name) + "." + std::string(name),
                    .name = name,
                    .type = parseType(
                        child(*variable, ASTNodeType::Type), child(*variable, ASTNodeType::DimList)
                    ),
                }
            );
        }
        classOrder_.push_back(info.name);
        classes_.emplace(info.name, std::move(info));
    }
    for (const std::string_view name : classOrder_)
    {
        computeLayout(classes_.at(name));
    }
}

void ProgramModel::computeLayout(
    Class& info
)
{
    if (!info.layout.empty() || !info.ancestors.empty())
    {
        return;
    }
    std::set<std::string, std::less<>> seen;
    for (const std::string_view baseName : info.bases)
    {
        const auto found = classes_.find(baseName);
        if (found == classes_.end())
        {
            continue;
        }
        Class& base = found->second;
        computeLayout(base);
        info.ancestors.insert(base.name);
        info.ancestors.insert(base.ancestors.begin(), base.ancestors.end());
        for (const Field& field : base.layout)
        {
            if (seen.insert(field.key).second)
            {
                info.layout.push_back(field);
            }
        }
    }
    for (const Field& field : info.ownFields)
    {
        info.layout.push_back(field);
    }
}

void ProgramModel::collectFunctions(
    const ASTNode& program
)
{
    for (const ASTNode* definition : children(*children(program)[1]))
    {
        Function function;
        function.result = parseType(child(*definition, ASTNodeType::Type), nullptr);
        const ASTNode* scope = child(*definition, ASTNodeType::ScopeSpec);
        if (!children(*scope).empty())
        {
            function.owner = children(*scope)[0]->getData();
        }
        function.name = children(*definition)[2]->getData();
        for (const ASTNode* parameter : children(*child(*definition, ASTNodeType::FParamList)))
        {
            function.parameters.emplace_back(
                child(*parameter, ASTNodeType::Id)->getData(),
                parseType(
                    child(*parameter, ASTNodeType::Type), child(*parameter, ASTNodeType::DimList)
                )
            );
        }
        function.definition = definition;
        function.body = child(*definition, ASTNodeType::StatBlock);
        function.imported = isImportedLine(definition->getLine());
        function.key = signatureKey(function);
        function.symbol = function.owner.empty() ? function.key
                                                 : std::string(function.owner) + "." + function.key;
        functions_.push_back(std::move(function));
    }
    for (Function& function : functions_)
    {
        functionsBySymbol_.emplace(function.symbol, &function);
        if (!function.owner.empty())
        {
            classes_.at(function.owner).methods.push_back(&function);
        }
    }
}

} // namespace tesselate
