#include "Parser.hpp"
#include <algorithm>
#include <iostream>

Parser::Parser(const std::vector<Token*> &tokens, const std::string &outBase)
    : tokens_(tokens), index_(0)
{
    derivation_.open(outBase + ".outderivation");
    errors_.open(outBase + ".outsyntaxerrors");
}

static constexpr const char *TokenTypeToString(TokenType type)
{
    switch (type)
    {
        case TokenType::Identifier: return "Identifier";
        case TokenType::Integer: return "Integer";
        case TokenType::Float: return "Float";
        case TokenType::Fraction: return "Fraction";
        case TokenType::Letter: return "Letter";
        case TokenType::Digit: return "Digit";
        case TokenType::NonZero: return "NonZero";
        case TokenType::Plus: return "Plus";
        case TokenType::Minus: return "Minus";
        case TokenType::Mult: return "Mult";
        case TokenType::Div: return "Div";
        case TokenType::Eq: return "Eq";
        case TokenType::NotEq: return "NotEq";
        case TokenType::Lt: return "Lt";
        case TokenType::Leq: return "Leq";
        case TokenType::Gt: return "Gt";
        case TokenType::Geq: return "Geq";
        case TokenType::Assign: return "Assign";
        case TokenType::Arrow: return "Arrow";
        case TokenType::OpenPar: return "OpenPar";
        case TokenType::ClosePar: return "ClosePar";
        case TokenType::OpenCubr: return "OpenCubr";
        case TokenType::CloseCubr: return "CloseCubr";
        case TokenType::OpenSqBr: return "OpenSqBr";
        case TokenType::CloseSqBr: return "CloseSqBr";
        case TokenType::Semi: return "Semi";
        case TokenType::Comma: return "Comma";
        case TokenType::Dot: return "Dot";
        case TokenType::Colon: return "Colon";
        case TokenType::Int: return "Int";
        case TokenType::FloatKw: return "FloatKw";
        case TokenType::Void: return "Void";
        case TokenType::Class: return "Class";
        case TokenType::Self: return "Self";
        case TokenType::Isa: return "Isa";
        case TokenType::Implementation: return "Implementation";
        case TokenType::While: return "While";
        case TokenType::If: return "If";
        case TokenType::Then: return "Then";
        case TokenType::Else: return "Else";
        case TokenType::And: return "And";
        case TokenType::Or: return "Or";
        case TokenType::Not: return "Not";
        case TokenType::Read: return "Read";
        case TokenType::Write: return "Write";
        case TokenType::Return: return "Return";
        case TokenType::Local: return "Local";
        case TokenType::Constructor: return "Constructor";
        case TokenType::Attribute: return "Attribute";
        case TokenType::Function: return "Function";
        case TokenType::Public: return "Public";
        case TokenType::Private: return "Private";
        case TokenType::InlineComment: return "InlineComment";
        case TokenType::BlockComment: return "BlockComment";
        case TokenType::EndOfFile: return "EndOfFile";
        case TokenType::InvalidChar: return "InvalidChar";
        case TokenType::InvalidNum: return "InvalidNum";
        case TokenType::InvalidId: return "InvalidId";
        case TokenType::Unknown: return "Unknown";
        default: return "UnrecognizedTokenType";
    }
}

Token *Parser::Current() const
{
    size_t idx = index_;
    while (idx < tokens_.size() and (tokens_[idx]->type == TokenType::InlineComment or tokens_[idx]->type == TokenType::BlockComment))
    {
        std::clog << "[DEBUG] Skipping comment token at index " << idx << " line " << tokens_[idx]->line << '\n';
        idx++;
    }
    return idx < tokens_.size() ? tokens_[idx] : nullptr;
}

bool Parser::IsAtEnd() const
{
    return index_ >= tokens_.size() or Current()->type == TokenType::EndOfFile;
}

bool Parser::Match(TokenType type)
{
    while (not IsAtEnd() and (tokens_[index_]->type == TokenType::InlineComment or tokens_[index_]->type == TokenType::BlockComment))
    {
        std::clog << "[DEBUG] Match(): skipping comment token at index " << index_ << " line " << tokens_[index_]->line << '\n';
        index_++;
    }
    if (not IsAtEnd() and tokens_[index_]->type == type)
    {
        std::clog << "[DEBUG] Match(): matched token " << TokenTypeToString(type) << " at index " << index_ << " line " << tokens_[index_]->line << '\n';
        index_++;
        return true;
    }
    std::clog << "[DEBUG] Match(): did not match token " << TokenTypeToString(type) << " at index " << index_ << '\n';
    return false;
}

