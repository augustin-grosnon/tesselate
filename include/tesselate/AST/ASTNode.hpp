#ifndef TESSELATE_AST_ASTNODE_HPP
#define TESSELATE_AST_ASTNODE_HPP

#include "tesselate/Memory/Arena.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

enum class ASTNodeType : uint8_t
{
    Prog,
    ClassList,
    ClassDecl,
    FuncDefList,
    FuncDef,
    FuncDecl,
    ScopeSpec,
    FParamList,
    FParam,
    AParams,
    StatBlock,
    VarDecl,
    Type,
    Id,
    DimList,
    Dim,
    AssignStat,
    IfStat,
    WhileStat,
    GetStat,
    PutStat,
    ReturnStat,
    FCall,
    AddOp,
    MultOp,
    LogicOp,
    RelOp,
    Not,
    Sign,
    IntLit,
    FloatLit,
    IndexList,
    Dot,
    MembList,
    MembDecl,
    InherList,
    DataMember,

    Unknown,
};

namespace ast_node_literals
{

using std::literals::string_view_literals::operator""sv;

inline constexpr auto NODE_TYPE_NAMES = std::array{
    "Prog"sv,       "ClassList"sv,  "ClassDecl"sv, "FuncDefList"sv, "FuncDef"sv,    "FuncDecl"sv,
    "ScopeSpec"sv,  "FParamList"sv, "FParam"sv,    "AParams"sv,     "StatBlock"sv,  "VarDecl"sv,
    "Type"sv,       "Id"sv,         "DimList"sv,   "Dim"sv,         "AssignStat"sv, "IfStat"sv,
    "WhileStat"sv,  "GetStat"sv,    "PutStat"sv,   "ReturnStat"sv,  "FCall"sv,      "AddOp"sv,
    "MultOp"sv,     "LogicOp"sv,    "RelOp"sv,     "Not"sv,         "Sign"sv,       "IntLit"sv,
    "FloatLit"sv,   "IndexList"sv,  "Dot"sv,       "MembList"sv,    "MembDecl"sv,   "InherList"sv,
    "DataMember"sv, "Unknown"sv,
};

} // namespace ast_node_literals

static_assert(
    ast_node_literals::NODE_TYPE_NAMES.size() ==
        static_cast<std::size_t>(std::to_underlying(ASTNodeType::Unknown)) + 1,
    "NODE_TYPE_NAMES size mismatch with ASTNodeType enum"
);
[[nodiscard]] constexpr auto enumName(
    ASTNodeType type
) noexcept -> std::string_view
{
    using std::literals::string_view_literals::operator""sv;
    const auto idx = static_cast<std::size_t>(std::to_underlying(type));
    return (idx < ast_node_literals::NODE_TYPE_NAMES.size())
               ? ast_node_literals::NODE_TYPE_NAMES[idx]
               : "unknown"sv;
}

enum class Operator : uint8_t
{
    Plus,
    Minus,
    Times,
    Divide,
    And,
    Or,
    Equal,
    NotEqual,
    Less,
    Greater,
    LessEqual,
    GreaterEqual,
    None,
};

[[nodiscard]] constexpr auto operatorFromString(
    std::string_view text
) noexcept -> Operator
{
    using std::literals::string_view_literals::operator""sv;
    constexpr auto spellings = std::array{
        "+"sv,
        "-"sv,
        "*"sv,
        "/"sv,
        "&&"sv,
        "||"sv,
        "=="sv,
        "!="sv,
        "<"sv,
        ">"sv,
        "<="sv,
        ">="sv,
    };
    const auto* found = std::ranges::find(spellings, text);
    return found == spellings.end()
               ? Operator::None
               : static_cast<Operator>(std::ranges::distance(spellings.begin(), found));
}

class ASTNode final
{
public:

    ASTNode(ASTNodeType type, Arena& arena);
    ~ASTNode() = default;
    ASTNode(const ASTNode&) = delete;
    auto operator=(const ASTNode&) -> ASTNode& = delete;
    ASTNode(ASTNode&&) = delete;
    auto operator=(ASTNode&&) -> ASTNode& = delete;

    [[nodiscard]] auto getType() const -> ASTNodeType
    {
        return type_;
    }
    [[nodiscard]] auto getName() const noexcept -> std::string_view
    {
        return enumName(type_);
    }
    [[nodiscard]] auto getChildren() const noexcept -> std::span<ASTNode* const>
    {
        return children_;
    }
    [[nodiscard]] auto getChildren() noexcept -> std::pmr::vector<ASTNode*>&
    {
        return children_;
    }
    [[nodiscard]] auto child(
        size_t index
    ) const noexcept -> ASTNode*
    {
        return index < children_.size() ? children_[index] : nullptr;
    }
    [[nodiscard]] auto getData() const -> std::string_view
    {
        return data_;
    }
    [[nodiscard]] auto getOperator() const noexcept -> Operator
    {
        return operatorFromString(data_);
    }
    [[nodiscard]] auto getLine() const -> size_t
    {
        return line_;
    }
    [[nodiscard]] auto getColumn() const -> size_t
    {
        return column_;
    }
    [[nodiscard]] auto getEndLine() const -> size_t
    {
        return endLine_;
    }

    void setEndLine(
        size_t line
    )
    {
        endLine_ = line;
    }
    void setData(
        std::string_view data
    )
    {
        data_ = data;
    }

    auto addChild(ASTNode* child) -> ASTNode*;
    [[nodiscard]] auto findFirstChild(ASTNodeType type) const noexcept -> ASTNode*;

    template <typename... Args> auto addChildren(Args*... children) -> ASTNode*;

    auto setLocation(size_t line, size_t column) -> ASTNode*;

private:

    ASTNodeType type_;
    std::pmr::vector<ASTNode*> children_;
    std::string_view data_;
    size_t line_ = 0;
    size_t column_ = 0;
    size_t endLine_ = 0;
};

template <typename... Args>
auto ASTNode::addChildren(
    Args*... children
) -> ASTNode*
{
    (addChild(children), ...);
    return this;
}

#endif // TESSELATE_AST_ASTNODE_HPP
