#ifndef TESSELATE_BACKEND_PROGRAMMODEL_HPP
#define TESSELATE_BACKEND_PROGRAMMODEL_HPP

#include "tesselate/AST/ASTNode.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tesselate
{

inline constexpr int64_t unsizedDimension = -1;

struct Type
{
    enum class Kind : uint8_t
    {
        Int,
        Float,
        Class,
        Void,
    };

    Kind kind = Kind::Void;
    std::string_view name;
    std::vector<int64_t> dimensions;

    [[nodiscard]] auto isArray() const -> bool
    {
        return !dimensions.empty();
    }

    [[nodiscard]] auto isObject() const -> bool
    {
        return kind == Kind::Class && !isArray();
    }

    [[nodiscard]] auto isScalar() const -> bool
    {
        return (kind == Kind::Int || kind == Kind::Float) && !isArray();
    }

    [[nodiscard]] auto element() const -> Type
    {
        return {.kind = kind, .name = name, .dimensions = {}};
    }

    [[nodiscard]] auto token() const -> std::string
    {
        std::string text;
        switch (kind)
        {
        case Kind::Int:
            text = "int";
            break;
        case Kind::Float:
            text = "float";
            break;
        case Kind::Class:
            text = std::string(name);
            break;
        case Kind::Void:
            text = "void";
            break;
        }
        for (size_t i = 0; i < dimensions.size(); ++i)
        {
            text += "[]";
        }
        return text;
    }
};

struct Field
{
    std::string key;
    std::string_view name;
    Type type;
};

struct Function
{
    std::string_view name;
    std::string_view owner;
    Type result;
    std::vector<std::pair<std::string_view, Type>> parameters;
    const ASTNode* definition = nullptr;
    ASTNode* body = nullptr;
    std::string key;
    std::string symbol;
    bool imported = false;
};

struct Class
{
    const ASTNode* definition = nullptr;
    std::string_view name;
    std::vector<std::string_view> bases;
    std::vector<Field> ownFields;
    std::vector<Field> layout;
    std::vector<Function*> methods;
    std::set<std::string_view> ancestors;
};

class ProgramModel
{
public:

    explicit ProgramModel(const ASTNode& program);
    ProgramModel(const ProgramModel&) = delete;
    auto operator=(const ProgramModel&) -> ProgramModel& = delete;
    ProgramModel(ProgramModel&&) = delete;
    auto operator=(ProgramModel&&) -> ProgramModel& = delete;
    ~ProgramModel() = default;

    [[nodiscard]] static auto namedType(std::string_view name) -> Type;
    [[nodiscard]] static auto parseType(const ASTNode* typeNode, const ASTNode* dimensions) -> Type;

    [[nodiscard]] auto classNamed(std::string_view name) const -> const Class&;
    [[nodiscard]] auto classOrder() const -> const std::vector<std::string_view>&;
    [[nodiscard]] auto functions() const -> const std::vector<Function>&;
    [[nodiscard]] auto function(std::string_view symbol) const -> const Function*;
    [[nodiscard]] auto methodKeys() const -> std::set<std::string, std::less<>>;
    [[nodiscard]] auto resolveMethod(const Class& info, std::string_view key) const
        -> const Function*;
    [[nodiscard]] static auto field(const Class& info, std::string_view key) -> const Field*;

private:

    std::map<std::string_view, Class, std::less<>> classes_;
    std::vector<std::string_view> classOrder_;
    std::vector<Function> functions_;
    std::unordered_map<std::string_view, const Function*> functionsBySymbol_;

    void collectClasses(const ASTNode& program);
    void computeLayout(Class& info);
    void collectFunctions(const ASTNode& program);
};

} // namespace tesselate

#endif // TESSELATE_BACKEND_PROGRAMMODEL_HPP