bool Parser::Expect(TokenType type, const std::string &msg)
{
    if (Match(type)) return true;

    std::clog << "[DEBUG] Expect(): expected token " << TokenTypeToString(type) << " but did not find it at index " << index_ << ". Logged error: " << msg << "\n";
    Error(msg, Current());
    return false;
}

void Parser::Error(const std::string &msg, Token *token)
{
    std::string lex = token ? std::string(token->lexeme, token->length) : "EOF";
    size_t line = token ? token->line : 0;
    errors_ << "[line " << line << "] Syntax error: " << msg << " near '" << lex << "'\n";
}

void Parser::WriteDerivation(const std::string &text)
{
    derivation_ << text << "\n";
}

Parser &Parser::operator|(TokenType type)
{
    Match(type);
    return *this;
}

Parser &Parser::operator+(TokenType type)
{
    Expect(type, "Expected token");
    return *this;
}

Parser &Parser::operator>>(void(Parser::*func)())
{
    (this->*func)();
    return *this;
}

Parser &Parser::operator%(void(Parser::*func)())
{
    if (not IsAtEnd()) (this->*func)();
    return *this;
}

Parser &Parser::operator%(const std::pair<TokenSet, void(Parser::*)()> &pair)
{
    TokenType current = Current()->type;
    if (not IsAtEnd() and std::ranges::find(pair.first, current) != pair.first.end())
        (this->*pair.second)();
    return *this;
}

Parser &Parser::operator[](void(Parser::*func)())
{
    while (not IsAtEnd())
    {
        size_t before = index_;
        (this->*func)();
        if (index_ == before) break;
    }
    return *this;
}

Parser &Parser::operator[](const std::pair<TokenSet, void(Parser::*)()> &pair)
{
    while (not IsAtEnd())
    {
        TokenType current = Current()->type;
        if (std::ranges::find(pair.first, current) == pair.first.end()) break;
        size_t before = index_;
        (this->*pair.second)();
        if (index_ == before) break;
    }
    return *this;
}

Parser &Parser::Loop(void(Parser::*func)())
{
    return (*this)[func];
}

Parser &Parser::Loop(const TokenSet &first, void(Parser::*func)())
{
    return (*this)[std::pair<TokenSet, void(Parser::*)()>(first, func)];
}

Parser &Parser::Opt(void(Parser::*func)())
{
    return (*this)%func;
}

Parser &Parser::Opt(const TokenSet &first, void(Parser::*func)())
{
    return (*this)%std::pair<TokenSet, void(Parser::*)()>(first, func);
}

Parser &Parser::Consume(TokenType type)
{
    Expect(type, "Expected token");
    return *this;
}

Parser &Parser::OptConsume(TokenType type)
{
    Match(type);
    return *this;
}

Parser &Parser::Call(void(Parser::*func)())
{
    (this->*func)();
    return *this;
}

void Parser::Parse()
{
    START();
    if (not IsAtEnd()) Error("Unexpected tokens after program end", Current());
}

void Parser::START()
{
    prog();
}

void Parser::prog()
{
    WriteDerivation("<prog>");
    Loop({ TokenType::Class, TokenType::Implementation, TokenType::Function, TokenType::Constructor }, &Parser::classOrImplOrFunc);
}

void Parser::classOrImplOrFunc()
{
    switch (Current()->type)
    {
        case TokenType::Class:
            classDecl();
            break;
        case TokenType::Implementation:
            implDef();
            break;
        case TokenType::Function:
        case TokenType::Constructor:
            funcDef();
            break;
        default:
            Error("Expected class, implementation, or function", Current());
            index_++;
            break;
    }
}

void Parser::classDecl()
{
    WriteDerivation("<classDecl>");
    Consume(TokenType::Class).Consume(TokenType::Identifier);
    if (Match(TokenType::Isa))
    {
        Expect(TokenType::Identifier, "Expected base class name");
        while (Match(TokenType::Comma))
            Expect(TokenType::Identifier, "Expected base class name");
    }
    Consume(TokenType::OpenCubr)
        .Loop({ TokenType::Public, TokenType::Private }, &Parser::memberDecl)
        .Consume(TokenType::CloseCubr).Consume(TokenType::Semi);
}

