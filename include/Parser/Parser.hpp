#ifndef COMPILER_PARSER_PARSER_HPP_
#define COMPILER_PARSER_PARSER_HPP_

#include "AST/ASTNode.hpp"
#include "Lexer/Lexer.hpp"
#include "Lexer/Token.hpp"
#include "Memory/Arena.hpp"
#include "Utils/IO/FileWriter.hpp"
#include <concepts>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

struct ParseError
{
    size_t      line = 0;
    size_t      column = 0;
    size_t      length = 0;
    std::string message;
    std::string found;
    bool        endOfFile = false;
};

class Parser
{
    public:
        Parser(Lexer &lexer, Arena &arena, const std::filesystem::path &outBase, bool shouldLogDerivation = true, bool shouldLogErrors = true, std::vector<std::string> *errorList = nullptr);

        void parse();
        [[nodiscard]] auto getASTRoot() const -> ASTNode * { return astRoot_; }
        [[nodiscard]] auto parseErrors() const -> const std::vector<ParseError> & { return parseErrors_; }
        [[nodiscard]] auto getSourceComments() const -> const std::unordered_map<size_t, std::string> & { return lexer_.getSourceComments(); }

    private:
        Lexer lexer_;
        Arena &arena_;
        ASTNode *astRoot_;
        Token *previous_;
        Token *next_;
        FileWriter derivation_;
        FileWriter errors_;
        bool hasError_;
        bool shouldLogDerivation_;
        bool shouldLogErrors_;
        std::vector<std::string> *errorList_;
        std::vector<ParseError> parseErrors_;

        template<std::derived_from<ASTNode> NodeType>
        [[nodiscard]] auto makeNode() -> NodeType *;

        template<std::derived_from<ASTNode> NodeType, typename... Args>
        [[nodiscard]] auto make(Args*... children) -> NodeType *;

        template<std::derived_from<ASTNode> NodeType>
        [[nodiscard]] auto makeWithData(std::string_view data) -> NodeType *;

        template<std::derived_from<ASTNode> T>
        [[nodiscard]] auto setLocationFromToken(Token *token) -> T *;

        template<std::derived_from<ASTNode> NodeType>
        [[nodiscard]] static auto setLocationFromToken(NodeType *node, const Token *token) -> NodeType *;

        [[nodiscard]] auto lookahead() -> Token *;
        void skipErrors(const std::initializer_list<TokenType> &syncSet);
        void skipErrorsToFirstOrFollow(const std::initializer_list<TokenType> &firstSet, const std::initializer_list<TokenType> &followSet);
        auto match(TokenType type) -> bool;
        [[nodiscard]] auto matchOneOf(const std::initializer_list<TokenType> &types) -> bool;
        void writeDerivation(std::string_view production);
        void syntaxError(std::string_view message, bool usePrevious = false);

        [[nodiscard]] auto expect(TokenType type, std::string_view message, bool usePrevious = false) -> bool;
        [[nodiscard]] auto expectWithSkip(TokenType type, std::string_view message, const std::initializer_list<TokenType> &syncSet, bool usePrevious = false) -> bool;
        auto expectWithSkipToFirstOrFollow(TokenType type, std::string_view message, const std::initializer_list<TokenType> &firstSet, const std::initializer_list<TokenType> &followSet, bool usePrevious = false) -> bool;

        template<std::invocable Func>
        void parseList(TokenType triggerToken, std::string_view epsilonProduction, std::string_view recursiveProduction, Func elementParser);
        template<std::invocable Func>
        void parseListMultiToken(const std::initializer_list<TokenType> &triggerTokens, std::string_view epsilonProduction, std::string_view recursiveProduction, Func elementParser);
        void matchTerminal(const std::initializer_list<TokenType> &types, std::string_view production, std::string_view errorMessage);
        void matchTerminalWithDerivation(const std::initializer_list<std::tuple<TokenType, std::string_view>> &typesAndProductions, std::string_view errorMessage);
        void matchTerminalWithDerivationAndSkipToFirstOrFollow(const std::initializer_list<std::tuple<TokenType, std::string_view>> &typesAndProductions,std::string_view errorMessage, const std::initializer_list<TokenType> &firstSet, const std::initializer_list<TokenType> &followSet, bool usePrevious = false);
        [[nodiscard]] auto checkToken(TokenType type) -> bool;
        [[nodiscard]] auto checkOneOf(const std::initializer_list<TokenType> &types) -> bool;

