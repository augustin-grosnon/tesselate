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
        bool match(TokenType type);
        bool matchOneOf(const std::initializer_list<TokenType> &types);
        void writeDerivation(const std::string &production);
        void syntaxError(const std::string &message, bool usePrevious = false);

        bool expect(TokenType type, const std::string &message, bool usePrevious = false);
        bool expectWithSkip(TokenType type, const std::string &message, const std::initializer_list<TokenType> &syncSet, bool usePrevious = false);

        template<typename Func>
        void parseList(TokenType triggerToken, const std::string &epsilonProduction, const std::string &recursiveProduction, Func elementParser);
        template<typename Func>
        void parseListMultiToken(const std::initializer_list<TokenType> &triggerTokens, const std::string &epsilonProduction, const std::string &recursiveProduction, Func elementParser);
        void matchTerminal(const std::initializer_list<TokenType> &types, const std::string &production, const std::string &errorMessage);
        void matchTerminalWithDerivation(const std::initializer_list<std::tuple<TokenType, std::string>> &typesAndProductions, const std::string &errorMessage);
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
};

#endif /* COMPILER_PARSER_PARSER_HPP */
