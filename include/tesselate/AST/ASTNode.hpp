#ifndef TESSELATE_AST_ASTNODE_HPP
#define TESSELATE_AST_ASTNODE_HPP

#include "tesselate/AST/ASTVisitor.hpp"
#include "tesselate/Memory/Arena.hpp"
#include "tesselate/Utils/Enum/Enum.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>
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

static_assert(sizeof(ASTNodeType) == 1, "ASTNodeType must fit in 1 byte (uint8_t)");
static_assert(
    std::is_same_v<std::underlying_type_t<ASTNodeType>, uint8_t>,
    "ASTNodeType underlying type must be uint8_t"
);
static_assert(
    std::to_underlying(ASTNodeType::Prog) == 0,
    "ASTNodeType must start at 0 for NODE_TYPE_NAMES array indexing"
);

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
static_assert(
    ast_node_literals::NODE_TYPE_NAMES[std::to_underlying(ASTNodeType::Prog)] ==
        std::string_view{"Prog"},
    "NODE_TYPE_NAMES[Prog] entry mismatch"
);
static_assert(
    ast_node_literals::NODE_TYPE_NAMES[std::to_underlying(ASTNodeType::Unknown)] ==
        std::string_view{"Unknown"},
    "NODE_TYPE_NAMES[Unknown] entry mismatch"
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

enum class AddOpKind : uint8_t
{
    Plus,
    Minus,
    Unknown,
};
enum class MultOpKind : uint8_t
{
    Mult,
    Div,
    Unknown,
};
enum class LogicOpKind : uint8_t
{
    And,
    Or,
    Unknown,
};
enum class RelOpKind : uint8_t
{
    Eq,
    NotEq,
    Lt,
    Gt,
    Leq,
    Geq,
    Unknown,
};
enum class SignKind : uint8_t
{
    Plus,
    Minus,
    Unknown,
};
enum class BuiltinTypeKind : uint8_t
{
    Integer,
    Float,
    Void,
    UserDefined,
};
enum class VisibilityKind : uint8_t
{
    Public,
    Private,
    Unknown,
};

[[nodiscard]] constexpr auto addOpKindFromString(
    std::string_view sv
) noexcept -> AddOpKind
{
    if (sv == "+")
    {
        return AddOpKind::Plus;
    }
    if (sv == "-")
    {
        return AddOpKind::Minus;
    }
    return AddOpKind::Unknown;
}

[[nodiscard]] constexpr auto multOpKindFromString(
    std::string_view sv
) noexcept -> MultOpKind
{
    if (sv == "*")
    {
        return MultOpKind::Mult;
    }
    if (sv == "/")
    {
        return MultOpKind::Div;
    }
    return MultOpKind::Unknown;
}

[[nodiscard]] constexpr auto logicOpKindFromString(
    std::string_view sv
) noexcept -> LogicOpKind
{
    if (sv == "&&")
    {
        return LogicOpKind::And;
    }
    if (sv == "||")
    {
        return LogicOpKind::Or;
    }
    return LogicOpKind::Unknown;
}

[[nodiscard]] constexpr auto relOpKindFromString(
    std::string_view sv
) noexcept -> RelOpKind
{
    if (sv == "==")
    {
        return RelOpKind::Eq;
    }
    if (sv == "!=")
    {
        return RelOpKind::NotEq;
    }
    if (sv == "<")
    {
        return RelOpKind::Lt;
    }
    if (sv == ">")
    {
        return RelOpKind::Gt;
    }
    if (sv == "<=")
    {
        return RelOpKind::Leq;
    }
    if (sv == ">=")
    {
        return RelOpKind::Geq;
    }
    return RelOpKind::Unknown;
}

[[nodiscard]] constexpr auto signKindFromString(
    std::string_view sv
) noexcept -> SignKind
{
    if (sv == "+")
    {
        return SignKind::Plus;
    }
    if (sv == "-")
    {
        return SignKind::Minus;
    }
    return SignKind::Unknown;
}

[[nodiscard]] constexpr auto builtinTypeKindFromString(
    std::string_view sv
) noexcept -> BuiltinTypeKind
{
    if (sv == "int")
    {
        return BuiltinTypeKind::Integer;
    }
    if (sv == "float")
    {
        return BuiltinTypeKind::Float;
    }
    if (sv == "void")
    {
        return BuiltinTypeKind::Void;
    }
    return BuiltinTypeKind::UserDefined;
}

[[nodiscard]] constexpr auto visibilityKindFromString(
    std::string_view sv
) noexcept -> VisibilityKind
{
    if (sv == "public")
    {
        return VisibilityKind::Public;
    }
    if (sv == "private")
    {
        return VisibilityKind::Private;
    }
    return VisibilityKind::Unknown;
}

[[nodiscard]] constexpr auto enumName(
    AddOpKind op
) noexcept -> std::string_view
{
    switch (op)
    {
    case AddOpKind::Plus:
        return "+";
    case AddOpKind::Minus:
        return "-";
    case AddOpKind::Unknown:
        return "";
    }
    return "";
}

[[nodiscard]] constexpr auto enumName(
    MultOpKind op
) noexcept -> std::string_view
{
    switch (op)
    {
    case MultOpKind::Mult:
        return "*";
    case MultOpKind::Div:
        return "/";
    case MultOpKind::Unknown:
        return "";
    }
    return "";
}

[[nodiscard]] constexpr auto enumName(
    LogicOpKind op
) noexcept -> std::string_view
{
    switch (op)
    {
    case LogicOpKind::And:
        return "&&";
    case LogicOpKind::Or:
        return "||";
    case LogicOpKind::Unknown:
        return "";
    }
    return "";
}

[[nodiscard]] constexpr auto enumName(
    RelOpKind op
) noexcept -> std::string_view
{
    switch (op)
    {
    case RelOpKind::Eq:
        return "==";
    case RelOpKind::NotEq:
        return "!=";
    case RelOpKind::Lt:
        return "<";
    case RelOpKind::Gt:
        return ">";
    case RelOpKind::Leq:
        return "<=";
    case RelOpKind::Geq:
        return ">=";
    case RelOpKind::Unknown:
        return "";
    }
    return "";
}

[[nodiscard]] constexpr auto enumName(
    SignKind sign
) noexcept -> std::string_view
{
    switch (sign)
    {
    case SignKind::Plus:
        return "+";
    case SignKind::Minus:
        return "-";
    case SignKind::Unknown:
        return "";
    }
    return "";
}

[[nodiscard]] constexpr auto enumName(
    BuiltinTypeKind typeKind
) noexcept -> std::string_view
{
    switch (typeKind)
    {
    case BuiltinTypeKind::Integer:
        return "int";
    case BuiltinTypeKind::Float:
        return "float";
    case BuiltinTypeKind::Void:
        return "void";
    case BuiltinTypeKind::UserDefined:
        return "userDefined";
    }
    return "userDefined";
}

[[nodiscard]] constexpr auto enumName(
    VisibilityKind vis
) noexcept -> std::string_view
{
    switch (vis)
    {
    case VisibilityKind::Public:
        return "public";
    case VisibilityKind::Private:
        return "private";
    case VisibilityKind::Unknown:
        return "";
    }
    return "";
}

class ASTNode
{
public:

    ASTNode(ASTNodeType type, Arena& arena);
    virtual ~ASTNode() = default;
    ASTNode(const ASTNode&) = delete;
    auto operator=(const ASTNode&) -> ASTNode& = delete;
    ASTNode(ASTNode&&) = delete;
    auto operator=(ASTNode&&) -> ASTNode& = delete;

    [[nodiscard]] auto getType() const -> ASTNodeType
    {
        return type_;
    }
    [[nodiscard]] auto getChildren() const noexcept -> std::span<ASTNode* const>
    {
        return children_;
    }
    [[nodiscard]] auto getChildren() noexcept -> std::pmr::vector<ASTNode*>&
    {
        return children_;
    }
    [[nodiscard]] auto getData() const -> std::string_view
    {
        return data_;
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

    [[nodiscard]] virtual auto getAddOp() const noexcept -> AddOpKind
    {
        return AddOpKind::Unknown;
    }
    [[nodiscard]] virtual auto getMultOp() const noexcept -> MultOpKind
    {
        return MultOpKind::Unknown;
    }
    [[nodiscard]] virtual auto getLogicOp() const noexcept -> LogicOpKind
    {
        return LogicOpKind::Unknown;
    }
    [[nodiscard]] virtual auto getRelOp() const noexcept -> RelOpKind
    {
        return RelOpKind::Unknown;
    }
    [[nodiscard]] virtual auto getSign() const noexcept -> SignKind
    {
        return SignKind::Unknown;
    }
    [[nodiscard]] virtual auto getTypeKind() const noexcept -> BuiltinTypeKind
    {
        return BuiltinTypeKind::UserDefined;
    }
    [[nodiscard]] virtual auto getVisibility() const noexcept -> VisibilityKind
    {
        return VisibilityKind::Unknown;
    }

    [[nodiscard]] virtual auto getName() const noexcept -> std::string_view = 0;

    auto addChild(ASTNode* child) -> ASTNode*;
    [[nodiscard]] auto findFirstChild(ASTNodeType type) const noexcept -> ASTNode*;

    template <typename... Args> auto addChildren(Args*... children) -> ASTNode*;

    virtual void setData(std::string_view data);

    auto setLocation(size_t line, size_t column) -> ASTNode*;

    virtual void accept(ASTVisitor& visitor) = 0;

protected:

    ASTNodeType type_;
    std::pmr::vector<ASTNode*> children_;
    std::string_view data_;
    Arena& arena_;
    size_t line_ = 0;
    size_t column_ = 0;
    size_t endLine_ = 0;
};

static_assert(std::is_abstract_v<ASTNode>, "ASTNode must be an abstract class");

template <typename... Args>
auto ASTNode::addChildren(
    Args*... children
) -> ASTNode*
{
    (addChild(children), ...);
    return this;
}

template <typename Derived, ASTNodeType NodeTypeValue> class ASTNodeBase : public ASTNode
{
    static_assert(
        NodeTypeValue != ASTNodeType::Unknown,
        "ASTNodeBase must not be instantiated with ASTNodeType::Unknown"
    );

    friend class Arena;
    friend Derived;

public:

    [[nodiscard]] auto getName() const noexcept -> std::string_view override
    {
        return utils::enums::name(NodeTypeValue);
    }

    void accept(
        ASTVisitor& visitor
    ) override
    {
        visitor.visit(static_cast<Derived&>(*this));
    }

private:

    explicit ASTNodeBase(
        Arena& arena
    )
        : ASTNode(NodeTypeValue, arena)
    {
    }
};

class ProgNode : public ASTNodeBase<ProgNode, ASTNodeType::Prog>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class ClassListNode : public ASTNodeBase<ClassListNode, ASTNodeType::ClassList>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class ClassDeclNode : public ASTNodeBase<ClassDeclNode, ASTNodeType::ClassDecl>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class FuncDefListNode : public ASTNodeBase<FuncDefListNode, ASTNodeType::FuncDefList>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class FuncDefNode : public ASTNodeBase<FuncDefNode, ASTNodeType::FuncDef>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class FuncDeclNode : public ASTNodeBase<FuncDeclNode, ASTNodeType::FuncDecl>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class ScopeSpecNode : public ASTNodeBase<ScopeSpecNode, ASTNodeType::ScopeSpec>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class FParamListNode : public ASTNodeBase<FParamListNode, ASTNodeType::FParamList>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class FParamNode : public ASTNodeBase<FParamNode, ASTNodeType::FParam>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class AParamsNode : public ASTNodeBase<AParamsNode, ASTNodeType::AParams>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class StatBlockNode : public ASTNodeBase<StatBlockNode, ASTNodeType::StatBlock>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class VarDeclNode : public ASTNodeBase<VarDeclNode, ASTNodeType::VarDecl>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class TypeNode : public ASTNodeBase<TypeNode, ASTNodeType::Type>
{
public:

    using ASTNodeBase::ASTNodeBase;

    void setData(
        std::string_view sv
    ) override
    {
        ASTNode::setData(sv);
        typeKind_ = builtinTypeKindFromString(sv);
    }

    [[nodiscard]] auto getTypeKind() const noexcept -> BuiltinTypeKind override
    {
        return typeKind_;
    }
    [[nodiscard]] auto isBuiltin() const noexcept -> bool
    {
        return typeKind_ != BuiltinTypeKind::UserDefined;
    }

private:

    BuiltinTypeKind typeKind_ = BuiltinTypeKind::UserDefined;
};

class IdNode : public ASTNodeBase<IdNode, ASTNodeType::Id>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class DimListNode : public ASTNodeBase<DimListNode, ASTNodeType::DimList>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class DimNode : public ASTNodeBase<DimNode, ASTNodeType::Dim>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class AssignStatNode : public ASTNodeBase<AssignStatNode, ASTNodeType::AssignStat>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class IfStatNode : public ASTNodeBase<IfStatNode, ASTNodeType::IfStat>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class WhileStatNode : public ASTNodeBase<WhileStatNode, ASTNodeType::WhileStat>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class GetStatNode : public ASTNodeBase<GetStatNode, ASTNodeType::GetStat>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class PutStatNode : public ASTNodeBase<PutStatNode, ASTNodeType::PutStat>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class ReturnStatNode : public ASTNodeBase<ReturnStatNode, ASTNodeType::ReturnStat>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class FCallNode : public ASTNodeBase<FCallNode, ASTNodeType::FCall>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class AddOpNode : public ASTNodeBase<AddOpNode, ASTNodeType::AddOp>
{
public:

    using ASTNodeBase::ASTNodeBase;

    void setData(
        std::string_view sv
    ) override
    {
        ASTNode::setData(sv);
        op_ = addOpKindFromString(sv);
    }

    [[nodiscard]] auto getOp() const noexcept -> AddOpKind
    {
        return op_;
    }
    [[nodiscard]] auto getAddOp() const noexcept -> AddOpKind override
    {
        return op_;
    }

private:

    AddOpKind op_ = AddOpKind::Unknown;
};

class MultOpNode : public ASTNodeBase<MultOpNode, ASTNodeType::MultOp>
{
public:

    using ASTNodeBase::ASTNodeBase;

    void setData(
        std::string_view sv
    ) override
    {
        ASTNode::setData(sv);
        op_ = multOpKindFromString(sv);
    }

    [[nodiscard]] auto getOp() const noexcept -> MultOpKind
    {
        return op_;
    }
    [[nodiscard]] auto getMultOp() const noexcept -> MultOpKind override
    {
        return op_;
    }

private:

    MultOpKind op_ = MultOpKind::Unknown;
};

class LogicOpNode : public ASTNodeBase<LogicOpNode, ASTNodeType::LogicOp>
{
public:

    using ASTNodeBase::ASTNodeBase;

    void setData(
        std::string_view sv
    ) override
    {
        ASTNode::setData(sv);
        op_ = logicOpKindFromString(sv);
    }

    [[nodiscard]] auto getLogicOp() const noexcept -> LogicOpKind override
    {
        return op_;
    }

private:

    LogicOpKind op_ = LogicOpKind::Unknown;
};

class RelOpNode : public ASTNodeBase<RelOpNode, ASTNodeType::RelOp>
{
public:

    using ASTNodeBase::ASTNodeBase;

    void setData(
        std::string_view sv
    ) override
    {
        ASTNode::setData(sv);
        op_ = relOpKindFromString(sv);
    }

    [[nodiscard]] auto getOp() const noexcept -> RelOpKind
    {
        return op_;
    }
    [[nodiscard]] auto getRelOp() const noexcept -> RelOpKind override
    {
        return op_;
    }

private:

    RelOpKind op_ = RelOpKind::Unknown;
};

class NotNode : public ASTNodeBase<NotNode, ASTNodeType::Not>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class SignNode : public ASTNodeBase<SignNode, ASTNodeType::Sign>
{
public:

    using ASTNodeBase::ASTNodeBase;

    void setData(
        std::string_view sv
    ) override
    {
        ASTNode::setData(sv);
        sign_ = signKindFromString(sv);
    }

    [[nodiscard]] auto getSign() const noexcept -> SignKind override
    {
        return sign_;
    }

private:

    SignKind sign_ = SignKind::Unknown;
};

class IntLitNode : public ASTNodeBase<IntLitNode, ASTNodeType::IntLit>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class FloatLitNode : public ASTNodeBase<FloatLitNode, ASTNodeType::FloatLit>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class IndexListNode : public ASTNodeBase<IndexListNode, ASTNodeType::IndexList>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class DotNode : public ASTNodeBase<DotNode, ASTNodeType::Dot>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class MembListNode : public ASTNodeBase<MembListNode, ASTNodeType::MembList>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class MembDeclNode : public ASTNodeBase<MembDeclNode, ASTNodeType::MembDecl>
{
public:

    using ASTNodeBase::ASTNodeBase;

    void setData(
        std::string_view sv
    ) override
    {
        ASTNode::setData(sv);
        visibility_ = visibilityKindFromString(sv);
    }

    [[nodiscard]] auto getVisibility() const noexcept -> VisibilityKind override
    {
        return visibility_;
    }

private:

    VisibilityKind visibility_ = VisibilityKind::Unknown;
};

class InherListNode : public ASTNodeBase<InherListNode, ASTNodeType::InherList>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

class DataMemberNode : public ASTNodeBase<DataMemberNode, ASTNodeType::DataMember>
{
public:

    using ASTNodeBase::ASTNodeBase;
};

#endif // TESSELATE_AST_ASTNODE_HPP
