#ifndef COMPILER_AST_ASTWRITER_HPP_
#define COMPILER_AST_ASTWRITER_HPP_

#include "ASTVisitor.hpp"
#include "ASTNode.hpp"
#include "Utils/IO/FileWriter.hpp"
#include <cstddef>
#include <filesystem>
#include <string_view>

// TODO: separate ASTWriter into the 3 separate files for each class

class TextASTWriter : public ASTVisitor
{
    public:
        explicit TextASTWriter(const std::filesystem::path &path);
        ~TextASTWriter() override = default;
        TextASTWriter(const TextASTWriter&) = delete;
        auto operator=(const TextASTWriter&) -> TextASTWriter & = delete;
        TextASTWriter(TextASTWriter&&) = delete;
        auto operator=(TextASTWriter&&) -> TextASTWriter & = delete;

        void write(ASTNode *root);

        void visit(ASTNode &node) override;

    private:
        FileWriter output_;
        int depth_;

        void writeIndent();
        void writeNode(std::string_view name, std::string_view data = {});
        void visitChildren(ASTNode &node);

        static constexpr int indentSize_ = 14;
};

class DotASTWriter : public ASTVisitor
{
    public:
        explicit DotASTWriter(const std::filesystem::path &path);
        ~DotASTWriter() override = default;
        DotASTWriter(const DotASTWriter&) = delete;
        auto operator=(const DotASTWriter&) -> DotASTWriter & = delete;
        DotASTWriter(DotASTWriter&&) = delete;
        auto operator=(DotASTWriter&&) -> DotASTWriter & = delete;

        void write(ASTNode *root);

        void visit(ASTNode &node) override;

    private:
        FileWriter output_;
        int nodeId_;

        void writeHeader();
        void writeFooter();
        [[nodiscard]] auto writeNode(std::string_view name, std::string_view data = {}) -> int;
        void writeEdge(int parent, int child);
        void writeEmptyList(int parent);
        void visitChildren(ASTNode &node, int parentId);
        void appendEscaped(std::string_view text);

        static constexpr std::string_view escapedChars_ = "<>{}|\"\\";
};

class JsonASTWriter : public ASTVisitor
{
    public:
        explicit JsonASTWriter(const std::filesystem::path &path);
        ~JsonASTWriter() override = default;
        JsonASTWriter(const JsonASTWriter&) = delete;
        auto operator=(const JsonASTWriter&) -> JsonASTWriter & = delete;
        JsonASTWriter(JsonASTWriter&&) = delete;
        auto operator=(JsonASTWriter&&) -> JsonASTWriter & = delete;

        void write(ASTNode *root);

        void visit(ASTNode &node) override;

    private:
        FileWriter output_;
        int depth_;
        [[maybe_unused]] bool isFirstChild_;

        void writeIndent();
        void writeNodeStart(std::string_view name, std::string_view data = {});
        void writeNodeStart(std::string_view name, std::string_view data, size_t line, size_t column);
        void writeNodeEnd();
        void visitChildren(ASTNode &node);
        void appendJsonEscaped(std::string_view str);
};

#endif /* COMPILER_AST_ASTWRITER_HPP_ */
