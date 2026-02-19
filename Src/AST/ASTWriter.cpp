#include "ASTWriter.hpp"
#include <iomanip>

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
    if (root && output_.is_open())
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
    output_ << std::left << std::setw(14) << name;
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
        if (child)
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
    if (root && output_.is_open())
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
    for (char ch : text)
    {
        if (ch == '<' || ch == '>' || ch == '{' || ch == '}' || ch == '|' || ch == '"' || ch == '\\')
        {
            result += '\\';
        }
        result += ch;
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
        if (child)
        {
            int oldNodeId = nodeId_;
            child->accept(*this);
            writeEdge(parentId, oldNodeId);
        }
    }
}

void DotASTWriter::visit(ProgNode &node)
{
    int id = writeNode("Prog");
    visitChildren(node, id);
}

void DotASTWriter::visit(ClassListNode &node)
{
    int id = writeNode("ClassList");
    visitChildren(node, id);
}

void DotASTWriter::visit(ClassNode &node)
{
    int id = writeNode("Class", node.getData());
    visitChildren(node, id);
}

void DotASTWriter::visit(FuncDefListNode &node)
{
    int id = writeNode("FuncDefList");
    visitChildren(node, id);
}

void DotASTWriter::visit(FuncDefNode &node)
{
    int id = writeNode("FuncDef");
    visitChildren(node, id);
}

void DotASTWriter::visit(ParamListNode &node)
{
    int id = writeNode("ParamList");
    visitChildren(node, id);
}

void DotASTWriter::visit(StatBlockNode &node)
{
    int id = writeNode("StatBlock");
    visitChildren(node, id);
}

void DotASTWriter::visit(VarDeclNode &node)
{
    int id = writeNode("VarDecl");
    visitChildren(node, id);
}

void DotASTWriter::visit(TypeNode &node)
{
    int id = writeNode("Type", node.getData());
    visitChildren(node, id);
}

void DotASTWriter::visit(IdNode &node)
{
    int id = writeNode("Id", node.getData());
    visitChildren(node, id);
}

void DotASTWriter::visit(DimListNode &node)
{
    int id = writeNode("DimList");
    visitChildren(node, id);
}

void DotASTWriter::visit(DimNode &node)
{
    int id = writeNode("Dim", node.getData());
    visitChildren(node, id);
}

void DotASTWriter::visit(AssignStatNode &node)
{
    int id = writeNode("AssignStat");
    visitChildren(node, id);
}

void DotASTWriter::visit(IfStatNode &node)
{
    int id = writeNode("IfStat");
    visitChildren(node, id);
}

void DotASTWriter::visit(WhileStatNode &node)
{
    int id = writeNode("WhileStat");
    visitChildren(node, id);
}

void DotASTWriter::visit(ReadStatNode &node)
{
    int id = writeNode("ReadStat");
    visitChildren(node, id);
}

void DotASTWriter::visit(WriteStatNode &node)
{
    int id = writeNode("WriteStat");
    visitChildren(node, id);
}

void DotASTWriter::visit(ReturnStatNode &node)
{
    int id = writeNode("ReturnStat");
    visitChildren(node, id);
}

void DotASTWriter::visit(FuncCallNode &node)
{
    int id = writeNode("FuncCall");
    visitChildren(node, id);
}

void DotASTWriter::visit(AddOpNode &node)
{
    int id = writeNode("AddOp", node.getData());
    visitChildren(node, id);
}

void DotASTWriter::visit(MultOpNode &node)
{
    int id = writeNode("MultOp", node.getData());
    visitChildren(node, id);
}

void DotASTWriter::visit(RelOpNode &node)
{
    int id = writeNode("RelOp", node.getData());
    visitChildren(node, id);
}

void DotASTWriter::visit(NotOpNode &node)
{
    int id = writeNode("NotOp");
    visitChildren(node, id);
}

void DotASTWriter::visit(IntLitNode &node)
{
    int id = writeNode("IntLit", node.getData());
    visitChildren(node, id);
}

void DotASTWriter::visit(FloatLitNode &node)
{
    int id = writeNode("FloatLit", node.getData());
    visitChildren(node, id);
}

void DotASTWriter::visit(StringLitNode &node)
{
    int id = writeNode("StringLit", node.getData());
    visitChildren(node, id);
}

void DotASTWriter::visit(IndexListNode &node)
{
    int id = writeNode("IndexList");
    visitChildren(node, id);
}

void DotASTWriter::visit(DotOpNode &node)
{
    int id = writeNode("DotOp");
    visitChildren(node, id);
}

void DotASTWriter::visit(DataMemberNode &node)
{
    int id = writeNode("DataMember", node.getData());
    visitChildren(node, id);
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
    if (root && output_.is_open())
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
    for (char ch : str)
    {
        switch (ch)
        {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (static_cast<unsigned char>(ch) < 0x20)
                {
                    char buf[7];
                    snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(ch));
                    result += buf;
                }
                else
                {
                    result += ch;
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
    output_ << "\"type\": \"" << name << "\"";

    if (!data.empty())
    {
        output_ << ",\n";
        writeIndent();
        output_ << "\"data\": \"" << escapeJsonString(data) << "\"";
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
            if (child)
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
    writeNodeStart("Prog");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ClassListNode &node)
{
    writeNodeStart("ClassList");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ClassNode &node)
{
    writeNodeStart("Class", node.getData());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FuncDefListNode &node)
{
    writeNodeStart("FuncDefList");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FuncDefNode &node)
{
    writeNodeStart("FuncDef");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ParamListNode &node)
{
    writeNodeStart("ParamList");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(StatBlockNode &node)
{
    writeNodeStart("StatBlock");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(VarDeclNode &node)
{
    writeNodeStart("VarDecl");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(TypeNode &node)
{
    writeNodeStart("Type", node.getData());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(IdNode &node)
{
    writeNodeStart("Id", node.getData());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(DimListNode &node)
{
    writeNodeStart("DimList");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(DimNode &node)
{
    writeNodeStart("Dim", node.getData());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(AssignStatNode &node)
{
    writeNodeStart("AssignStat");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(IfStatNode &node)
{
    writeNodeStart("IfStat");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(WhileStatNode &node)
{
    writeNodeStart("WhileStat");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ReadStatNode &node)
{
    writeNodeStart("ReadStat");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(WriteStatNode &node)
{
    writeNodeStart("WriteStat");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(ReturnStatNode &node)
{
    writeNodeStart("ReturnStat");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FuncCallNode &node)
{
    writeNodeStart("FuncCall");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(AddOpNode &node)
{
    writeNodeStart("AddOp", node.getData());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(MultOpNode &node)
{
    writeNodeStart("MultOp", node.getData());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(RelOpNode &node)
{
    writeNodeStart("RelOp", node.getData());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(NotOpNode &node)
{
    writeNodeStart("NotOp");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(IntLitNode &node)
{
    writeNodeStart("IntLit", node.getData());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(FloatLitNode &node)
{
    writeNodeStart("FloatLit", node.getData());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(StringLitNode &node)
{
    writeNodeStart("StringLit", node.getData());
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(IndexListNode &node)
{
    writeNodeStart("IndexList");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(DotOpNode &node)
{
    writeNodeStart("DotOp");
    visitChildren(node);
    writeNodeEnd();
}

void JsonASTWriter::visit(DataMemberNode &node)
{
    writeNodeStart("DataMember", node.getData());
    visitChildren(node);
    writeNodeEnd();
}