void Parser::implDef()
{
    WriteDerivation("<implDef>");
    Consume(TokenType::Implementation);
    Expect(TokenType::Identifier, "Expected identifier");
    Consume(TokenType::OpenCubr)
        .Loop({ TokenType::Function, TokenType::Constructor }, &Parser::funcDef)
        .Consume(TokenType::CloseCubr);
}

void Parser::funcDef()
{
    WriteDerivation("<funcDef>");
    Call(&Parser::funcHead).Call(&Parser::funcBody);
}

void Parser::funcHead()
{
    WriteDerivation("<funcHead>");
    TokenType t = Current()->type;
    if (t == TokenType::Function)
    {
        Consume(TokenType::Function).Consume(TokenType::Identifier).Consume(TokenType::OpenPar)
            .Call(&Parser::fParams)
            .Consume(TokenType::ClosePar).Consume(TokenType::Arrow)
            .Call(&Parser::returnType);
    }
    else if (t == TokenType::Constructor)
    {
        Consume(TokenType::Constructor).Consume(TokenType::OpenPar)
            .Call(&Parser::fParams)
            .Consume(TokenType::ClosePar);
    }
    else Error("Expected function or constructor", Current());
}

void Parser::returnType()
{
    WriteDerivation("<returnType>");
    if (TokenType t = Current()->type; t == TokenType::Int or t == TokenType::FloatKw or t == TokenType::Identifier) Match(t);
    else if (t == TokenType::Void) Match(TokenType::Void);
    else Error("Expected return type", Current());
}

void Parser::fParams()
{
    WriteDerivation("<fParams>");
    if (Current()->type != TokenType::Identifier) return;
    Consume(TokenType::Identifier).Consume(TokenType::Colon)
        .Call(&Parser::type)
        .Loop({ TokenType::OpenSqBr }, &Parser::arraySize);
    while (Match(TokenType::Comma))
    {
        Consume(TokenType::Identifier).Consume(TokenType::Colon)
            .Call(&Parser::type)
            .Loop({ TokenType::OpenSqBr }, &Parser::arraySize);
    }
}

void Parser::fParamsTail()
{
    WriteDerivation("<fParamsTail>");
    Consume(TokenType::Comma).Consume(TokenType::Identifier).Consume(TokenType::Colon)
        .Call(&Parser::type)
        .Loop({ TokenType::OpenSqBr }, &Parser::arraySize);
}

void Parser::type()
{
    WriteDerivation("<type>");
    TokenType t = Current()->type;
    if (t == TokenType::Int) Match(TokenType::Int);
    else if (t == TokenType::FloatKw) Match(TokenType::FloatKw);
    else if (t == TokenType::Identifier) Match(TokenType::Identifier);
    else Error("Expected type", Current());
}

void Parser::funcBody()
{
    WriteDerivation("<funcBody>");
    Consume(TokenType::OpenCubr)
        .Loop({ TokenType::Local, TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::Self }, &Parser::localVarDeclOrStat)
        .Consume(TokenType::CloseCubr);
}

void Parser::localVarDeclOrStat()
{
    WriteDerivation("<localVarDeclOrStat>");
    if (Current()->type == TokenType::Local) localVarDecl();
    else statement();
}

void Parser::localVarDecl()
{
    WriteDerivation("<localVarDecl>");
    Consume(TokenType::Local).Consume(TokenType::Identifier).Consume(TokenType::Colon)
        .Call(&Parser::type)
        .Loop({ TokenType::OpenSqBr }, &Parser::arraySize)
        .Consume(TokenType::Semi);
}

void Parser::memberDecl()
{
    WriteDerivation("<memberDecl>");
    visibility();
    if (Current()->type == TokenType::Function or Current()->type == TokenType::Constructor)
        funcDecl();
    else if (Current()->type == TokenType::Attribute)
        attributeDecl();
    else Error("Expected member declaration", Current());
}

void Parser::funcDecl()
{
    WriteDerivation("<funcDecl>");
    funcHead();
    Consume(TokenType::Semi);
}

void Parser::attributeDecl()
{
    WriteDerivation("<attributeDecl>");
    Consume(TokenType::Attribute).Consume(TokenType::Identifier).Consume(TokenType::Colon)
        .Call(&Parser::type)
        .Loop({ TokenType::OpenSqBr }, &Parser::arraySize)
        .Consume(TokenType::Semi);
}