        auto START()                                            -> ASTNode *;
        auto PROGRAM()                                          -> ASTNode *;
        auto CLASSDECL()                                        -> ASTNode *;
        auto FUNCDEF()                                          -> ASTNode *;
        auto FUNCHEAD()                                         -> ASTNode *;
        auto FUNCHEADTAIL(Token *scopeOrFuncToken)              -> ASTNode *;
        auto FUNCBODY()                                         -> ASTNode *;
        auto VARDECL()                                          -> ASTNode *;
        auto MEMBERDECL()                                       -> ASTNode *;
        auto MEMBERDECLTAIL(Token *typeToken)                   -> ASTNode *;
        auto TYPE()                                             -> ASTNode *;
        auto RETURNTYPE()                                       -> ASTNode *;
        auto ARRAYSIZE()                                        -> ASTNode *;
        auto ARRAYSIZEBODY()                                    -> ASTNode *;
        auto FPARAMS()                                          -> ASTNode *;
        auto FPARAMSTAIL()                                      -> ASTNode *;
        auto APARAMS()                                          -> ASTNode *;
        auto APARAMSTAIL()                                      -> ASTNode *;
        auto STATEMENT()                                        -> ASTNode *;
        auto IDSTATEMENT()                                      -> ASTNode *;
        auto IDSTATEMENTTAIL()                                  -> ASTNode *;
        auto IDSTATEMENTTAIL(ASTNode *idNode, ASTNode *indices) -> ASTNode *;
        auto CALLORSCHAIN()                                     -> ASTNode *;
        auto CHAINPART()                                        -> ASTNode *;
        auto STATBLOCK()                                        -> ASTNode *;
        auto EXPR()                                             -> ASTNode *;
        auto EXPRTAIL()                                         -> ASTNode *;
        auto RELEXPR()                                          -> ASTNode *;
        auto ARITHEXPR()                                        -> ASTNode *;
        auto TERM()                                             -> ASTNode *;
        auto parsePrecedenceExpr(int minPrec = 1)               -> ASTNode *;
        auto FACTOR()                                           -> ASTNode *;
        auto FACTORTAIL()                                       -> ASTNode *;
        auto VARIABLE()                                         -> ASTNode *;
        auto VARIABLETAIL()                                     -> ASTNode *;
        auto VARDOTID()                                         -> ASTNode *;
        auto VARDOTIDTAIL()                                     -> ASTNode *;
        auto IDNEST()                                           -> ASTNode *;
        auto INDICE()                                           -> ASTNode *;
        auto VISIBILITY()                                       -> ASTNode *;
        auto SIGN()                                             -> ASTNode *;
        auto ADDOP()                                            -> ASTNode *;
        auto MULTOP()                                           -> ASTNode *;
        auto RELOP()                                            -> ASTNode *;
        auto INHERITCLAUSE()                                    -> ASTNode *;
        auto LOCALVARS()                                        -> ASTNode *;
        auto CLASSDECLLIST()                                    -> ASTNode *;
        auto FUNCDEFLIST()                                      -> ASTNode *;
        auto MEMBERDECLLIST()                                   -> ASTNode *;
        auto INHERITLIST()                                      -> ASTNode *;
        auto VARDECLLIST()                                      -> ASTNode *;
        auto ARRAYSIZELIST()                                    -> ASTNode *;
        auto FPARAMSLIST()                                      -> ASTNode *;
        auto APARAMSLIST()                                      -> ASTNode *;
        auto STATEMENTLIST()                                    -> ASTNode *;
        auto STATBLOCKLIST()                                    -> ASTNode *;
        auto INDICELIST()                                       -> ASTNode *;
        auto CHAINEDCALLS(ASTNode *left)                        -> ASTNode *;
        auto DOTCHAIN(ASTNode *left)                            -> ASTNode *;
        auto ARITHEXPRTAIL()                                    -> ASTNode *;
        auto TERMTAIL()                                         -> ASTNode *;

