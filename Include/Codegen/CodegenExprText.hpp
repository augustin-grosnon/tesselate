#ifndef COMPILER_CODEGEN_CODEGENEXPRTEXT_HPP_
#define COMPILER_CODEGEN_CODEGENEXPRTEXT_HPP_

#include "AST/ASTNode.hpp"
#include <cstddef>
#include <format>
#include <string>
#include <string_view>

namespace codegen::exprtext
{

    inline auto relOpToText(RelOpKind op) -> std::string_view
    {
        switch (op)
        {
            case RelOpKind::Eq:    return "==";
            case RelOpKind::NotEq: return "!=";
            case RelOpKind::Lt:    return "<";
            case RelOpKind::Gt:    return ">";
            case RelOpKind::Leq:   return "<=";
            case RelOpKind::Geq:   return ">=";
            default:               return "?";
        }
    }

    inline auto addOpToText(AddOpKind op) -> std::string_view
    {
        switch (op)
        {
            case AddOpKind::Plus:  return "+";
            case AddOpKind::Minus: return "-";
            case AddOpKind::Or:    return "or";
            default:               return "?";
        }
    }

    inline auto multOpToText(MultOpKind op) -> std::string_view
    {
        switch (op)
        {
            case MultOpKind::Mult: return "*";
            case MultOpKind::Div:  return "/";
            case MultOpKind::And:  return "and";
            default:               return "?";
        }
    }

    inline auto opInstrToText(std::string_view opInstr) -> std::string_view
    {
        if (opInstr == "add")
        {
            return "+";
        }
        if (opInstr == "sub")
        {
            return "-";
        }
        if (opInstr == "mul")
        {
            return "*";
        }
        if (opInstr == "div")
        {
            return "/";
        }
        if (opInstr == "ceq")
        {
            return "==";
        }
        if (opInstr == "cne")
        {
            return "!=";
        }
        if (opInstr == "clt")
        {
            return "<";
        }
        if (opInstr == "cgt")
        {
            return ">";
        }
        if (opInstr == "cle")
        {
            return "<=";
        }
        if (opInstr == "cge")
        {
            return ">=";
        }
        return "?";
    }