void Parser::visibility()
{
    WriteDerivation("<visibility>");
    if (Match(TokenType::Public)) return;
    if (Match(TokenType::Private)) return;
    Error("Expected visibility specifier", Current());
}

void Parser::arraySize()
{
    WriteDerivation("<arraySize>");
    Consume(TokenType::OpenSqBr);
    if (Current()->type == TokenType::Integer) Match(TokenType::Integer);
    Consume(TokenType::CloseSqBr);
}

void Parser::statement()
{
    WriteDerivation("<statement>");
    TokenType t = Current()->type;

    if (t == TokenType::If)
    {
        Consume(TokenType::If).Consume(TokenType::OpenPar)
            .Call(&Parser::relExpr)
            .Consume(TokenType::ClosePar).Consume(TokenType::Then)
            .Call(&Parser::statBlock);
        Consume(TokenType::Else)
            .Call(&Parser::statBlock);
        Consume(TokenType::Semi);
    }
    else if (t == TokenType::While)
    {
        Consume(TokenType::While).Consume(TokenType::OpenPar)
            .Call(&Parser::relExpr)
            .Consume(TokenType::ClosePar)
            .Call(&Parser::statBlock);
        Consume(TokenType::Semi);
    }
    else if (t == TokenType::Read)
    {
        Consume(TokenType::Read).Consume(TokenType::OpenPar)
            .Call(&Parser::variable)
            .Consume(TokenType::ClosePar).Consume(TokenType::Semi);
    }
    else if (t == TokenType::Write)
    {
        Consume(TokenType::Write).Consume(TokenType::OpenPar)
            .Call(&Parser::expr)
            .Consume(TokenType::ClosePar).Consume(TokenType::Semi);
    }
    else if (t == TokenType::Return)
    {
        Consume(TokenType::Return).Consume(TokenType::OpenPar)
            .Call(&Parser::expr)
            .Consume(TokenType::ClosePar).Consume(TokenType::Semi);
    }
    else if (t == TokenType::Identifier or t == TokenType::Self)
    {
        size_t save = index_;
        bool isAssign = false;

        while (not IsAtEnd())
        {
            if (Current()->type == TokenType::Assign)
            {
                isAssign = true;
                break;
            }
            if (Current()->type == TokenType::Semi or Current()->type == TokenType::CloseCubr)
                break;
            index_++;
        }

        index_ = save;

        if (isAssign)
        {
            Call(&Parser::variable).Consume(TokenType::Assign)
                .Call(&Parser::expr)
                .Consume(TokenType::Semi);
        }
        else
        {
            Call(&Parser::functionCall).Consume(TokenType::Semi);
        }
    }
    else Error("Unknown statement", Current());
}

void Parser::statBlock()
{
    WriteDerivation("<statBlock>");
    TokenType t = Current()->type;
    if (t == TokenType::OpenCubr)
        Consume(TokenType::OpenCubr)
            .Loop({ TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::Self }, &Parser::statement)
            .Consume(TokenType::CloseCubr);
    else if (t == TokenType::Semi)
        return;
    else
        statement();
}

void Parser::assignStat()
{
    WriteDerivation("<assignStat>");
    Call(&Parser::variable).Consume(TokenType::Assign)
        .Call(&Parser::expr);
}



void Parser::functionCall()
{
    WriteDerivation("<functionCall>");
    while (true)
    {
        TokenType t = Current()->type;
        if (t != TokenType::Identifier and t != TokenType::Self)
        {
            Error("Expected identifier or self", Current());
            return;
        }
        size_t save = index_;
        Match(t);
        Loop({ TokenType::OpenSqBr }, &Parser::indice);
        if (not Match(TokenType::Dot))
        {
            Consume(TokenType::OpenPar)
                .Call(&Parser::aParams)
                .Consume(TokenType::ClosePar);
            return;
        }
        if (Current()->type == TokenType::OpenPar)
        {
            index_ = save;
            idnest();
        }
    }
}

void Parser::aParams()
{
    WriteDerivation("<aParams>");
    if (Current()->type == TokenType::ClosePar) return;
    expr();
    while (Match(TokenType::Comma))
        expr();
}

void Parser::aParamsTail()
{
    WriteDerivation("<aParamsTail>");
    Consume(TokenType::Comma)
        .Call(&Parser::expr);
}