        static const std::initializer_list<TokenType> FIRST_START;
        static const std::initializer_list<TokenType> FIRST_PROGRAM;
        static const std::initializer_list<TokenType> FIRST_CLASSDECL;
        static const std::initializer_list<TokenType> FIRST_CLASSDECLLIST;
        static const std::initializer_list<TokenType> FIRST_FUNCDEF;
        static const std::initializer_list<TokenType> FIRST_FUNCDEFLIST;
        static const std::initializer_list<TokenType> FIRST_FUNCHEAD;
        static const std::initializer_list<TokenType> FIRST_FUNCHEADTAIL;
        static const std::initializer_list<TokenType> FIRST_FUNCBODY;
        static const std::initializer_list<TokenType> FIRST_MEMBERDECL;
        static const std::initializer_list<TokenType> FIRST_MEMBERDECLLIST;
        static const std::initializer_list<TokenType> FIRST_MEMBERDECLTAIL;
        static const std::initializer_list<TokenType> FIRST_VARDECL;
        static const std::initializer_list<TokenType> FIRST_VARDECLLIST;
        static const std::initializer_list<TokenType> FIRST_TYPE;
        static const std::initializer_list<TokenType> FIRST_RETURNTYPE;
        static const std::initializer_list<TokenType> FIRST_ARRAYSIZE;
        static const std::initializer_list<TokenType> FIRST_ARRAYSIZEBODY;
        static const std::initializer_list<TokenType> FIRST_ARRAYSIZELIST;
        static const std::initializer_list<TokenType> FIRST_FPARAMS;
        static const std::initializer_list<TokenType> FIRST_FPARAMSLIST;
        static const std::initializer_list<TokenType> FIRST_FPARAMSTAIL;
        static const std::initializer_list<TokenType> FIRST_APARAMS;
        static const std::initializer_list<TokenType> FIRST_APARAMSLIST;
        static const std::initializer_list<TokenType> FIRST_APARAMSTAIL;
        static const std::initializer_list<TokenType> FIRST_STATEMENT;
        static const std::initializer_list<TokenType> FIRST_STATEMENTLIST;
        static const std::initializer_list<TokenType> FIRST_STATBLOCK;
        static const std::initializer_list<TokenType> FIRST_STATBLOCKLIST;
        static const std::initializer_list<TokenType> FIRST_IDSTATEMENT;
        static const std::initializer_list<TokenType> FIRST_IDSTATEMENTTAIL;
        static const std::initializer_list<TokenType> FIRST_CALLORSCHAIN;
        static const std::initializer_list<TokenType> FIRST_EXPR;
        static const std::initializer_list<TokenType> FIRST_EXPRTAIL;
        static const std::initializer_list<TokenType> FIRST_RELEXPR;
        static const std::initializer_list<TokenType> FIRST_ARITHEXPR;
        static const std::initializer_list<TokenType> FIRST_ARITHEXPRTAIL;
        static const std::initializer_list<TokenType> FIRST_TERM;
        static const std::initializer_list<TokenType> FIRST_TERMTAIL;
        static const std::initializer_list<TokenType> FIRST_FACTOR;
        static const std::initializer_list<TokenType> FIRST_FACTORTAIL;
        static const std::initializer_list<TokenType> FIRST_VARIABLE;
        static const std::initializer_list<TokenType> FIRST_VARIABLETAIL;
        static const std::initializer_list<TokenType> FIRST_VARDOTID;
        static const std::initializer_list<TokenType> FIRST_VARDOTIDTAIL;
        static const std::initializer_list<TokenType> FIRST_IDNEST;
        static const std::initializer_list<TokenType> FIRST_INDICE;
        static const std::initializer_list<TokenType> FIRST_INDICELIST;
        static const std::initializer_list<TokenType> FIRST_CHAINEDCALLS;
        static const std::initializer_list<TokenType> FIRST_DOTCHAIN;
        static const std::initializer_list<TokenType> FIRST_VISIBILITY;
        static const std::initializer_list<TokenType> FIRST_SIGN;
        static const std::initializer_list<TokenType> FIRST_ADDOP;
        static const std::initializer_list<TokenType> FIRST_MULTOP;
        static const std::initializer_list<TokenType> FIRST_RELOP;
        static const std::initializer_list<TokenType> FIRST_INHERITCLAUSE;
        static const std::initializer_list<TokenType> FIRST_INHERITLIST;
        static const std::initializer_list<TokenType> FIRST_LOCALVARS;

