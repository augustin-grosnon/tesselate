#ifndef COMPILER_PARSER_PARSER_HPP_
#define COMPILER_PARSER_PARSER_HPP_

#include <vector>
#include <string>
#include <fstream>
#include "Token.hpp"

class Parser
{
    public:
        Parser(const std::vector<Token*> &tokens, const std::string &outBase);

        void Parse();

    private:
        std::vector<Token*> tokens_;
        size_t index_;
        std::ofstream derivation_;
        std::ofstream errors_;
        bool hasError_;

        Token *lookahead() const;
        void skipErrors(const std::initializer_list<TokenType> &syncSet);
        bool match(TokenType type);
        bool matchOneOf(const std::initializer_list<TokenType> &types);
        void writeDerivation(const std::string &production);
        void syntaxError(const std::string &message);

        void START();
        void prog();
        void classDecl();
        void funcDef();
        void funcHead();
        void funcBody();
        void varDecl();
        void memberDecl();
        void funcDecl();
        void type();
        void arraySize();
        void fParams();
        void fParamsTail();
        void aParams();
        void aParamsTail();
        void statement();
        void statBlock();
        void assignStat();
        void expr();
        void relExpr();
        void arithExpr();
        void term();
        void factor();
        void variable();
        void functionCall();
        void idnest();
        void indice();
        void visibility();
        void sign();
        void addOp();
        void multOp();
        void relOp();

        void prog0();
        void prog1();
        void classDecl4();
        void classDecl22();
        void classDecl2();
        void funcHead0();
        void funcBody0();
        void funcBody01();
        void funcBody2();
        void statBlock1();
        void fParams2();
        void fParams3();
        void fParamsTail3();
        void varDecl2();
        void aParams1();
        void variable0();
        void variable2();
        void functionCall0();
        void idnest1();
        void arithExpr0();
        void term0();
};

#endif /* COMPILER_PARSER_PARSER_HPP */
