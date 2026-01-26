#ifndef COMPILER_PARSER_PARSER_HPP_
#define COMPILER_PARSER_PARSER_HPP_

#include <vector>
#include <string>
#include <fstream>
#include <functional>
#include <initializer_list>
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

        Token *Current() const;
        bool IsAtEnd() const;
        bool Match(TokenType type);
        bool Expect(TokenType type, const std::string &msg);
        void Error(const std::string &msg, Token *token);
        void WriteDerivation(const std::string &text);

        using TokenSet = std::initializer_list<TokenType>;

        Parser &operator|(TokenType type);
        Parser &operator+(TokenType type);
        Parser &operator>>(void(Parser::*func)());
        Parser &operator%(void(Parser::*func)());
        Parser &operator%(const std::pair<TokenSet, void(Parser::*)()> &pair);
        Parser &operator[](void(Parser::*func)());
        Parser &operator[](const std::pair<TokenSet, void(Parser::*)()> &pair);

        Parser &Loop(void(Parser::*func)());
        Parser &Loop(const TokenSet &first, void(Parser::*func)());
        Parser &Opt(void(Parser::*func)());
        Parser &Opt(const TokenSet &first, void(Parser::*func)());

        Parser &Consume(TokenType type);
        Parser &OptConsume(TokenType type);
        Parser &Call(void(Parser::*func)());

        void START();
        void prog();
        void classOrImplOrFunc();
        void classDecl();
        void implDef();
        void funcDef();
        void funcHead();
        void returnType();
        void fParams();
        void fParamsTail();
        void type();
        void funcBody();
        void localVarDeclOrStat();
        void localVarDecl();
        void memberDecl();
        void funcDecl();
        void attributeDecl();
        void visibility();
        void arraySize();
        void statement();
        void statBlock();
        void assignStat();
        void functionCall();
        void aParams();
        void aParamsTail();
        void expr();
        void arithExpr();
        void term();
        void factor();
        void relExpr();
        void variable();
        void indice();
        void idnest();
};

#endif /* COMPILER_PARSER_PARSER_HPP */