        static const std::initializer_list<TokenType> FOLLOW_PROGRAM;
        static const std::initializer_list<TokenType> FOLLOW_CLASSDECL;
        static const std::initializer_list<TokenType> FOLLOW_CLASSDECLLIST;
        static const std::initializer_list<TokenType> FOLLOW_FUNCDEF;
        static const std::initializer_list<TokenType> FOLLOW_FUNCDEFLIST;
        static const std::initializer_list<TokenType> FOLLOW_FUNCHEAD;
        static const std::initializer_list<TokenType> FOLLOW_FUNCHEADTAIL;
        static const std::initializer_list<TokenType> FOLLOW_FUNCBODY;
        static const std::initializer_list<TokenType> FOLLOW_MEMBERDECL;
        static const std::initializer_list<TokenType> FOLLOW_MEMBERDECLLIST;
        static const std::initializer_list<TokenType> FOLLOW_MEMBERDECLTAIL;
        static const std::initializer_list<TokenType> FOLLOW_VARDECL;
        static const std::initializer_list<TokenType> FOLLOW_VARDECLLIST;
        static const std::initializer_list<TokenType> FOLLOW_TYPE;
        static const std::initializer_list<TokenType> FOLLOW_RETURNTYPE;
        static const std::initializer_list<TokenType> FOLLOW_ARRAYSIZE;
        static const std::initializer_list<TokenType> FOLLOW_ARRAYSIZEBODY;
        static const std::initializer_list<TokenType> FOLLOW_ARRAYSIZELIST;
        static const std::initializer_list<TokenType> FOLLOW_FPARAMS;
        static const std::initializer_list<TokenType> FOLLOW_FPARAMSLIST;
        static const std::initializer_list<TokenType> FOLLOW_FPARAMSTAIL;
        static const std::initializer_list<TokenType> FOLLOW_APARAMS;
        static const std::initializer_list<TokenType> FOLLOW_APARAMSLIST;
        static const std::initializer_list<TokenType> FOLLOW_APARAMSTAIL;
        static const std::initializer_list<TokenType> FOLLOW_STATEMENT;
        static const std::initializer_list<TokenType> FOLLOW_STATEMENTLIST;
        static const std::initializer_list<TokenType> FOLLOW_STATBLOCK;
        static const std::initializer_list<TokenType> FOLLOW_STATBLOCKLIST;
        static const std::initializer_list<TokenType> FOLLOW_IDSTATEMENT;
        static const std::initializer_list<TokenType> FOLLOW_IDSTATEMENTTAIL;
        static const std::initializer_list<TokenType> FOLLOW_CALLORSCHAIN;
        static const std::initializer_list<TokenType> FOLLOW_EXPR;
        static const std::initializer_list<TokenType> FOLLOW_EXPRTAIL;
        static const std::initializer_list<TokenType> FOLLOW_RELEXPR;
        static const std::initializer_list<TokenType> FOLLOW_ARITHEXPR;
        static const std::initializer_list<TokenType> FOLLOW_ARITHEXPRTAIL;
        static const std::initializer_list<TokenType> FOLLOW_TERM;
        static const std::initializer_list<TokenType> FOLLOW_TERMTAIL;
        static const std::initializer_list<TokenType> FOLLOW_FACTOR;
        static const std::initializer_list<TokenType> FOLLOW_FACTORTAIL;
        static const std::initializer_list<TokenType> FOLLOW_VARIABLE;
        static const std::initializer_list<TokenType> FOLLOW_VARIABLETAIL;
        static const std::initializer_list<TokenType> FOLLOW_VARDOTID;
        static const std::initializer_list<TokenType> FOLLOW_VARDOTIDTAIL;
        static const std::initializer_list<TokenType> FOLLOW_IDNEST;
        static const std::initializer_list<TokenType> FOLLOW_INDICE;
        static const std::initializer_list<TokenType> FOLLOW_INDICELIST;
        static const std::initializer_list<TokenType> FOLLOW_CHAINEDCALLS;
        static const std::initializer_list<TokenType> FOLLOW_DOTCHAIN;
        static const std::initializer_list<TokenType> FOLLOW_VISIBILITY;
        static const std::initializer_list<TokenType> FOLLOW_SIGN;
        static const std::initializer_list<TokenType> FOLLOW_ADDOP;
        static const std::initializer_list<TokenType> FOLLOW_MULTOP;
        static const std::initializer_list<TokenType> FOLLOW_RELOP;
        static const std::initializer_list<TokenType> FOLLOW_INHERITCLAUSE;
        static const std::initializer_list<TokenType> FOLLOW_INHERITLIST;
        static const std::initializer_list<TokenType> FOLLOW_LOCALVARS;

        static void addChildrenFrom(ASTNode *target, ASTNode *source);
        static auto attachToContext(ASTNode *context, ASTNode *node) -> ASTNode *;
};

template<std::derived_from<ASTNode> NodeType>
auto Parser::makeNode() -> NodeType *
{
    return arena_.create<NodeType>(arena_);
}

template<std::derived_from<ASTNode> NodeType, typename... Args>
auto Parser::make(Args*... children) -> NodeType *
{
    auto *node = makeNode<NodeType>();
    node->addChildren(children...);
    return node;
}

template<std::derived_from<ASTNode> NodeType>
auto Parser::makeWithData(std::string_view data) -> NodeType *
{
    auto *node = makeNode<NodeType>();
    node->setData(data);
    return node;
}

template<std::derived_from<ASTNode> T>
auto Parser::setLocationFromToken(Token *token) -> T *
{
    if (token == nullptr) { return nullptr; }
    T *node = makeWithData<T>(token->lexeme);
    if (node == nullptr) { return nullptr; }
    node->setLocation(token->line, token->column);
    return node;
}

template<std::derived_from<ASTNode> NodeType>
auto Parser::setLocationFromToken(NodeType *node, const Token *token) -> NodeType *
{
    if (node && token)
    {
        node->setLocation(token->line, token->column);
    }
    return node;
}

#endif /* COMPILER_PARSER_PARSER_HPP */
