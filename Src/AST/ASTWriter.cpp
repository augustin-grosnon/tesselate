#include "ASTWriter.hpp"
#include "ASTNode.hpp"
#include <cstdio>
#include <iomanip>
#include <ios>
#include <string>

TextASTWriter::TextASTWriter(const std::string &filename)
    : depth_(0)
{
    output_.open(filename);
}

TextASTWriter::~TextASTWriter()
{
    if (output_.is_open())
    {
        output_.close();
    }
}

void TextASTWriter::write(ASTNode *root)
{
    if ((root != nullptr) && output_.is_open())
    {
        root->accept(*this);
    }
}

void TextASTWriter::writeIndent()
{
    for (int i = 0; i < depth_; ++i)
    {
        output_ << "| ";
    }
}

void TextASTWriter::writeNode(const std::string &name, const std::string &data)
{
    writeIndent();
    output_ << std::left << std::setw(indentSize_) << name;
    if (!data.empty())
    {
        output_ << "| " << data;
    }
    output_ << '\n';
}

void TextASTWriter::visitChildren(ASTNode &node)
{
    ++depth_;
    for (auto *child : node.getChildren())
    {
        if (child != nullptr)
        {
            child->accept(*this);
        }
    }
    --depth_;
}

void TextASTWriter::visit(ProgNode &node)
{
    writeNode("Prog");
    visitChildren(node);
}

void TextASTWriter::visit(ClassListNode &node)
{
    writeNode("ClassList");
    visitChildren(node);
}

