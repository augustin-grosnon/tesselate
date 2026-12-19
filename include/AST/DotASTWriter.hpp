#ifndef COMPILER_AST_DOTASTWRITER_HPP_
#define COMPILER_AST_DOTASTWRITER_HPP_

#include "AST/ASTNode.hpp"
#include "AST/ASTVisitor.hpp"
#include "Utils/IO/FileWriter.hpp"
#include <filesystem>
#include <string_view>

class DotASTWriter : public ASTVisitor
{
    public:
        explicit DotASTWriter(const std::filesystem::path &path);
        ~DotASTWriter() override                              = default;
        DotASTWriter(const DotASTWriter&)                     = delete;
        auto operator=(const DotASTWriter&) -> DotASTWriter & = delete;
        DotASTWriter(DotASTWriter&&)                          = delete;
        auto operator=(DotASTWriter&&) -> DotASTWriter &      = delete;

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

#endif /* COMPILER_AST_DOTASTWRITER_HPP_ */