void Parser::expr()
{
    WriteDerivation("<expr>");
    arithExpr();
    if (Current()->type == TokenType::Eq or Current()->type == TokenType::NotEq or
        Current()->type == TokenType::Lt or Current()->type == TokenType::Leq or
        Current()->type == TokenType::Gt or Current()->type == TokenType::Geq)
    {
        Match(Current()->type);
        arithExpr();
    }
}

void Parser::arithExpr()
{
    WriteDerivation("<arithExpr>");
    term();
    while (Current()->type == TokenType::Plus or Current()->type == TokenType::Minus or Current()->type == TokenType::Or)
    {
        Match(Current()->type);
        term();
    }
}

void Parser::term()
{
    WriteDerivation("<term>");
    factor();
    while (Current()->type == TokenType::Mult or Current()->type == TokenType::Div or Current()->type == TokenType::And)
    {
        Match(Current()->type);
        factor();
    }
}

void Parser::factor()
{
    WriteDerivation("<factor>");
    if (TokenType t = Current()->type; t == TokenType::Integer or t == TokenType::Float) Match(t);
    else if (t == TokenType::OpenPar)
        Consume(TokenType::OpenPar)
            .Call(&Parser::arithExpr)
            .Consume(TokenType::ClosePar);
    else if (t == TokenType::Not)
    {
        Match(TokenType::Not);
        factor();
    }
    else if (t == TokenType::Plus or t == TokenType::Minus)
    {
        Match(t);
        factor();
    }
    else if (t == TokenType::Identifier or t == TokenType::Self)
    {
        size_t save = index_;
        bool isFuncCall = false;

        while (not IsAtEnd())
        {
            TokenType ct = Current()->type;
            if (ct == TokenType::OpenPar)
            {
                isFuncCall = true;
                break;
            }
            if (ct == TokenType::Plus or ct == TokenType::Minus or
                ct == TokenType::Mult or ct == TokenType::Div or
                ct == TokenType::And or ct == TokenType::Or or
                ct == TokenType::Eq or ct == TokenType::NotEq or
                ct == TokenType::Lt or ct == TokenType::Leq or
                ct == TokenType::Gt or ct == TokenType::Geq or
                ct == TokenType::Semi or ct == TokenType::ClosePar or
                ct == TokenType::Comma or ct == TokenType::CloseSqBr)
                break;
            index_++;
        }

        index_ = save;

        if (isFuncCall)
            functionCall();
        else
            variable();
    }
    else Error("Expected factor", Current());
}

void Parser::relExpr()
{
    WriteDerivation("<relExpr>");
    arithExpr();
    TokenType t = Current()->type;
    if (t == TokenType::Eq or t == TokenType::NotEq or
        t == TokenType::Lt or t == TokenType::Leq or
        t == TokenType::Gt or t == TokenType::Geq)
    {
        Match(t);
        arithExpr();
    }
    else Error("Expected relational operator", Current());
}

void Parser::variable()
{
    WriteDerivation("<variable>");
    while (true)
    {
        TokenType t = Current()->type;
        if (t != TokenType::Identifier and t != TokenType::Self)
        {
            Error("Expected identifier or self", Current());
            return;
        }
        size_t save = index_;
        Match(t);
        Loop({ TokenType::OpenSqBr }, &Parser::indice);
        if (not Match(TokenType::Dot))
            return;
        if (Current()->type == TokenType::OpenPar)
        {
            index_ = save;
            idnest();
        }
    }
}

void Parser::indice()
{
    WriteDerivation("<indice>");
    Consume(TokenType::OpenSqBr)
        .Call(&Parser::arithExpr)
        .Consume(TokenType::CloseSqBr);
}

void Parser::idnest()
{
    WriteDerivation("<idnest>");
    if (TokenType t = Current()->type; t == TokenType::Identifier or t == TokenType::Self)
    {
        Error("Expected identifier or self", Current());
        return;
    }
    Match(Current()->type);
    if (Current()->type == TokenType::OpenPar)
    {
        Consume(TokenType::OpenPar)
            .Call(&Parser::aParams)
            .Consume(TokenType::ClosePar).Consume(TokenType::Dot);
    }
    else
    {
        Loop({ TokenType::OpenSqBr }, &Parser::indice);
        Consume(TokenType::Dot);
    }
}