    inline auto describeExpr(ASTNode &node, size_t depth = 0) -> std::string
    {
        if (depth > 6)
        {
            return "...";
        }

        switch (node.getType())
        {
            case ASTNodeType::Id:
            case ASTNodeType::IntLit:
            case ASTNodeType::FloatLit:
                return std::string(node.getData());

            case ASTNodeType::DataMember:
            {
                const auto children = node.getChildren();
                if (children.size() >= 2 && children[0] != nullptr && children[1] != nullptr
                    && children[0]->getType() == ASTNodeType::Id && children[1]->getType() == ASTNodeType::IndexList)
                {
                    std::string out = std::string(children[0]->getData());
                    for (ASTNode *idxDim : children[1]->getChildren())
                    {
                        if (idxDim == nullptr || idxDim->getType() != ASTNodeType::Dim)
                        {
                            continue;
                        }
                        const auto dimChildren = idxDim->getChildren();
                        if (dimChildren.empty() || dimChildren[0] == nullptr)
                        {
                            continue;
                        }
                        out += std::format("[{}]", describeExpr(*dimChildren[0], depth + 1));
                    }
                    return out;
                }
                return "array element";
            }

            case ASTNodeType::Dot:
            {
                const auto children = node.getChildren();
                if (children.size() >= 2 && children[0] != nullptr && children[1] != nullptr)
                {
                    return std::format("{}.{}", describeExpr(*children[0], depth + 1), describeExpr(*children[1], depth + 1));
                }
                return "member access";
            }

            case ASTNodeType::FCall:
            {
                ASTNode *idNode = nullptr;
                ASTNode *dotNode = nullptr;
                ASTNode *argList = nullptr;

                for (ASTNode *child : node.getChildren())
                {
                    if (child == nullptr)
                    {
                        continue;
                    }
                    if (child->getType() == ASTNodeType::Id)
                    {
                        idNode = child;
                    }
                    else if (child->getType() == ASTNodeType::Dot)
                    {
                        dotNode = child;
                    }
                    else if (child->getType() == ASTNodeType::AParams)
                    {
                        argList = child;
                    }
                }

                std::string callee = "function";
                if (dotNode != nullptr)
                {
                    callee = describeExpr(*dotNode, depth + 1);
                }
                else if (idNode != nullptr)
                {
                    callee = std::string(idNode->getData());
                }

                std::string args;
                bool first = true;
                if (argList != nullptr)
                {
                    for (ASTNode *arg : argList->getChildren())
                    {
                        if (arg == nullptr)
                        {
                            continue;
                        }
                        if (!first)
                        {
                            args += ", ";
                        }
                        first = false;
                        args += describeExpr(*arg, depth + 1);
                    }
                }

                return std::format("{}({})", callee, args);
            }

            case ASTNodeType::AddOp:
            {
                const auto children = node.getChildren();
                if (children.size() >= 2 && children[0] != nullptr && children[1] != nullptr)
                {
                    return std::format("({} {} {})",
                                    describeExpr(*children[0], depth + 1),
                                    addOpToText(node.getAddOp()),
                                    describeExpr(*children[1], depth + 1));
                }
                return "sum";
            }

            case ASTNodeType::MultOp:
            {
                const auto children = node.getChildren();
                if (children.size() >= 2 && children[0] != nullptr && children[1] != nullptr)
                {
                    return std::format("({} {} {})",
                                    describeExpr(*children[0], depth + 1),
                                    multOpToText(node.getMultOp()),
                                    describeExpr(*children[1], depth + 1));
                }
                return "product";
            }

            case ASTNodeType::RelOp:
            {
                const auto children = node.getChildren();
                if (children.size() >= 2 && children[0] != nullptr && children[1] != nullptr)
                {
                    return std::format("({} {} {})",
                                    describeExpr(*children[0], depth + 1),
                                    relOpToText(node.getRelOp()),
                                    describeExpr(*children[1], depth + 1));
                }
                return "comparison";
            }

            case ASTNodeType::RelExpr:
            {
                const auto children = node.getChildren();
                if (children.size() == 3 && children[0] != nullptr && children[1] != nullptr && children[2] != nullptr)
                {
                    ASTNode *lhs = nullptr;
                    ASTNode *rhs = nullptr;
                    ASTNode *opNode = nullptr;

                    if (children[1]->getType() == ASTNodeType::RelOp)
                    {
                        lhs = children[0];
                        rhs = children[2];
                        opNode = children[1];
                    }
                    else if (children[2]->getType() == ASTNodeType::RelOp)
                    {
                        lhs = children[0];
                        rhs = children[1];
                        opNode = children[2];
                    }

                    if (lhs != nullptr && rhs != nullptr && opNode != nullptr)
                    {
                        return std::format("({} {} {})",
                                        describeExpr(*lhs, depth + 1),
                                        relOpToText(opNode->getRelOp()),
                                        describeExpr(*rhs, depth + 1));
                    }
                }
                return "condition";
            }

            case ASTNodeType::Not:
            {
                const auto children = node.getChildren();
                if (!children.empty() && children[0] != nullptr)
                {
                    return std::format("not {}", describeExpr(*children[0], depth + 1));
                }
                return "not";
            }

            case ASTNodeType::Sign:
            {
                const auto children = node.getChildren();
                if (!children.empty() && children[0] != nullptr)
                {
                    if (node.getSign() == SignKind::Minus)
                    {
                        return std::format("-{}", describeExpr(*children[0], depth + 1));
                    }
                    return describeExpr(*children[0], depth + 1);
                }
                return "value";
            }

            default:
                return std::string(node.getName());
        }
    }
} /* namespace codegen::exprtext */

#endif /* COMPILER_CODEGEN_CODEGENEXPRTEXT_HPP_ */
