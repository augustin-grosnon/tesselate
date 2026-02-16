#include "Parser.hpp"
#include <string_view>
#include <TokenHelpers.hpp>

const std::initializer_list<TokenType> Parser::FIRST_START = {TokenType::Identifier, TokenType::Main, TokenType::Class};
const std::initializer_list<TokenType> Parser::FIRST_PROGRAM = {TokenType::Class, TokenType::Identifier, TokenType::Main};
const std::initializer_list<TokenType> Parser::FIRST_CLASSDECL = {TokenType::Class};
const std::initializer_list<TokenType> Parser::FIRST_CLASSDECLLIST = {TokenType::Class};
const std::initializer_list<TokenType> Parser::FIRST_FUNCDEF = {TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_FUNCDEFLIST = {TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_FUNCHEAD = {TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_FUNCHEADTAIL = {TokenType::OpenPar, TokenType::ColonColon};
const std::initializer_list<TokenType> Parser::FIRST_FUNCBODY = {TokenType::Local, TokenType::Do};
const std::initializer_list<TokenType> Parser::FIRST_MEMBERDECL = {TokenType::Identifier, TokenType::Integer, TokenType::Float};
const std::initializer_list<TokenType> Parser::FIRST_MEMBERDECLLIST = {TokenType::Public, TokenType::Private};
const std::initializer_list<TokenType> Parser::FIRST_MEMBERDECLTAIL = {TokenType::OpenPar, TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_VARDECL = {TokenType::Identifier, TokenType::Integer, TokenType::Float};
const std::initializer_list<TokenType> Parser::FIRST_VARDECLLIST = {TokenType::Identifier, TokenType::Integer, TokenType::Float};
const std::initializer_list<TokenType> Parser::FIRST_TYPE = {TokenType::Integer, TokenType::Float, TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_RETURNTYPE = {TokenType::Void, TokenType::Integer, TokenType::Float, TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_ARRAYSIZE = {TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_ARRAYSIZEBODY = {TokenType::IntNum, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FIRST_ARRAYSIZELIST = {TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_FPARAMS = {TokenType::Identifier, TokenType::Integer, TokenType::Float};
const std::initializer_list<TokenType> Parser::FIRST_FPARAMSLIST = {TokenType::Comma};
const std::initializer_list<TokenType> Parser::FIRST_FPARAMSTAIL = {TokenType::Comma};
const std::initializer_list<TokenType> Parser::FIRST_APARAMS = {TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::IntNum, TokenType::Minus, TokenType::FloatNum, TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_APARAMSLIST = {TokenType::Comma};
const std::initializer_list<TokenType> Parser::FIRST_APARAMSTAIL = {TokenType::Comma};
const std::initializer_list<TokenType> Parser::FIRST_STATEMENT = {TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::If, TokenType::Read, TokenType::While};
const std::initializer_list<TokenType> Parser::FIRST_STATEMENTLIST = {TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::If, TokenType::Read, TokenType::While};
const std::initializer_list<TokenType> Parser::FIRST_STATBLOCK = {TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::If, TokenType::Do, TokenType::Read, TokenType::While};
const std::initializer_list<TokenType> Parser::FIRST_STATBLOCKLIST = {TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::If, TokenType::Read, TokenType::While};
const std::initializer_list<TokenType> Parser::FIRST_IDSTATEMENT = {TokenType::OpenPar, TokenType::OpenSqBr, TokenType::Assign, TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_IDSTATEMENTTAIL = {TokenType::OpenPar, TokenType::Assign, TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_CALLORSCHAIN = {TokenType::Semi, TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_EXPR = {TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::IntNum, TokenType::Minus, TokenType::FloatNum, TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_EXPRTAIL = {TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq};
const std::initializer_list<TokenType> Parser::FIRST_RELEXPR = {TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::IntNum, TokenType::Minus, TokenType::FloatNum, TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_ARITHEXPR = {TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::IntNum, TokenType::Minus, TokenType::FloatNum, TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_ARITHEXPRTAIL = {TokenType::Or, TokenType::Plus, TokenType::Minus};
const std::initializer_list<TokenType> Parser::FIRST_TERM = {TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::IntNum, TokenType::Minus, TokenType::FloatNum, TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_TERMTAIL = {TokenType::Mult, TokenType::And, TokenType::Div};
const std::initializer_list<TokenType> Parser::FIRST_FACTOR = {TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::IntNum, TokenType::Minus, TokenType::FloatNum, TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_FACTORTAIL = {TokenType::OpenPar, TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_VARIABLE = {TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_VARIABLETAIL = {TokenType::OpenPar, TokenType::OpenSqBr, TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_VARDOTID = {TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_VARDOTIDTAIL = {TokenType::OpenPar, TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_IDNEST = {TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_INDICE = {TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_INDICELIST = {TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_CHAINEDCALLS = {TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_DOTCHAIN = {TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_VISIBILITY = {TokenType::Public, TokenType::Private};
const std::initializer_list<TokenType> Parser::FIRST_SIGN = {TokenType::Plus, TokenType::Minus};
const std::initializer_list<TokenType> Parser::FIRST_ADDOP = {TokenType::Or, TokenType::Plus, TokenType::Minus};
const std::initializer_list<TokenType> Parser::FIRST_MULTOP = {TokenType::Mult, TokenType::And, TokenType::Div};
const std::initializer_list<TokenType> Parser::FIRST_RELOP = {TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq};
const std::initializer_list<TokenType> Parser::FIRST_INHERITCLAUSE = {TokenType::Inherits};
const std::initializer_list<TokenType> Parser::FIRST_INHERITLIST = {TokenType::Comma};
const std::initializer_list<TokenType> Parser::FIRST_LOCALVARS = {TokenType::Local};

const std::initializer_list<TokenType> Parser::FOLLOW_PROGRAM = {TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_CLASSDECL = {TokenType::Class, TokenType::Identifier, TokenType::Main, TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_CLASSDECLLIST = {TokenType::Identifier, TokenType::Main, TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_FUNCDEF = {TokenType::Identifier, TokenType::Main, TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_FUNCDEFLIST = {TokenType::Main, TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_FUNCHEAD = {TokenType::Local, TokenType::Do};
const std::initializer_list<TokenType> Parser::FOLLOW_FUNCHEADTAIL = {TokenType::Local, TokenType::Do};
const std::initializer_list<TokenType> Parser::FOLLOW_FUNCBODY = {TokenType::Identifier, TokenType::Main, TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_MEMBERDECL = {TokenType::Public, TokenType::Private, TokenType::CloseCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_MEMBERDECLLIST = {TokenType::CloseCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_MEMBERDECLTAIL = {TokenType::Public, TokenType::Private, TokenType::CloseCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_VARDECL = {TokenType::Identifier, TokenType::Integer, TokenType::Float, TokenType::Do};
const std::initializer_list<TokenType> Parser::FOLLOW_VARDECLLIST = {TokenType::Do};
const std::initializer_list<TokenType> Parser::FOLLOW_TYPE = {TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FOLLOW_RETURNTYPE = {TokenType::Local, TokenType::Do, TokenType::Semi};
const std::initializer_list<TokenType> Parser::FOLLOW_ARRAYSIZE = {TokenType::OpenSqBr, TokenType::Semi, TokenType::Comma, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_ARRAYSIZEBODY = {TokenType::OpenSqBr, TokenType::Semi, TokenType::Comma, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_ARRAYSIZELIST = {TokenType::Semi, TokenType::Comma, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_FPARAMS = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_FPARAMSLIST = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_FPARAMSTAIL = {TokenType::Comma, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_APARAMS = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_APARAMSLIST = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_APARAMSTAIL = {TokenType::Comma, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_STATEMENT = {TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::End, TokenType::Else};
const std::initializer_list<TokenType> Parser::FOLLOW_STATEMENTLIST = {TokenType::End};
const std::initializer_list<TokenType> Parser::FOLLOW_STATBLOCK = {TokenType::Else, TokenType::Semi};
const std::initializer_list<TokenType> Parser::FOLLOW_STATBLOCKLIST = {TokenType::End};
const std::initializer_list<TokenType> Parser::FOLLOW_IDSTATEMENT = {TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::End, TokenType::Else};
const std::initializer_list<TokenType> Parser::FOLLOW_IDSTATEMENTTAIL = {TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::End, TokenType::Else};
const std::initializer_list<TokenType> Parser::FOLLOW_CALLORSCHAIN = {TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::End, TokenType::Else};
const std::initializer_list<TokenType> Parser::FOLLOW_EXPR = {TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_EXPRTAIL = {TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_RELEXPR = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_ARITHEXPR = {TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq, TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr, TokenType::CloseCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_ARITHEXPRTAIL = {TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq, TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr, TokenType::CloseCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_TERM = {TokenType::Or, TokenType::Plus, TokenType::Minus, TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq, TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_TERMTAIL = {TokenType::Or, TokenType::Plus, TokenType::Minus, TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq, TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_FACTOR = {TokenType::Mult, TokenType::And, TokenType::Div, TokenType::Or, TokenType::Plus, TokenType::Minus, TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq, TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_FACTORTAIL = {TokenType::Dot, TokenType::Mult, TokenType::And, TokenType::Div, TokenType::Or, TokenType::Plus, TokenType::Minus, TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq, TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_VARIABLE = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_VARIABLETAIL = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_VARDOTID = {TokenType::Dot, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_VARDOTIDTAIL = {TokenType::Dot, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_IDNEST = {TokenType::Dot, TokenType::Mult, TokenType::And, TokenType::Div, TokenType::Or, TokenType::Plus, TokenType::Minus, TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq, TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_INDICE = {TokenType::OpenSqBr, TokenType::Assign, TokenType::Dot, TokenType::Semi, TokenType::Comma, TokenType::ClosePar, TokenType::Mult, TokenType::And, TokenType::Div, TokenType::Or, TokenType::Plus, TokenType::Minus, TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_INDICELIST = {TokenType::Assign, TokenType::Dot, TokenType::Semi, TokenType::Comma, TokenType::ClosePar, TokenType::OpenPar, TokenType::Mult, TokenType::And, TokenType::Div, TokenType::Or, TokenType::Plus, TokenType::Minus, TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_CHAINEDCALLS = {TokenType::Mult, TokenType::And, TokenType::Div, TokenType::Or, TokenType::Plus, TokenType::Minus, TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq, TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_DOTCHAIN = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_VISIBILITY = {TokenType::Identifier, TokenType::Integer, TokenType::Float};
const std::initializer_list<TokenType> Parser::FOLLOW_SIGN = {TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::IntNum, TokenType::Minus, TokenType::FloatNum, TokenType::Not};
const std::initializer_list<TokenType> Parser::FOLLOW_ADDOP = {TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::IntNum, TokenType::Minus, TokenType::FloatNum, TokenType::Not};
const std::initializer_list<TokenType> Parser::FOLLOW_MULTOP = {TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::IntNum, TokenType::Minus, TokenType::FloatNum, TokenType::Not};
const std::initializer_list<TokenType> Parser::FOLLOW_RELOP = {TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::IntNum, TokenType::Minus, TokenType::FloatNum, TokenType::Not};
const std::initializer_list<TokenType> Parser::FOLLOW_INHERITCLAUSE = {TokenType::OpenCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_INHERITLIST = {TokenType::OpenCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_LOCALVARS = {TokenType::Do};

Parser::Parser(Lexer &lexer, const std::string &outBase, bool shouldLogDerivation, bool shouldLogErrors, std::shared_ptr<std::vector<std::string>> errorList)
    : lexer_(lexer), previous_(nullptr), next_(nullptr), hasError_(false), shouldLogDerivation_(shouldLogDerivation), shouldLogErrors_(shouldLogErrors), errorList_(errorList)
{
    if (shouldLogDerivation_)
        derivation_.open(outBase + ".outderivation");
    if (shouldLogErrors_)
        errors_.open(outBase + ".outsyntaxerrors");
}

void Parser::Parse()
{
    START();

    Token *current = lookahead();
    if (current && current->type != TokenType::EndOfFile)
    {
        syntaxError("Unexpected tokens after end of program");
    }

    derivation_.close();
    errors_.close();
}

Token *Parser::lookahead()
{
    if (next_)
    {
        return next_;
    }

    do
    {
        next_ = lexer_.nextToken();
    }
    while (next_->type == TokenType::InlineComment || next_->type == TokenType::BlockComment);

    return next_;
}

void Parser::skipErrors(const std::initializer_list<TokenType> &syncSet)
{
    Token *current = nullptr;

    do
    {
        current = lookahead();

        for (TokenType type : syncSet)
        {
            if (current->type == type)
                return;
        }

        previous_ = current;
        next_ = nullptr;
    }
    while (current && current->type != TokenType::EndOfFile);
}

void Parser::skipErrorsToFirstOrFollow(const std::initializer_list<TokenType> &firstSet, const std::initializer_list<TokenType> &followSet)
{
    Token *current = nullptr;

    do
    {
        current = lookahead();

        for (TokenType type : firstSet)
        {
            if (current->type == type)
                return;
        }

        for (TokenType type : followSet)
        {
            if (current->type == type)
                return;
        }

        previous_ = current;
        next_ = nullptr;
    }
    while (current && current->type != TokenType::EndOfFile);
}

bool Parser::match(TokenType type)
{
    Token *current = lookahead();
    if (current && current->type == type)
    {
        previous_ = current;
        next_ = nullptr;
        return true;
    }
    else
    {
        return false;
    }
}

bool Parser::matchOneOf(const std::initializer_list<TokenType> &types)
{
    for (TokenType type : types)
    {
        if (match(type))
        {
            return true;
        }
    }

    return false;
}

void Parser::writeDerivation(const std::string &production)
{
    if (not shouldLogDerivation_) return;

    derivation_ << production << "\n";
}

void Parser::syntaxError(const std::string &message, bool usePrevious)
{
    hasError_ = true;

    Token *errorToken = usePrevious ? previous_ : lookahead();

    if (errorToken)
    {
        std::string_view lexeme(errorToken->lexeme, errorToken->length);
        std::string errorMessage = "Syntax error at line " + std::to_string(errorToken->line) +
                                   ", column " + std::to_string(errorToken->column) +
                                   ", size " + std::to_string(errorToken->length) +
                                   ": " + message +
                                   " (found: \"" + std::string(lexeme) + "\")";
        if (shouldLogErrors_)
        {
            errors_ << errorMessage << "\n";
        }
        if (errorList_)
        {
            errorList_->push_back(errorMessage);
        }
    }
    else
    {
        std::string errorMessage = "Syntax error at end of file: " + message;
        if (shouldLogErrors_)
        {
            errors_ << errorMessage << "\n";
        }
        if (errorList_)
        {
            errorList_->push_back(errorMessage);
        }
    }
}

bool Parser::expect(TokenType type, const std::string &message, bool usePrevious)
{
    if (match(type))
    {
        return true;
    }
    syntaxError(message, usePrevious);
    return false;
}

bool Parser::expectWithSkip(TokenType type, const std::string &message, const std::initializer_list<TokenType> &syncSet, bool usePrevious)
{
    if (match(type))
    {
        return true;
    }
    syntaxError(message, usePrevious);
    skipErrors(syncSet);
    return false;
}

bool Parser::expectWithSkipToFirstOrFollow(TokenType type, const std::string &message, const std::initializer_list<TokenType> &firstSet, const std::initializer_list<TokenType> &followSet, bool usePrevious)
{
    if (match(type))
    {
        return true;
    }
    syntaxError(message, usePrevious);
    skipErrorsToFirstOrFollow(firstSet, followSet);
    return false;
}

template<typename Func>
void Parser::parseList(TokenType triggerToken, const std::string &epsilonProduction, const std::string &recursiveProduction, Func elementParser)
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != triggerToken)
        {
            writeDerivation(epsilonProduction);
            break;
        }

        writeDerivation(recursiveProduction);
        elementParser();
    }
}

template<typename Func>
void Parser::parseListMultiToken(const std::initializer_list<TokenType> &triggerTokens, const std::string &epsilonProduction, const std::string &recursiveProduction, Func elementParser)
{
    while (true)
    {
        if (!checkOneOf(triggerTokens))
        {
            writeDerivation(epsilonProduction);
            break;
        }

        writeDerivation(recursiveProduction);
        elementParser();
    }
}

void Parser::matchTerminal(const std::initializer_list<TokenType> &types, const std::string &production, const std::string &errorMessage)
{
    writeDerivation(production);

    if (!matchOneOf(types))
    {
        syntaxError(errorMessage);
    }
}

void Parser::matchTerminalWithDerivation(const std::initializer_list<std::tuple<TokenType, std::string>> &typesAndProductions, const std::string &errorMessage)
{
    for (const auto &[type, production] : typesAndProductions)
    {
        if (match(type))
        {
            writeDerivation(production);
            return;
        }
    }

    syntaxError(errorMessage);
}

void Parser::matchTerminalWithDerivationAndSkipToFirstOrFollow(const std::initializer_list<std::tuple<TokenType, std::string>> &typesAndProductions, const std::string &errorMessage, const std::initializer_list<TokenType> &firstSet, const std::initializer_list<TokenType> &followSet, bool usePrevious)
{
    for (const auto &[type, production] : typesAndProductions)
    {
        if (match(type))
        {
            writeDerivation(production);
            return;
        }
    }

    syntaxError(errorMessage, usePrevious);
    skipErrorsToFirstOrFollow(firstSet, followSet);
}

bool Parser::checkToken(TokenType type)
{
    Token *current = lookahead();
    return current && current->type == type;
}

bool Parser::checkOneOf(const std::initializer_list<TokenType> &types)
{
    Token *current = lookahead();
    if (!current)
        return false;

    for (TokenType type : types)
    {
        if (current->type == type)
            return true;
    }
    return false;
}

void Parser::START()
{
    writeDerivation("START -> PROGRAM eof");
    PROGRAM();
}

void Parser::PROGRAM()
{
    writeDerivation("PROGRAM -> CLASSDECLLIST FUNCDEFLIST main FUNCBODY");

    CLASSDECLLIST();
    FUNCDEFLIST();
    expectWithSkipToFirstOrFollow(TokenType::Main, "Expected 'main'", FIRST_FUNCBODY, FOLLOW_PROGRAM);
    FUNCBODY();
}

void Parser::CLASSDECL()
{
    writeDerivation("CLASSDECL -> class id INHERITCLAUSE lcubr MEMBERDECLLIST rcubr semi");

    if (!match(TokenType::Class))
    {
        syntaxError("Expected 'class'");
        skipErrorsToFirstOrFollow({}, FOLLOW_CLASSDECL);
        return;
    }

    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected class identifier", FIRST_INHERITCLAUSE, FOLLOW_CLASSDECL);
    INHERITCLAUSE();
    expectWithSkipToFirstOrFollow(TokenType::OpenCubr, "Expected '{' after class declaration", FIRST_MEMBERDECLLIST, FOLLOW_CLASSDECL);
    MEMBERDECLLIST();
    expectWithSkipToFirstOrFollow(TokenType::CloseCubr, "Expected '}' after class members", {}, FOLLOW_CLASSDECL, true);
    expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after class declaration", {}, FOLLOW_CLASSDECL, true);
}

void Parser::FUNCDEF()
{
    writeDerivation("FUNCDEF -> FUNCHEAD FUNCBODY");
    FUNCHEAD();
    FUNCBODY();
}

void Parser::FUNCHEAD()
{
    writeDerivation("FUNCHEAD -> id FUNCHEADTAIL");
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected function identifier", FIRST_FUNCHEADTAIL, FOLLOW_FUNCHEAD);
    FUNCHEADTAIL();
}

void Parser::FUNCHEADTAIL()
{
    if (checkToken(TokenType::ColonColon))
    {
        writeDerivation("FUNCHEADTAIL -> sr id lpar FPARAMS rpar colon RETURNTYPE");
        match(TokenType::ColonColon);
        expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected method identifier after '::'", FIRST_FPARAMS, FOLLOW_FUNCHEADTAIL);
    }
    else
    {
        writeDerivation("FUNCHEADTAIL -> lpar FPARAMS rpar colon RETURNTYPE");
    }

    expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' in function header", FIRST_FPARAMS, FOLLOW_FUNCHEADTAIL);
    FPARAMS();
    expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after parameters", FIRST_RETURNTYPE, FOLLOW_FUNCHEADTAIL, true);
    expectWithSkipToFirstOrFollow(TokenType::Colon, "Expected ':' before return type", FIRST_RETURNTYPE, FOLLOW_FUNCHEADTAIL, true);
    RETURNTYPE();
}

void Parser::FUNCBODY()
{
    writeDerivation("FUNCBODY -> LOCALVARS do STATEMENTLIST end");

    LOCALVARS();
    expectWithSkipToFirstOrFollow(TokenType::Do, "Expected 'do' at start of function body", FIRST_STATEMENTLIST, FOLLOW_FUNCBODY);
    STATEMENTLIST();
    expectWithSkipToFirstOrFollow(TokenType::End, "Expected 'end' at end of function body", {}, FOLLOW_FUNCBODY, true);
}

void Parser::VARDECL()
{
    writeDerivation("VARDECL -> TYPE id ARRAYSIZELIST semi");

    TYPE();
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier in variable declaration", FIRST_ARRAYSIZELIST, FOLLOW_VARDECL);
    ARRAYSIZELIST();
    expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after variable declaration", {}, FOLLOW_VARDECL, true);
}

void Parser::MEMBERDECL()
{
    Token *current = lookahead();

    if (!current)
    {
        syntaxError("Expected member declaration");
        return;
    }

    switch (current->type)
    {
        case TokenType::Identifier:
            writeDerivation("MEMBERDECL -> id MEMBERDECLTAIL");
            match(TokenType::Identifier);
            MEMBERDECLTAIL();
            break;

        case TokenType::Integer:
            writeDerivation("MEMBERDECL -> integer id ARRAYSIZELIST semi");
            match(TokenType::Integer);
            expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after 'integer'", FIRST_ARRAYSIZELIST, FOLLOW_MEMBERDECL);
            ARRAYSIZELIST();
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after member declaration", {}, FOLLOW_MEMBERDECL, true);
            break;

        case TokenType::Float:
            writeDerivation("MEMBERDECL -> float id ARRAYSIZELIST semi");
            match(TokenType::Float);
            expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after 'float'", FIRST_ARRAYSIZELIST, FOLLOW_MEMBERDECL);
            ARRAYSIZELIST();
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after member declaration", {}, FOLLOW_MEMBERDECL, true);
            break;

        default:
            syntaxError("Expected type or identifier in member declaration");
            skipErrorsToFirstOrFollow({}, FOLLOW_MEMBERDECL);
            break;
    }
}

void Parser::MEMBERDECLTAIL()
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("MEMBERDECLTAIL -> lpar FPARAMS rpar colon RETURNTYPE semi");
        match(TokenType::OpenPar);
        FPARAMS();
        expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after parameters", FIRST_RETURNTYPE, FOLLOW_MEMBERDECLTAIL, true);
        expectWithSkipToFirstOrFollow(TokenType::Colon, "Expected ':' before return type", FIRST_RETURNTYPE, FOLLOW_MEMBERDECLTAIL, true);
        RETURNTYPE();
        expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after member function declaration", {}, FOLLOW_MEMBERDECLTAIL, true);
    }
    else if (checkToken(TokenType::Identifier))
    {
        writeDerivation("MEMBERDECLTAIL -> id ARRAYSIZELIST semi");
        match(TokenType::Identifier);
        ARRAYSIZELIST();
        expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after member variable declaration", {}, FOLLOW_MEMBERDECLTAIL, true);
    }
    else
    {
        syntaxError("Expected variable or function declaration");
        skipErrorsToFirstOrFollow({}, FOLLOW_MEMBERDECLTAIL);
    }
}

void Parser::TYPE()
{
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Integer, "TYPE -> integer"},
        {TokenType::Float, "TYPE -> float"},
        {TokenType::Identifier, "TYPE -> id"}
    }, "Expected type", {}, FOLLOW_TYPE);
}

void Parser::RETURNTYPE()
{
    if (checkToken(TokenType::Void))
    {
        writeDerivation("RETURNTYPE -> void");
        match(TokenType::Void);
    }
    else
    {
        writeDerivation("RETURNTYPE -> TYPE");
        TYPE();
    }
}

void Parser::ARRAYSIZE()
{
    writeDerivation("ARRAYSIZE -> lsqbr ARRAYSIZEBODY");
    expectWithSkipToFirstOrFollow(TokenType::OpenSqBr, "Expected '['", FIRST_ARRAYSIZEBODY, FOLLOW_ARRAYSIZE);
    ARRAYSIZEBODY();
}

void Parser::ARRAYSIZEBODY()
{
    if (checkToken(TokenType::IntNum))
    {
        writeDerivation("ARRAYSIZEBODY -> intlit rsqbr");
        match(TokenType::IntNum);
    }
    else
    {
        writeDerivation("ARRAYSIZEBODY -> rsqbr");
    }

    expectWithSkipToFirstOrFollow(TokenType::CloseSqBr, "Expected ']'", {}, FOLLOW_ARRAYSIZEBODY);
}

void Parser::FPARAMS()
{
    if (!checkOneOf({TokenType::Integer, TokenType::Float, TokenType::Identifier}))
    {
        writeDerivation("FPARAMS -> EPSILON");
        return;
    }

    writeDerivation("FPARAMS -> TYPE id ARRAYSIZELIST FPARAMSLIST");
    TYPE();
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected parameter identifier", FIRST_ARRAYSIZELIST, FOLLOW_FPARAMS);
    ARRAYSIZELIST();
    FPARAMSLIST();
}

void Parser::FPARAMSTAIL()
{
    writeDerivation("FPARAMSTAIL -> comma TYPE id ARRAYSIZELIST");
    expectWithSkipToFirstOrFollow(TokenType::Comma, "Expected ','", FIRST_TYPE, FOLLOW_FPARAMSTAIL);
    TYPE();
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected parameter identifier", FIRST_ARRAYSIZELIST, FOLLOW_FPARAMSTAIL);
    ARRAYSIZELIST();
}

void Parser::APARAMS()
{
    if (!checkOneOf({TokenType::IntNum, TokenType::FloatNum, TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::Minus, TokenType::Not}))
    {
        writeDerivation("APARAMS -> EPSILON");
        return;
    }

    writeDerivation("APARAMS -> EXPR APARAMSLIST");
    EXPR();
    APARAMSLIST();
}

void Parser::APARAMSTAIL()
{
    writeDerivation("APARAMSTAIL -> comma EXPR");
    expectWithSkipToFirstOrFollow(TokenType::Comma, "Expected ','", FIRST_EXPR, FOLLOW_APARAMSTAIL);
    EXPR();
}

void Parser::STATEMENT()
{
    Token *current = lookahead();

    if (!current)
    {
        syntaxError("Expected statement");
        return;
    }

    switch (current->type)
    {
        case TokenType::Identifier:
            writeDerivation("STATEMENT -> id IDSTATEMENT");
            match(TokenType::Identifier);
            IDSTATEMENT();
            break;

        case TokenType::If:
            writeDerivation("STATEMENT -> if lpar RELEXPR rpar then STATBLOCK else STATBLOCK semi");
            match(TokenType::If);
            expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' after 'if'", FIRST_RELEXPR, FOLLOW_STATEMENT);
            RELEXPR();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after condition", FIRST_STATBLOCK, FOLLOW_STATEMENT, true);
            expectWithSkipToFirstOrFollow(TokenType::Then, "Expected 'then'", FIRST_STATBLOCK, FOLLOW_STATEMENT, true);
            STATBLOCK();
            expectWithSkipToFirstOrFollow(TokenType::Else, "Expected 'else'", FIRST_STATBLOCK, FOLLOW_STATEMENT, true);
            STATBLOCK();
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after if statement", {}, FOLLOW_STATEMENT, true);
            break;

        case TokenType::While:
            writeDerivation("STATEMENT -> while lpar RELEXPR rpar STATBLOCK semi");
            match(TokenType::While);
            expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' after 'while'", FIRST_RELEXPR, FOLLOW_STATEMENT);
            RELEXPR();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after condition", FIRST_STATBLOCK, FOLLOW_STATEMENT, true);
            STATBLOCK();
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after while statement", {}, FOLLOW_STATEMENT, true);
            break;

        case TokenType::Read:
            writeDerivation("STATEMENT -> read lpar VARIABLE rpar semi");
            match(TokenType::Read);
            expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' after 'read'", FIRST_VARIABLE, FOLLOW_STATEMENT);
            VARIABLE();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after variable", {}, FOLLOW_STATEMENT, true);
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after read statement", {}, FOLLOW_STATEMENT, true);
            break;

        case TokenType::Write:
            writeDerivation("STATEMENT -> write lpar EXPR rpar semi");
            match(TokenType::Write);
            expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' after 'write'", FIRST_EXPR, FOLLOW_STATEMENT);
            EXPR();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after expression", {}, FOLLOW_STATEMENT, true);
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after write statement", {}, FOLLOW_STATEMENT, true);
            break;

        case TokenType::Return:
            writeDerivation("STATEMENT -> return lpar EXPR rpar semi");
            match(TokenType::Return);
            expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' after 'return'", FIRST_EXPR, FOLLOW_STATEMENT);
            EXPR();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after expression", {}, FOLLOW_STATEMENT, true);
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after return statement", {}, FOLLOW_STATEMENT, true);
            break;

        default:
            syntaxError("Expected statement");
            skipErrorsToFirstOrFollow({}, FOLLOW_STATEMENT);
            break;
    }
}

void Parser::IDSTATEMENT()
{
    writeDerivation("IDSTATEMENT -> INDICELIST IDSTATEMENTTAIL");
    INDICELIST();
    IDSTATEMENTTAIL();
}

void Parser::IDSTATEMENTTAIL()
{
    Token *current = lookahead();

    if (!current)
    {
        syntaxError("Expected assignment, function call, or member access");
        return;
    }

    switch (current->type)
    {
        case TokenType::Assign:
            writeDerivation("IDSTATEMENTTAIL -> assign EXPR semi");
            match(TokenType::Assign);
            EXPR();
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after assignment", {}, FOLLOW_IDSTATEMENTTAIL, true);
            break;

        case TokenType::OpenPar:
            writeDerivation("IDSTATEMENTTAIL -> lpar APARAMS rpar CALLORSCHAIN");
            match(TokenType::OpenPar);
            APARAMS();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after arguments", FIRST_CALLORSCHAIN, FOLLOW_IDSTATEMENTTAIL, true);
            CALLORSCHAIN();
            break;

        case TokenType::Dot:
            writeDerivation("IDSTATEMENTTAIL -> dot id IDSTATEMENT");
            match(TokenType::Dot);
            expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after '.'", FIRST_IDSTATEMENT, FOLLOW_IDSTATEMENTTAIL);
            IDSTATEMENT();
            break;

        default:
            syntaxError("Expected '=', '(', or '.' after identifier", true);
            skipErrorsToFirstOrFollow({}, FOLLOW_IDSTATEMENTTAIL);
            break;
    }
}

void Parser::CALLORSCHAIN()
{
    if (checkToken(TokenType::Semi))
    {
        writeDerivation("CALLORSCHAIN -> semi");
        match(TokenType::Semi);
    }
    else if (checkToken(TokenType::Dot))
    {
        writeDerivation("CALLORSCHAIN -> dot id IDSTATEMENT");
        match(TokenType::Dot);
        expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after '.'", FIRST_IDSTATEMENT, FOLLOW_CALLORSCHAIN);
        IDSTATEMENT();
    }
    else
    {
        syntaxError("Expected ';' or '.' after function call", true);
        skipErrorsToFirstOrFollow({}, FOLLOW_CALLORSCHAIN);
    }
}

void Parser::CHAINPART()
{
    writeDerivation("CHAINPART -> INDICELIST IDSTATEMENTTAIL");
    INDICELIST();
    IDSTATEMENTTAIL();
}

void Parser::STATBLOCK()
{
    Token *current = lookahead();

    if (!current)
    {
        writeDerivation("STATBLOCK -> EPSILON");
        return;
    }

    switch (current->type)
    {
        case TokenType::Do:
            writeDerivation("STATBLOCK -> do STATBLOCKLIST end");
            match(TokenType::Do);
            STATBLOCKLIST();
            expectWithSkipToFirstOrFollow(TokenType::End, "Expected 'end' after statement block", {}, FOLLOW_STATBLOCK, true);
            break;

        case TokenType::If:
        case TokenType::While:
        case TokenType::Read:
        case TokenType::Write:
        case TokenType::Return:
        case TokenType::Identifier:
            writeDerivation("STATBLOCK -> STATEMENT");
            STATEMENT();
            break;

        default:
            writeDerivation("STATBLOCK -> EPSILON");
            break;
    }
}

void Parser::EXPR()
{
    writeDerivation("EXPR -> ARITHEXPR EXPRTAIL");
    ARITHEXPR();
    EXPRTAIL();
}

void Parser::EXPRTAIL()
{
    if (checkOneOf({TokenType::Eq, TokenType::NotEq, TokenType::Lt, TokenType::Gt, TokenType::Leq, TokenType::Geq}))
    {
        writeDerivation("EXPRTAIL -> RELOP ARITHEXPR");
        RELOP();
        ARITHEXPR();
    }
    else
    {
        writeDerivation("EXPRTAIL -> EPSILON");
    }
}

void Parser::RELEXPR()
{
    writeDerivation("RELEXPR -> ARITHEXPR RELOP ARITHEXPR");
    ARITHEXPR();
    RELOP();
    ARITHEXPR();
}

void Parser::ARITHEXPR()
{
    writeDerivation("ARITHEXPR -> TERM ARITHEXPRTAIL");
    TERM();
    ARITHEXPRTAIL();
}

void Parser::TERM()
{
    writeDerivation("TERM -> FACTOR TERMTAIL");
    FACTOR();
    TERMTAIL();
}

void Parser::FACTOR()
{
    Token *current = lookahead();

    if (!current)
    {
        syntaxError("Expected factor");
        return;
    }

    switch (current->type)
    {
        case TokenType::Identifier:
            writeDerivation("FACTOR -> id FACTORTAIL CHAINEDCALLS");
            match(TokenType::Identifier);
            FACTORTAIL();
            CHAINEDCALLS();
            break;

        case TokenType::IntNum:
            writeDerivation("FACTOR -> intlit");
            match(TokenType::IntNum);
            break;

        case TokenType::FloatNum:
            writeDerivation("FACTOR -> floatlit");
            match(TokenType::FloatNum);
            break;

        case TokenType::OpenPar:
            writeDerivation("FACTOR -> lpar ARITHEXPR rpar");
            match(TokenType::OpenPar);
            ARITHEXPR();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after expression", {}, FOLLOW_FACTOR);
            break;

        case TokenType::Not:
            writeDerivation("FACTOR -> not FACTOR");
            match(TokenType::Not);
            FACTOR();
            break;

        case TokenType::Plus:
        case TokenType::Minus:
            writeDerivation("FACTOR -> SIGN FACTOR");
            SIGN();
            FACTOR();
            break;

        default:
            syntaxError("Expected factor");
            skipErrorsToFirstOrFollow({}, FOLLOW_FACTOR);
            break;
    }
}

void Parser::FACTORTAIL()
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("FACTORTAIL -> lpar APARAMS rpar");
        match(TokenType::OpenPar);
        APARAMS();
        expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after arguments", {}, FOLLOW_FACTORTAIL, true);
    }
    else
    {
        writeDerivation("FACTORTAIL -> INDICELIST");
        INDICELIST();
    }
}

void Parser::VARIABLE()
{
    writeDerivation("VARIABLE -> id VARIABLETAIL");
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier", FIRST_VARIABLETAIL, FOLLOW_VARIABLE);
    VARIABLETAIL();
}

void Parser::VARIABLETAIL()
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("VARIABLETAIL -> lpar APARAMS rpar VARDOTID");
        match(TokenType::OpenPar);
        APARAMS();
        expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after arguments", FIRST_VARDOTID, FOLLOW_VARIABLETAIL, true);
        VARDOTID();
    }
    else
    {
        writeDerivation("VARIABLETAIL -> INDICELIST DOTCHAIN");
        INDICELIST();
        DOTCHAIN();
    }
}

void Parser::VARDOTID()
{
    writeDerivation("VARDOTID -> dot id VARDOTIDTAIL");
    expectWithSkipToFirstOrFollow(TokenType::Dot, "Expected '.'", FIRST_VARDOTIDTAIL, FOLLOW_VARDOTID, true);
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after '.'", FIRST_VARDOTIDTAIL, FOLLOW_VARDOTID);
    VARDOTIDTAIL();
}

void Parser::VARDOTIDTAIL()
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("VARDOTIDTAIL -> lpar APARAMS rpar VARDOTID");
        match(TokenType::OpenPar);
        APARAMS();
        expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after arguments", FIRST_VARDOTID, FOLLOW_VARDOTIDTAIL);
        VARDOTID();
    }
    else
    {
        writeDerivation("VARDOTIDTAIL -> INDICELIST");
        INDICELIST();
    }
}

void Parser::IDNEST()
{
    writeDerivation("IDNEST -> dot id FACTORTAIL");
    expectWithSkipToFirstOrFollow(TokenType::Dot, "Expected '.'", FIRST_FACTORTAIL, FOLLOW_IDNEST, true);
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after '.'", FIRST_FACTORTAIL, FOLLOW_IDNEST);
    FACTORTAIL();
}

void Parser::INDICE()
{
    writeDerivation("INDICE -> lsqbr ARITHEXPR rsqbr");
    expectWithSkipToFirstOrFollow(TokenType::OpenSqBr, "Expected '['", FIRST_ARITHEXPR, FOLLOW_INDICE);
    ARITHEXPR();
    expectWithSkipToFirstOrFollow(TokenType::CloseSqBr, "Expected ']'", {}, FOLLOW_INDICE);
}

void Parser::VISIBILITY()
{
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Public, "VISIBILITY -> public"},
        {TokenType::Private, "VISIBILITY -> private"}
    }, "Expected 'public' or 'private'", {}, FOLLOW_VISIBILITY);
}

void Parser::SIGN()
{
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Plus, "SIGN -> plus"},
        {TokenType::Minus, "SIGN -> minus"}
    }, "Expected '+' or '-'", {}, FOLLOW_SIGN);
}

void Parser::ADDOP()
{
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Plus, "ADDOP -> plus"},
        {TokenType::Minus, "ADDOP -> minus"},
        {TokenType::Or, "ADDOP -> or"}
    }, "Expected '+', '-', or 'or'", {}, FOLLOW_ADDOP);
}

void Parser::MULTOP()
{
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Mult, "MULTOP -> mult"},
        {TokenType::Div, "MULTOP -> div"},
        {TokenType::And, "MULTOP -> and"}
    }, "Expected '*', '/', or 'and'", {}, FOLLOW_MULTOP);
}

void Parser::RELOP()
{
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Eq, "RELOP -> eq"},
        {TokenType::NotEq, "RELOP -> neq"},
        {TokenType::Lt, "RELOP -> lt"},
        {TokenType::Gt, "RELOP -> gt"},
        {TokenType::Leq, "RELOP -> leq"},
        {TokenType::Geq, "RELOP -> geq"}
    }, "Expected relational operator", {}, FOLLOW_RELOP);
}

void Parser::INHERITCLAUSE()
{
    if (checkToken(TokenType::Inherits))
    {
        writeDerivation("INHERITCLAUSE -> inherits id INHERITLIST");
        match(TokenType::Inherits);
        expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after 'inherits'", FIRST_INHERITLIST, FOLLOW_INHERITCLAUSE);
        INHERITLIST();
    }
    else
    {
        writeDerivation("INHERITCLAUSE -> EPSILON");
    }
}

void Parser::LOCALVARS()
{
    if (checkToken(TokenType::Local))
    {
        writeDerivation("LOCALVARS -> local VARDECLLIST");
        match(TokenType::Local);
        VARDECLLIST();
    }
    else
    {
        writeDerivation("LOCALVARS -> EPSILON");
    }
}

void Parser::CLASSDECLLIST()
{
    parseList(TokenType::Class, "CLASSDECLLIST -> EPSILON", "CLASSDECLLIST -> CLASSDECL CLASSDECLLIST", [this]() { CLASSDECL(); });
}

void Parser::FUNCDEFLIST()
{
    parseList(TokenType::Identifier, "FUNCDEFLIST -> EPSILON", "FUNCDEFLIST -> FUNCDEF FUNCDEFLIST", [this]() { FUNCDEF(); });
}

void Parser::MEMBERDECLLIST()
{
    parseListMultiToken(
        {TokenType::Public, TokenType::Private},
        "MEMBERDECLLIST -> EPSILON", "MEMBERDECLLIST -> VISIBILITY MEMBERDECL MEMBERDECLLIST",
        [this]() {
            VISIBILITY();
            MEMBERDECL();
        }
    );
}

void Parser::INHERITLIST()
{
    parseList(
        TokenType::Comma,
        "INHERITLIST -> EPSILON",
        "INHERITLIST -> comma id INHERITLIST",
        [this]() {
            match(TokenType::Comma);
            expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after ','", FIRST_INHERITLIST, FOLLOW_INHERITLIST, true);
        }
    );
}

void Parser::VARDECLLIST()
{
    parseListMultiToken(
        {TokenType::Integer, TokenType::Float, TokenType::Identifier},
        "VARDECLLIST -> EPSILON",
        "VARDECLLIST -> VARDECL VARDECLLIST",
        [this]() { VARDECL(); }
    );
}

void Parser::ARRAYSIZELIST()
{
    parseList(TokenType::OpenSqBr, "ARRAYSIZELIST -> EPSILON", "ARRAYSIZELIST -> ARRAYSIZE ARRAYSIZELIST", [this]() { ARRAYSIZE(); });
}

void Parser::FPARAMSLIST()
{
    parseList(TokenType::Comma, "FPARAMSLIST -> EPSILON", "FPARAMSLIST -> FPARAMSTAIL FPARAMSLIST", [this]() { FPARAMSTAIL(); });
}

void Parser::APARAMSLIST()
{
    parseList(TokenType::Comma, "APARAMSLIST -> EPSILON", "APARAMSLIST -> APARAMSTAIL APARAMSLIST", [this]() { APARAMSTAIL(); });
}

void Parser::STATEMENTLIST()
{
    parseListMultiToken(
        {TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier},
        "STATEMENTLIST -> EPSILON",
        "STATEMENTLIST -> STATEMENT STATEMENTLIST",
        [this]() { STATEMENT(); }
    );
}

void Parser::STATBLOCKLIST()
{
    parseListMultiToken(
        {TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier},
        "STATBLOCKLIST -> EPSILON",
        "STATBLOCKLIST -> STATEMENT STATBLOCKLIST",
        [this]() { STATEMENT(); }
    );
}

void Parser::INDICELIST()
{
    parseList(TokenType::OpenSqBr, "INDICELIST -> EPSILON", "INDICELIST -> INDICE INDICELIST", [this]() { INDICE(); });
}

void Parser::CHAINEDCALLS()
{
    parseList(TokenType::Dot, "CHAINEDCALLS -> EPSILON", "CHAINEDCALLS -> IDNEST CHAINEDCALLS", [this]() { IDNEST(); });
}

void Parser::DOTCHAIN()
{
    parseList(TokenType::Dot, "DOTCHAIN -> EPSILON", "DOTCHAIN -> VARDOTID DOTCHAIN", [this]() { VARDOTID(); });
}

void Parser::ARITHEXPRTAIL()
{
    parseListMultiToken(
        {TokenType::Plus, TokenType::Minus, TokenType::Or},
        "ARITHEXPRTAIL -> EPSILON",
        "ARITHEXPRTAIL -> ADDOP TERM ARITHEXPRTAIL",
        [this]() {
            ADDOP();
            TERM();
        }
    );
}

void Parser::TERMTAIL()
{
    parseListMultiToken(
        {TokenType::Mult, TokenType::Div, TokenType::And},
        "TERMTAIL -> EPSILON",
        "TERMTAIL -> MULTOP FACTOR TERMTAIL",
        [this]() {
            MULTOP();
            FACTOR();
        }
    );
}