void TextASTWriter::visit(ClassNode &node)
{
    writeNode("Class", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(FuncDefListNode &node)
{
    writeNode("FuncDefList");
    visitChildren(node);
}

void TextASTWriter::visit(FuncDefNode &node)
{
    writeNode("FuncDef");
    visitChildren(node);
}

void TextASTWriter::visit(ParamListNode &node)
{
    writeNode("ParamList");
    visitChildren(node);
}

void TextASTWriter::visit(StatBlockNode &node)
{
    writeNode("StatBlock");
    visitChildren(node);
}

void TextASTWriter::visit(VarDeclNode &node)
{
    writeNode("VarDecl");
    visitChildren(node);
}

void TextASTWriter::visit(TypeNode &node)
{
    writeNode("Type", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(IdNode &node)
{
    writeNode("Id", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(DimListNode &node)
{
    writeNode("DimList");
    visitChildren(node);
}

void TextASTWriter::visit(DimNode &node)
{
    writeNode("Dim", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(AssignStatNode &node)
{
    writeNode("AssignStat");
    visitChildren(node);
}

void TextASTWriter::visit(IfStatNode &node)
{
    writeNode("IfStat");
    visitChildren(node);
}

void TextASTWriter::visit(WhileStatNode &node)
{
    writeNode("WhileStat");
    visitChildren(node);
}

void TextASTWriter::visit(ReadStatNode &node)
{
    writeNode("ReadStat");
    visitChildren(node);
}

void TextASTWriter::visit(WriteStatNode &node)
{
    writeNode("WriteStat");
    visitChildren(node);
}

void TextASTWriter::visit(ReturnStatNode &node)
{
    writeNode("ReturnStat");
    visitChildren(node);
}

void TextASTWriter::visit(FuncCallNode &node)
{
    writeNode("FuncCall");
    visitChildren(node);
}

void TextASTWriter::visit(AddOpNode &node)
{
    writeNode("AddOp", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(MultOpNode &node)
{
    writeNode("MultOp", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(RelOpNode &node)
{
    writeNode("RelOp", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(NotOpNode &node)
{
    writeNode("NotOp");
    visitChildren(node);
}

void TextASTWriter::visit(IntLitNode &node)
{
    writeNode("IntLit", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(FloatLitNode &node)
{
    writeNode("FloatLit", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(StringLitNode &node)
{
    writeNode("StringLit", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(IndexListNode &node)
{
    writeNode("IndexList");
    visitChildren(node);
}

void TextASTWriter::visit(DotOpNode &node)
{
    writeNode("DotOp");
    visitChildren(node);
}

void TextASTWriter::visit(DataMemberNode &node)
{
    writeNode("DataMember", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(MemberDeclListNode &node)
{
    writeNode("MemberDeclList");
    visitChildren(node);
}

void TextASTWriter::visit(LocalVarsNode &node)
{
    writeNode("LocalVars");
    visitChildren(node);
}

void TextASTWriter::visit(InheritListNode &node)
{
    writeNode("InheritList");
    visitChildren(node);
}

void TextASTWriter::visit(VisibilityNode &node)
{
    writeNode("Visibility", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(ArrayAccessNode &node)
{
    writeNode("ArrayAccess");
    visitChildren(node);
}

void TextASTWriter::visit(ScopeResolutionNode &node)
{
    writeNode("ScopeResolution", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(MemberFuncDeclNode &node)
{
    writeNode("MemberFuncDecl");
    visitChildren(node);
}

void TextASTWriter::visit(FreeFuncNode &node)
{
    writeNode("FreeFunc");
    visitChildren(node);
}

void TextASTWriter::visit(MemberFuncNode &node)
{
    writeNode("MemberFunc");
    visitChildren(node);
}

void TextASTWriter::visit(FuncHeadNode &node)
{
    writeNode("FuncHead");
    visitChildren(node);
}

void TextASTWriter::visit(FuncBodyNode &node)
{
    writeNode("FuncBody");
    visitChildren(node);
}

void TextASTWriter::visit(FuncParamNode &node)
{
    writeNode("FuncParam");
    visitChildren(node);
}

void TextASTWriter::visit(IntTypeNode &node)
{
    writeNode("IntType", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(FloatTypeNode &node)
{
    writeNode("FloatType", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(VoidTypeNode &node)
{
    writeNode("VoidType", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(ClassTypeNode &node)
{
    writeNode("ClassType", node.getData());
    visitChildren(node);
}

void TextASTWriter::visit(ArrayTypeNode &node)
{
    writeNode("ArrayType");
    visitChildren(node);
}

void TextASTWriter::visit(FuncSignatureNode &node)
{
    writeNode("FuncSignature");
    visitChildren(node);
}

void TextASTWriter::visit(MemberVarNode &node)
{
    writeNode("MemberVar");
    visitChildren(node);
}

void TextASTWriter::visit(LocalVarNode &node)
{
    writeNode("LocalVar");
    visitChildren(node);
}

DotASTWriter::DotASTWriter(const std::string &filename)
    : nodeId_(0)
{
    output_.open(filename);
}

DotASTWriter::~DotASTWriter()
{
    if (output_.is_open())
    {
        output_.close();
    }
}

void DotASTWriter::write(ASTNode *root)
{
    if ((root != nullptr) && output_.is_open())
    {
        writeHeader();
        root->accept(*this);
        writeFooter();
    }
}

void DotASTWriter::writeHeader()
{
    output_ << "digraph AST {\n";
    output_ << "node [shape=record];\n";
    output_ << " node [fontname=Sans];";
    output_ << "charset=\"UTF-8\" splines=true splines=spline rankdir =LR\n";
}

void DotASTWriter::writeFooter()
{
    output_ << "}\n";
}

std::string DotASTWriter::escapeLabel(const std::string &text)
{
    std::string result;
    result.reserve(text.length());
    for (char chr : text)
    {
        if (chr == '<' || chr == '>' || chr == '{' || chr == '}' || chr == '|' || chr == '"' || chr == '\\')
        {
            result += '\\';
        }
        result += chr;
    }
    return result;
}

int DotASTWriter::writeNode(const std::string &name, const std::string &data)
{
    int currentId = nodeId_++;
    output_ << currentId << "[label=\"" << escapeLabel(name);
    if (!data.empty())
    {
        output_ << " | " << escapeLabel(data);
    }
    output_ << "\"];\n";
    return currentId;
}

void DotASTWriter::writeEdge(int parent, int child)
{
    output_ << parent << "->" << child << ";\n";
}

void DotASTWriter::writeEmptyList(int parent)
{
    nodeId_++;
    output_ << "none" << parent << "[shape=point];\n";
    output_ << parent << "->none" << parent << ";\n";
}

void DotASTWriter::visitChildren(ASTNode &node, int parentId)
{
    const auto &children = node.getChildren();

    if (children.empty() && (node.getType() == ASTNodeType::DimList || node.getType() == ASTNodeType::ParamList || node.getType() == ASTNodeType::ClassList || node.getType() == ASTNodeType::FuncDefList))
    {
        writeEmptyList(parentId);
        return;
    }

    for (auto *child : children)
    {
        if (child != nullptr)
        {
            int oldNodeId = nodeId_;
            child->accept(*this);
            writeEdge(parentId, oldNodeId);
        }
    }
}

void DotASTWriter::visit(ProgNode &node)
{
    int identifier = writeNode("Prog");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(ClassListNode &node)
{
    int identifier = writeNode("ClassList");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(ClassNode &node)
{
    int identifier = writeNode("Class", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(FuncDefListNode &node)
{
    int identifier = writeNode("FuncDefList");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(FuncDefNode &node)
{
    int identifier = writeNode("FuncDef");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(ParamListNode &node)
{
    int identifier = writeNode("ParamList");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(StatBlockNode &node)
{
    int identifier = writeNode("StatBlock");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(VarDeclNode &node)
{
    int identifier = writeNode("VarDecl");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(TypeNode &node)
{
    int identifier = writeNode("Type", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(IdNode &node)
{
    int identifier = writeNode("Id", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(DimListNode &node)
{
    int identifier = writeNode("DimList");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(DimNode &node)
{
    int identifier = writeNode("Dim", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(AssignStatNode &node)
{
    int identifier = writeNode("AssignStat");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(IfStatNode &node)
{
    int identifier = writeNode("IfStat");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(WhileStatNode &node)
{
    int identifier = writeNode("WhileStat");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(ReadStatNode &node)
{
    int identifier = writeNode("ReadStat");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(WriteStatNode &node)
{
    int identifier = writeNode("WriteStat");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(ReturnStatNode &node)
{
    int identifier = writeNode("ReturnStat");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(FuncCallNode &node)
{
    int identifier = writeNode("FuncCall");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(AddOpNode &node)
{
    int identifier = writeNode("AddOp", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(MultOpNode &node)
{
    int identifier = writeNode("MultOp", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(RelOpNode &node)
{
    int identifier = writeNode("RelOp", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(NotOpNode &node)
{
    int identifier = writeNode("NotOp");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(IntLitNode &node)
{
    int identifier = writeNode("IntLit", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(FloatLitNode &node)
{
    int identifier = writeNode("FloatLit", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(StringLitNode &node)
{
    int identifier = writeNode("StringLit", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(IndexListNode &node)
{
    int identifier = writeNode("IndexList");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(DotOpNode &node)
{
    int identifier = writeNode("DotOp");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(DataMemberNode &node)
{
    int identifier = writeNode("DataMember", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(MemberDeclListNode &node)
{
    int identifier = writeNode("MemberDeclList");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(LocalVarsNode &node)
{
    int identifier = writeNode("LocalVars");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(InheritListNode &node)
{
    int identifier = writeNode("InheritList");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(VisibilityNode &node)
{
    int identifier = writeNode("Visibility", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(ArrayAccessNode &node)
{
    int identifier = writeNode("ArrayAccess");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(ScopeResolutionNode &node)
{
    int identifier = writeNode("ScopeResolution", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(MemberFuncDeclNode &node)
{
    int identifier = writeNode("MemberFuncDecl");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(FreeFuncNode &node)
{
    int identifier = writeNode("FreeFunc");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(MemberFuncNode &node)
{
    int identifier = writeNode("MemberFunc");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(FuncHeadNode &node)
{
    int identifier = writeNode("FuncHead");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(FuncBodyNode &node)
{
    int identifier = writeNode("FuncBody");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(FuncParamNode &node)
{
    int identifier = writeNode("FuncParam");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(IntTypeNode &node)
{
    int identifier = writeNode("IntType", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(FloatTypeNode &node)
{
    int identifier = writeNode("FloatType", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(VoidTypeNode &node)
{
    int identifier = writeNode("VoidType", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(ClassTypeNode &node)
{
    int identifier = writeNode("ClassType", node.getData());
    visitChildren(node, identifier);
}

void DotASTWriter::visit(ArrayTypeNode &node)
{
    int identifier = writeNode("ArrayType");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(FuncSignatureNode &node)
{
    int identifier = writeNode("FuncSignature");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(MemberVarNode &node)
{
    int identifier = writeNode("MemberVar");
    visitChildren(node, identifier);
}

void DotASTWriter::visit(LocalVarNode &node)
{
    int identifier = writeNode("LocalVar");
    visitChildren(node, identifier);
}

JsonASTWriter::JsonASTWriter(const std::string &filename)
    : depth_(0), isFirstChild_(true)
{
    output_.open(filename);
}

JsonASTWriter::~JsonASTWriter()
{
    if (output_.is_open())
    {
        output_.close();
    }
}

void JsonASTWriter::write(ASTNode *root)
{
    if ((root != nullptr) && output_.is_open())
    {
        root->accept(*this);
        output_ << '\n';
    }
}

void JsonASTWriter::writeIndent()
{
    for (int i = 0; i < depth_; ++i)
    {
        output_ << "  ";
    }
}

std::string JsonASTWriter::escapeJsonString(const std::string &str)
{
    std::string result;
    result.reserve(str.length());
    for (char chr : str)
    {
        switch (chr)
        {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (static_cast<unsigned char>(chr) < 0x20)
                {
                    char buf[7];
                    int _ = snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(chr));
                    result += buf;
                }
                else
                {
                    result += chr;
                }
                break;
        }
    }
    return result;
}

void JsonASTWriter::writeNodeStart(const std::string &name, const std::string &data)
{
    writeIndent();
    output_ << "{\n";
    ++depth_;

    writeIndent();
    output_ << R"("type": ")" << name << "\"";

    if (!data.empty())
    {
        output_ << ",\n";
        writeIndent();
        output_ << R"("data": ")" << escapeJsonString(data) << "\"";
    }
}

void JsonASTWriter::writeNodeStart(const std::string &name, const std::string &data, size_t line, size_t column)
{
    writeIndent();
    output_ << "{\n";
    ++depth_;

    writeIndent();
    output_ << R"("type": ")" << name << "\"";

    if (!data.empty())
    {
        output_ << ",\n";
        writeIndent();
        output_ << R"("data": ")" << escapeJsonString(data) << "\"";
    }

    if (line > 0)
    {
        output_ << ",\n";
        writeIndent();
        output_ << R"("line": )" << line;
    }

    if (column > 0)
    {
        output_ << ",\n";
        writeIndent();
        output_ << R"("column": )" << column;
    }
}

void JsonASTWriter::writeNodeEnd()
{
    output_ << "\n";
    --depth_;
    writeIndent();
    output_ << "}";
}

void JsonASTWriter::visitChildren(ASTNode &node)
{
    const auto &children = node.getChildren();

    if (!children.empty())
    {
        output_ << ",\n";
        writeIndent();
        output_ << "\"children\": [\n";
        ++depth_;

        bool first = true;
        for (auto *child : children)
        {
            if (child != nullptr)
            {
                if (!first)
                {
                    output_ << ",\n";
                }
                first = false;
                child->accept(*this);
            }
        }

        output_ << "\n";
        --depth_;
        writeIndent();
        output_ << "]";
    }
}

void JsonASTWriter::visit(ProgNode &node)
{
    writeNodeStart("Prog", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ClassListNode &node)
{
    writeNodeStart("ClassList", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ClassNode &node)
{
    writeNodeStart("Class", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FuncDefListNode &node)
{
    writeNodeStart("FuncDefList", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FuncDefNode &node)
{
    writeNodeStart("FuncDef", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ParamListNode &node)
{
    writeNodeStart("ParamList", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(StatBlockNode &node)
{
    writeNodeStart("StatBlock", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(VarDeclNode &node)
{
    writeNodeStart("VarDecl", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(TypeNode &node)
{
    writeNodeStart("Type", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(IdNode &node)
{
    writeNodeStart("Id", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(DimListNode &node)
{
    writeNodeStart("DimList", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(DimNode &node)
{
    writeNodeStart("Dim", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(AssignStatNode &node)
{
    writeNodeStart("AssignStat", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(IfStatNode &node)
{
    writeNodeStart("IfStat", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(WhileStatNode &node)
{
    writeNodeStart("WhileStat", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ReadStatNode &node)
{
    writeNodeStart("ReadStat", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(WriteStatNode &node)
{
    writeNodeStart("WriteStat", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ReturnStatNode &node)
{
    writeNodeStart("ReturnStat", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FuncCallNode &node)
{
    writeNodeStart("FuncCall", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(AddOpNode &node)
{
    writeNodeStart("AddOp", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(MultOpNode &node)
{
    writeNodeStart("MultOp", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(RelOpNode &node)
{
    writeNodeStart("RelOp", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(NotOpNode &node)
{
    writeNodeStart("NotOp", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(IntLitNode &node)
{
    writeNodeStart("IntLit", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FloatLitNode &node)
{
    writeNodeStart("FloatLit", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(StringLitNode &node)
{
    writeNodeStart("StringLit", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(IndexListNode &node)
{
    writeNodeStart("IndexList", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(DotOpNode &node)
{
    writeNodeStart("DotOp", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(DataMemberNode &node)
{
    writeNodeStart("DataMember", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(MemberDeclListNode &node)
{
    writeNodeStart("MemberDeclList", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(LocalVarsNode &node)
{
    writeNodeStart("LocalVars", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(InheritListNode &node)
{
    writeNodeStart("InheritList", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(VisibilityNode &node)
{
    writeNodeStart("Visibility", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ArrayAccessNode &node)
{
    writeNodeStart("ArrayAccess", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ScopeResolutionNode &node)
{
    writeNodeStart("ScopeResolution", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(MemberFuncDeclNode &node)
{
    writeNodeStart("MemberFuncDecl", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FreeFuncNode &node)
{
    writeNodeStart("FreeFunc", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(MemberFuncNode &node)
{
    writeNodeStart("MemberFunc", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FuncHeadNode &node)
{
    writeNodeStart("FuncHead", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FuncBodyNode &node)
{
    writeNodeStart("FuncBody", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FuncParamNode &node)
{
    writeNodeStart("FuncParam", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(IntTypeNode &node)
{
    writeNodeStart("IntType", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FloatTypeNode &node)
{
    writeNodeStart("FloatType", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(VoidTypeNode &node)
{
    writeNodeStart("VoidType", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ClassTypeNode &node)
{
    writeNodeStart("ClassType", node.getData(), node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ArrayTypeNode &node)
{
    writeNodeStart("ArrayType", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FuncSignatureNode &node)
{
    writeNodeStart("FuncSignature", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(MemberVarNode &node)
{
    writeNodeStart("MemberVar", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(LocalVarNode &node)
{
    writeNodeStart("LocalVar", "", node.getLine(), node.getColumn());
    visitChildren(node);
    writeNodeEnd();
}
