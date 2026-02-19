#ifndef COMPILER_PARSER_PARSER_HPP_
#define COMPILER_PARSER_PARSER_HPP_

#include <vector>
#include <string>
#include <fstream>
#include "Token.hpp"
#include <Lexer.hpp>
#include <memory>
#include <string_view>

class ASTNode;
class Arena;

class Parser
{
    public:
        Parser(Lexer &lexer, Arena &arena, const std::string &outBase, bool shouldLogDerivation = true, bool shouldLogErrors = true, std::shared_ptr<std::vector<std::string>> errorList = nullptr);

        void parse();
        ASTNode *getASTRoot() const { return astRoot_; }

    private:
        Lexer lexer_;
        Arena &arena_;
        ASTNode *astRoot_;
        Token *previous_;
        Token *next_;
        std::ofstream derivation_;
        std::ofstream errors_;
        bool hasError_;
        bool shouldLogDerivation_;
        bool shouldLogErrors_;
        std::shared_ptr<std::vector<std::string>> errorList_;

        template<typename NodeType>
        NodeType* makeNode();

        template<typename NodeType, typename... Args>
        NodeType* make(Args*... children);

        template<typename NodeType>
        NodeType* makeWithData(const std::string &data);

        template<typename NodeType>
        NodeType* makeWithData(std::string_view lexeme, size_t length);

        Token *lookahead();
        void skipErrors(const std::initializer_list<TokenType> &syncSet);
        void skipErrorsToFirstOrFollow(const std::initializer_list<TokenType> &firstSet, const std::initializer_list<TokenType> &followSet);
        bool match(TokenType type);
        bool matchOneOf(const std::initializer_list<TokenType> &types);
        void writeDerivation(const std::string &production);
        void syntaxError(const std::string &message, bool usePrevious = false);

        bool expect(TokenType type, const std::string &message, bool usePrevious = false);
        bool expectWithSkip(TokenType type, const std::string &message, const std::initializer_list<TokenType> &syncSet, bool usePrevious = false);
        bool expectWithSkipToFirstOrFollow(TokenType type, const std::string &message, const std::initializer_list<TokenType> &firstSet, const std::initializer_list<TokenType> &followSet, bool usePrevious = false);

        template<typename Func>
        void parseList(TokenType triggerToken, const std::string &epsilonProduction, const std::string &recursiveProduction, Func elementParser);
        template<typename Func>
        void parseListMultiToken(const std::initializer_list<TokenType> &triggerTokens, const std::string &epsilonProduction, const std::string &recursiveProduction, Func elementParser);
        void matchTerminal(const std::initializer_list<TokenType> &types, const std::string &production, const std::string &errorMessage);
        void matchTerminalWithDerivation(const std::initializer_list<std::tuple<TokenType, std::string>> &typesAndProductions, const std::string &errorMessage);
        void matchTerminalWithDerivationAndSkipToFirstOrFollow(const std::initializer_list<std::tuple<TokenType, std::string>> &typesAndProductions, const std::string &errorMessage, const std::initializer_list<TokenType> &firstSet, const std::initializer_list<TokenType> &followSet, bool usePrevious = false);
        bool checkToken(TokenType type);
        bool checkOneOf(const std::initializer_list<TokenType> &types);

        ASTNode *START();
        ASTNode *PROGRAM();
        ASTNode *CLASSDECL();
        ASTNode *FUNCDEF();
        ASTNode *FUNCHEAD();
        ASTNode *FUNCHEADTAIL();
        ASTNode *FUNCBODY();
        ASTNode *VARDECL();
        ASTNode *MEMBERDECL();
        ASTNode *MEMBERDECLTAIL(Token *typeToken);
        ASTNode *TYPE();
        ASTNode *RETURNTYPE();
        ASTNode *ARRAYSIZE();
        ASTNode *ARRAYSIZEBODY();
        ASTNode *FPARAMS();
        ASTNode *FPARAMSTAIL();
        ASTNode *APARAMS();
        ASTNode *APARAMSTAIL();
        ASTNode *STATEMENT();
        ASTNode *IDSTATEMENT();
        ASTNode *IDSTATEMENTTAIL();
        ASTNode *CALLORSCHAIN();
        ASTNode *CHAINPART();
        ASTNode *STATBLOCK();
        ASTNode *EXPR();
        ASTNode *EXPRTAIL();
        ASTNode *RELEXPR();
        ASTNode *ARITHEXPR();
        ASTNode *TERM();
        ASTNode *FACTOR();
        ASTNode *FACTORTAIL();
        ASTNode *VARIABLE();
        ASTNode *VARIABLETAIL();
        ASTNode *VARDOTID();
        ASTNode *VARDOTIDTAIL();
        ASTNode *IDNEST();
        ASTNode *INDICE();
        ASTNode *VISIBILITY();
        ASTNode *SIGN();
        ASTNode *ADDOP();
        ASTNode *MULTOP();
        ASTNode *RELOP();
        ASTNode *INHERITCLAUSE();
        ASTNode *LOCALVARS();

        ASTNode *CLASSDECLLIST();
        ASTNode *FUNCDEFLIST();
        ASTNode *MEMBERDECLLIST();
        ASTNode *INHERITLIST();
        ASTNode *VARDECLLIST();
        ASTNode *ARRAYSIZELIST();
        ASTNode *FPARAMSLIST();
        ASTNode *APARAMSLIST();
        ASTNode *STATEMENTLIST();
        ASTNode *STATBLOCKLIST();
        ASTNode *INDICELIST();
        ASTNode *CHAINEDCALLS();
        ASTNode *DOTCHAIN();
        ASTNode *ARITHEXPRTAIL();
        ASTNode *TERMTAIL();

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
};

template<typename NodeType>
NodeType* Parser::makeNode()
{
    return arena_.create<NodeType>(arena_);
}

template<typename NodeType, typename... Args>
NodeType* Parser::make(Args*... children)
{
    auto *node = makeNode<NodeType>();
    node->addChildren(children...);
    return node;
}

template<typename NodeType>
NodeType* Parser::makeWithData(const std::string &data)
{
    auto *node = makeNode<NodeType>();
    node->setData(data);
    return node;
}

template<typename NodeType>
NodeType* Parser::makeWithData(std::string_view lexeme, size_t length)
{
    auto *node = makeNode<NodeType>();
    node->setData(std::string(lexeme.data(), length));
    return node;
}

#endif /* COMPILER_PARSER_PARSER_HPP */
