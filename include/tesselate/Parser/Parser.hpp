#ifndef TESSELATE_PARSER_PARSER_HPP
#define TESSELATE_PARSER_PARSER_HPP

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Lexer/Lexer.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Memory/Arena.hpp"

#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct ParseError
{
    size_t line = 0;
    size_t column = 0;
    size_t length = 0;
    std::string message;
    std::string found;
    bool endOfFile = false;
};

struct Import
{
    std::string module;
    const Token* name = nullptr;
};

class Parser
{
public:

    Parser(Lexer& lexer, Arena& arena, std::vector<std::string>* errorList = nullptr);

    void parse();

    [[nodiscard]] auto getASTRoot() const -> ASTNode*
    {
        return astRoot_;
    }

    [[nodiscard]] auto parseErrors() const -> const std::vector<ParseError>&
    {
        return parseErrors_;
    }

    [[nodiscard]] auto lexicalErrors() const -> const std::vector<const Token*>&
    {
        return lexicalErrors_;
    }

    [[nodiscard]] auto imports() const -> const std::vector<Import>&
    {
        return imports_;
    }

    [[nodiscard]] auto hasMain() const -> bool
    {
        return hasMain_;
    }

    [[nodiscard]] auto getSourceComments() const -> const std::unordered_map<size_t, std::string>&
    {
        return lexer_.getSourceComments();
    }

private:

    struct TypeSpec
    {
        const Token* token = nullptr;
        std::string_view data;
        std::vector<const Token*> dimensions;
    };

    struct ParameterSpec
    {
        const Token* name = nullptr;
        TypeSpec type;
    };

    struct Function
    {
        ASTNode* declaration = nullptr;
        ASTNode* definition = nullptr;
    };

    Lexer& lexer_;
    Arena& arena_;
    ASTNode* astRoot_{nullptr};
    Token* current_{nullptr};
    Token* previous_{nullptr};
    const Token* lastErrorToken_{nullptr};
    size_t lexicalErrorsSeen_{0};
    std::vector<std::string>* errorList_;
    std::vector<ParseError> parseErrors_;
    std::vector<const Token*> lexicalErrors_;
    std::vector<Import> imports_;
    bool hasMain_{false};

    template <std::derived_from<ASTNode> NodeType> [[nodiscard]] auto makeNode() -> NodeType*;

    template <std::derived_from<ASTNode> NodeType>
    [[nodiscard]] auto makeAt(const Token* token) -> NodeType*;

    template <std::derived_from<ASTNode> NodeType>
    [[nodiscard]] auto makeLeaf(const Token* token) -> NodeType*;

    template <std::derived_from<ASTNode> NodeType>
    [[nodiscard]] auto makeLeaf(const Token* token, std::string_view data) -> NodeType*;

    [[nodiscard]] auto peek() -> Token*;
    auto advance() -> Token*;
    [[nodiscard]] auto check(TokenType type) -> bool;
    [[nodiscard]] auto checkOneOf(std::initializer_list<TokenType> types) -> bool;
    auto accept(TokenType type) -> Token*;
    auto expect(TokenType type, std::string_view message) -> Token*;
    void syntaxError(std::string_view message, const Token* token);
    void skipUntil(std::initializer_list<TokenType> stops);

    [[nodiscard]] auto program() -> ASTNode*;
    void importDeclaration();
    [[nodiscard]] auto classDeclaration(ASTNode* functions) -> ASTNode*;
    [[nodiscard]] auto inheritance() -> ASTNode*;
    [[nodiscard]] auto classMember(const Token* className, ASTNode* functions) -> ASTNode*;
    [[nodiscard]] auto function(const Token* className, const Token* name) -> Function;
    [[nodiscard]] auto parameterSpecs() -> std::vector<ParameterSpec>;
    [[nodiscard]] auto typeSpec() -> TypeSpec;
    [[nodiscard]] auto typeNode(const TypeSpec& spec) -> ASTNode*;
    [[nodiscard]] auto dimensionList(const TypeSpec& spec) -> ASTNode*;
    [[nodiscard]] auto parameterList(const std::vector<ParameterSpec>& specs) -> ASTNode*;
    [[nodiscard]] auto variable(const Token* name, const TypeSpec& spec) -> ASTNode*;
    [[nodiscard]] auto functionBody() -> ASTNode*;
    void localVariable(std::vector<ASTNode*>& locals, std::vector<ASTNode*>& statements);
    void recover();

    [[nodiscard]] auto errorMark() const -> size_t
    {
        return parseErrors_.size() + lexicalErrorsSeen_;
    }
    void ensureProgress(const Token* start);

    [[nodiscard]] auto block() -> ASTNode*;
    [[nodiscard]] auto statement() -> ASTNode*;
    [[nodiscard]] auto ifStatement() -> ASTNode*;
    [[nodiscard]] auto whileStatement() -> ASTNode*;
    [[nodiscard]] auto readStatement() -> ASTNode*;
    [[nodiscard]] auto printStatement() -> ASTNode*;
    [[nodiscard]] auto returnStatement() -> ASTNode*;
    [[nodiscard]] auto expressionStatement() -> ASTNode*;

    [[nodiscard]] auto expression(int minimumPrecedence = 1) -> ASTNode*;
    [[nodiscard]] auto unary() -> ASTNode*;
    [[nodiscard]] auto postfix() -> ASTNode*;
    [[nodiscard]] auto memberAccess() -> ASTNode*;
    [[nodiscard]] auto arguments() -> ASTNode*;
    [[nodiscard]] auto binary(const Token* op, ASTNode* left, ASTNode* right) -> ASTNode*;
};

template <std::derived_from<ASTNode> NodeType> auto Parser::makeNode() -> NodeType*
{
    return arena_.create<NodeType>(arena_);
}

template <std::derived_from<ASTNode> NodeType>
auto Parser::makeAt(
    const Token* token
) -> NodeType*
{
    auto* node = makeNode<NodeType>();
    node->setLocation(token->line, token->column);
    return node;
}

template <std::derived_from<ASTNode> NodeType>
auto Parser::makeLeaf(
    const Token* token
) -> NodeType*
{
    return makeLeaf<NodeType>(token, token->lexeme);
}

template <std::derived_from<ASTNode> NodeType>
auto Parser::makeLeaf(
    const Token* token, std::string_view data
) -> NodeType*
{
    auto* node = makeNode<NodeType>();
    node->setData(data);
    node->setLocation(token->line, token->column);
    return node;
}

#endif // TESSELATE_PARSER_PARSER_HPP
