#ifndef COMPILER_PARSER_PARSER_HPP_
#define COMPILER_PARSER_PARSER_HPP_

#include <vector>
#include <string>
#include <fstream>
#include "Token.hpp"
#include <Lexer.hpp>
#include <memory>

class Parser
{
    public:
        Parser(Lexer &lexer, const std::string &outBase, bool shouldLogDerivation = true, bool shouldLogErrors = true, std::shared_ptr<std::vector<std::string>> errorList = nullptr);

        void Parse();

    private:
        Lexer lexer_;
        Token *previous_;
        Token *next_;
        std::ofstream derivation_;
        std::ofstream errors_;
        bool hasError_;
        bool shouldLogDerivation_;
        bool shouldLogErrors_;
        std::shared_ptr<std::vector<std::string>> errorList_;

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

        void START();
        void PROGRAM();
        void CLASSDECL();
        void FUNCDEF();
        void FUNCHEAD();
        void FUNCHEADTAIL();
        void FUNCBODY();
        void VARDECL();
        void MEMBERDECL();
        void MEMBERDECLTAIL();
        void TYPE();
        void RETURNTYPE();
        void ARRAYSIZE();
        void ARRAYSIZEBODY();
        void FPARAMS();
        void FPARAMSTAIL();
        void APARAMS();
        void APARAMSTAIL();
        void STATEMENT();
        void IDSTATEMENT();
        void IDSTATEMENTTAIL();
        void CALLORSCHAIN();
        void CHAINPART();
        void STATBLOCK();
        void EXPR();
        void EXPRTAIL();
        void RELEXPR();
        void ARITHEXPR();
        void TERM();
        void FACTOR();
        void FACTORTAIL();
        void VARIABLE();
        void VARIABLETAIL();
        void VARDOTID();
        void VARDOTIDTAIL();
        void IDNEST();
        void INDICE();
        void VISIBILITY();
        void SIGN();
        void ADDOP();
        void MULTOP();
        void RELOP();
        void INHERITCLAUSE();
        void LOCALVARS();

        void CLASSDECLLIST();
        void FUNCDEFLIST();
        void MEMBERDECLLIST();
        void INHERITLIST();
        void VARDECLLIST();
        void ARRAYSIZELIST();
        void FPARAMSLIST();
        void APARAMSLIST();
        void STATEMENTLIST();
        void STATBLOCKLIST();
        void INDICELIST();
        void CHAINEDCALLS();
        void DOTCHAIN();
        void ARITHEXPRTAIL();
        void TERMTAIL();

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

#endif /* COMPILER_PARSER_PARSER_HPP */
