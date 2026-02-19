#include "Parser.hpp"
#include <string_view>
#include <TokenHelpers.hpp>
#include "ASTNode.hpp"
#include "Arena.hpp"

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

Parser::Parser(Lexer &lexer, Arena &arena, const std::string &outBase, bool shouldLogDerivation, bool shouldLogErrors, std::shared_ptr<std::vector<std::string>> errorList)
    : lexer_(lexer), arena_(arena), astRoot_(nullptr), previous_(nullptr), next_(nullptr), hasError_(false), shouldLogDerivation_(shouldLogDerivation), shouldLogErrors_(shouldLogErrors), errorList_(errorList)
{
    if (shouldLogDerivation_)
        derivation_.open(outBase + ".outderivation");
    if (shouldLogErrors_)
        errors_.open(outBase + ".outsyntaxerrors");
}

void Parser::parse()
{
    astRoot_ = START();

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

ASTNode *Parser::START()
{
    writeDerivation("START -> PROGRAM eof");
    return PROGRAM();
}

ASTNode *Parser::PROGRAM()
{
    writeDerivation("PROGRAM -> CLASSDECLLIST FUNCDEFLIST main FUNCBODY");

    auto *prog = make<ProgNode>(CLASSDECLLIST(), FUNCDEFLIST());

    expectWithSkipToFirstOrFollow(TokenType::Main, "Expected 'main'", FIRST_FUNCBODY, FOLLOW_PROGRAM);
    prog->addChild(FUNCBODY());

    return prog;
}

ASTNode *Parser::CLASSDECL()
{
    writeDerivation("CLASSDECL -> class id INHERITCLAUSE lcubr MEMBERDECLLIST rcubr semi");

    if (!match(TokenType::Class))
    {
        syntaxError("Expected 'class'");
        skipErrorsToFirstOrFollow({}, FOLLOW_CLASSDECL);
        return nullptr;
    }

    auto *classNode = makeNode<ClassNode>();

    Token *idToken = lookahead();
    if (expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected class identifier", FIRST_INHERITCLAUSE, FOLLOW_CLASSDECL))
    {
        classNode->addChild(makeWithData<IdNode>(idToken->lexeme, idToken->length));
    }

    INHERITCLAUSE();
    expectWithSkipToFirstOrFollow(TokenType::OpenCubr, "Expected '{' after class declaration", FIRST_MEMBERDECLLIST, FOLLOW_CLASSDECL);
    auto *members = MEMBERDECLLIST();
    if (members)
    {
        for (auto *child : members->getChildren())
        {
            classNode->addChild(child);
        }
    }
    expectWithSkipToFirstOrFollow(TokenType::CloseCubr, "Expected '}' after class members", {}, FOLLOW_CLASSDECL, true);
    expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after class declaration", {}, FOLLOW_CLASSDECL, true);

    return classNode;
}

ASTNode *Parser::FUNCDEF()
{
    writeDerivation("FUNCDEF -> FUNCHEAD FUNCBODY");
    auto *funcDef = makeNode<FuncDefNode>();

    auto *head = FUNCHEAD();
    if (head)
    {
        for (auto *child : head->getChildren())
        {
            funcDef->addChild(child);
        }
    }

    auto *body = FUNCBODY();
    if (body)
    {
        funcDef->addChild(body);
    }

    return funcDef;
}

ASTNode *Parser::FUNCHEAD()
{
    writeDerivation("FUNCHEAD -> id FUNCHEADTAIL");

    Token *idToken = lookahead();
    auto *container = makeNode<ParamListNode>();

    if (expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected function identifier", FIRST_FUNCHEADTAIL, FOLLOW_FUNCHEAD))
    {
        auto *returnType = makeNode<TypeNode>();
        auto *funcName = makeWithData<IdNode>(idToken->lexeme, idToken->length);

        auto *params = FUNCHEADTAIL();

        container->addChild(returnType);
        container->addChild(funcName);
        if (params)
        {
            container->addChild(params);
        }
    }

    return container;
}

ASTNode *Parser::FUNCHEADTAIL()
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
    auto *params = FPARAMS();
    expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after parameters", FIRST_RETURNTYPE, FOLLOW_FUNCHEADTAIL, true);
    expectWithSkipToFirstOrFollow(TokenType::Colon, "Expected ':' before return type", FIRST_RETURNTYPE, FOLLOW_FUNCHEADTAIL, true);
    RETURNTYPE();

    return params;
}

ASTNode *Parser::FUNCBODY()
{
    writeDerivation("FUNCBODY -> LOCALVARS do STATEMENTLIST end");

    auto *statBlock = makeNode<StatBlockNode>();

    auto *localVars = LOCALVARS();
    if (localVars)
    {
        for (auto *child : localVars->getChildren())
        {
            statBlock->addChild(child);
        }
    }

    expectWithSkipToFirstOrFollow(TokenType::Do, "Expected 'do' at start of function body", FIRST_STATEMENTLIST, FOLLOW_FUNCBODY);

    auto *statements = STATEMENTLIST();
    if (statements)
    {
        for (auto *child : statements->getChildren())
        {
            statBlock->addChild(child);
        }
    }

    expectWithSkipToFirstOrFollow(TokenType::End, "Expected 'end' at end of function body", {}, FOLLOW_FUNCBODY, true);

    return statBlock;
}

ASTNode *Parser::VARDECL()
{
    writeDerivation("VARDECL -> TYPE id ARRAYSIZELIST semi");

    auto *varDecl = makeNode<VarDeclNode>();

    auto *typeNode = TYPE();
    varDecl->addChild(typeNode);

    Token *idToken = lookahead();
    if (expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier in variable declaration", FIRST_ARRAYSIZELIST, FOLLOW_VARDECL))
    {
        varDecl->addChild(makeWithData<IdNode>(idToken->lexeme, idToken->length));
    }

    auto *dimList = ARRAYSIZELIST();
    varDecl->addChild(dimList);

    expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after variable declaration", {}, FOLLOW_VARDECL, true);

    return varDecl;
}

ASTNode *Parser::MEMBERDECL()
{
    Token *current = lookahead();

    if (!current)
    {
        syntaxError("Expected member declaration");
        return nullptr;
    }

    switch (current->type)
    {
        case TokenType::Identifier:
            writeDerivation("MEMBERDECL -> id MEMBERDECLTAIL");
            match(TokenType::Identifier);
            return MEMBERDECLTAIL(current);

        case TokenType::Integer:
        {
            writeDerivation("MEMBERDECL -> integer id ARRAYSIZELIST semi");
            Token *typeToken = current;
            match(TokenType::Integer);
            Token *idToken = lookahead();
            expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after 'integer'", FIRST_ARRAYSIZELIST, FOLLOW_MEMBERDECL);
            auto *dimList = ARRAYSIZELIST();
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after member declaration", {}, FOLLOW_MEMBERDECL, true);
            return make<VarDeclNode>(makeWithData<TypeNode>(typeToken->lexeme, typeToken->length), makeWithData<IdNode>(idToken->lexeme, idToken->length), dimList);
        }

        case TokenType::Float:
        {
            writeDerivation("MEMBERDECL -> float id ARRAYSIZELIST semi");
            Token *typeToken = current;
            match(TokenType::Float);
            Token *idToken = lookahead();
            expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after 'float'", FIRST_ARRAYSIZELIST, FOLLOW_MEMBERDECL);
            auto *dimList = ARRAYSIZELIST();
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after member declaration", {}, FOLLOW_MEMBERDECL, true);
            return make<VarDeclNode>(makeWithData<TypeNode>(typeToken->lexeme, typeToken->length), makeWithData<IdNode>(idToken->lexeme, idToken->length), dimList);
        }

        default:
            syntaxError("Expected type or identifier in member declaration");
            skipErrorsToFirstOrFollow({}, FOLLOW_MEMBERDECL);
            return nullptr;
    }
}

ASTNode *Parser::MEMBERDECLTAIL(Token *typeToken)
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
        return nullptr;
    }
    else if (checkToken(TokenType::Identifier))
    {
        writeDerivation("MEMBERDECLTAIL -> id ARRAYSIZELIST semi");
        Token *idToken = lookahead();
        match(TokenType::Identifier);
        auto *dimList = ARRAYSIZELIST();
        expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after member variable declaration", {}, FOLLOW_MEMBERDECLTAIL, true);
        return make<VarDeclNode>(makeWithData<TypeNode>(typeToken->lexeme, typeToken->length), makeWithData<IdNode>(idToken->lexeme, idToken->length), dimList);
    }
    else
    {
        syntaxError("Expected variable or function declaration");
        skipErrorsToFirstOrFollow({}, FOLLOW_MEMBERDECLTAIL);
        return nullptr;
    }
}

ASTNode *Parser::TYPE()
{
    Token *typeToken = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Integer, "TYPE -> integer"},
        {TokenType::Float, "TYPE -> float"},
        {TokenType::Identifier, "TYPE -> id"}
    }, "Expected type", {}, FOLLOW_TYPE);

    if (typeToken)
    {
        return makeWithData<TypeNode>(typeToken->lexeme, typeToken->length);
    }
    return makeNode<TypeNode>();
}

ASTNode *Parser::RETURNTYPE()
{
    if (checkToken(TokenType::Void))
    {
        writeDerivation("RETURNTYPE -> void");
        Token *voidToken = lookahead();
        match(TokenType::Void);
        return makeWithData<TypeNode>(voidToken->lexeme, voidToken->length);
    }
    else
    {
        writeDerivation("RETURNTYPE -> TYPE");
        return TYPE();
    }
}

ASTNode *Parser::ARRAYSIZE()
{
    writeDerivation("ARRAYSIZE -> lsqbr ARRAYSIZEBODY");
    expectWithSkipToFirstOrFollow(TokenType::OpenSqBr, "Expected '['", FIRST_ARRAYSIZEBODY, FOLLOW_ARRAYSIZE);
    return ARRAYSIZEBODY();
}

ASTNode *Parser::ARRAYSIZEBODY()
{
    if (checkToken(TokenType::IntNum))
    {
        writeDerivation("ARRAYSIZEBODY -> intlit rsqbr");
        Token *sizeToken = lookahead();
        match(TokenType::IntNum);
        expectWithSkipToFirstOrFollow(TokenType::CloseSqBr, "Expected ']'", {}, FOLLOW_ARRAYSIZEBODY);
        return makeWithData<DimNode>(sizeToken->lexeme, sizeToken->length);
    }
    else
    {
        writeDerivation("ARRAYSIZEBODY -> rsqbr");
        expectWithSkipToFirstOrFollow(TokenType::CloseSqBr, "Expected ']'", {}, FOLLOW_ARRAYSIZEBODY);
        return makeNode<DimNode>();
    }
}

ASTNode *Parser::FPARAMS()
{
    auto *paramList = makeNode<ParamListNode>();

    if (!checkOneOf({TokenType::Integer, TokenType::Float, TokenType::Identifier}))
    {
        writeDerivation("FPARAMS -> EPSILON");
        return paramList;
    }

    writeDerivation("FPARAMS -> TYPE id ARRAYSIZELIST FPARAMSLIST");

    auto *varDecl = makeNode<VarDeclNode>();

    auto *typeNode = TYPE();
    varDecl->addChild(typeNode);

    Token *idToken = lookahead();
    if (expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected parameter identifier", FIRST_ARRAYSIZELIST, FOLLOW_FPARAMS))
    {
        varDecl->addChild(makeWithData<IdNode>(idToken->lexeme, idToken->length));
    }

    auto *dimList = ARRAYSIZELIST();
    varDecl->addChild(dimList);

    paramList->addChild(varDecl);

    auto *rest = FPARAMSLIST();
    if (rest)
    {
        for (auto *child : rest->getChildren())
        {
            paramList->addChild(child);
        }
    }

    return paramList;
}

ASTNode *Parser::FPARAMSTAIL()
{
    writeDerivation("FPARAMSTAIL -> comma TYPE id ARRAYSIZELIST");
    expectWithSkipToFirstOrFollow(TokenType::Comma, "Expected ','", FIRST_TYPE, FOLLOW_FPARAMSTAIL);
    auto *type = TYPE();
    Token *idToken = lookahead();
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected parameter identifier", FIRST_ARRAYSIZELIST, FOLLOW_FPARAMSTAIL);
    auto *dimList = ARRAYSIZELIST();
    return make<VarDeclNode>(type, makeWithData<IdNode>(idToken->lexeme, idToken->length), dimList);
}

ASTNode *Parser::APARAMS()
{
    if (!checkOneOf({TokenType::IntNum, TokenType::FloatNum, TokenType::OpenPar, TokenType::Identifier, TokenType::Plus, TokenType::Minus, TokenType::Not}))
    {
        writeDerivation("APARAMS -> EPSILON");
        return nullptr;
    }

    writeDerivation("APARAMS -> EXPR APARAMSLIST");
    auto *expr = EXPR();
    auto *restArgs = APARAMSLIST();
    if (restArgs)
    {
        restArgs->addChild(expr);
        return restArgs;
    }
    return expr;
}

ASTNode *Parser::APARAMSTAIL()
{
    writeDerivation("APARAMSTAIL -> comma EXPR");
    expectWithSkipToFirstOrFollow(TokenType::Comma, "Expected ','", FIRST_EXPR, FOLLOW_APARAMSTAIL);
    return EXPR();
}

ASTNode *Parser::STATEMENT()
{
    Token *current = lookahead();

    if (!current)
    {
        syntaxError("Expected statement");
        return nullptr;
    }

    switch (current->type)
    {
        case TokenType::Identifier:
        {
            writeDerivation("STATEMENT -> id IDSTATEMENT");
            Token *idToken = current;
            match(TokenType::Identifier);
            auto *idStatement = IDSTATEMENT();
            if (idStatement)
            {
                auto &children = const_cast<std::vector<ASTNode*>&>(idStatement->getChildren());
                if (!children.empty())
                {
                    ASTNode *indexList = children.back();
                    if (indexList && indexList->getType() == ASTNodeType::IndexList)
                    {
                        auto *idNode = makeWithData<IdNode>(idToken->lexeme, idToken->length);
                        auto &indexChildren = const_cast<std::vector<ASTNode*>&>(indexList->getChildren());
                        indexChildren.insert(indexChildren.begin(), idNode);
                    }
                }
            }
            return idStatement;
        }

        case TokenType::If:
        {
            writeDerivation("STATEMENT -> if lpar RELEXPR rpar then STATBLOCK else STATBLOCK semi");
            match(TokenType::If);
            expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' after 'if'", FIRST_RELEXPR, FOLLOW_STATEMENT);
            auto *cond = RELEXPR();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after condition", FIRST_STATBLOCK, FOLLOW_STATEMENT, true);
            expectWithSkipToFirstOrFollow(TokenType::Then, "Expected 'then'", FIRST_STATBLOCK, FOLLOW_STATEMENT, true);
            auto *thenBlock = STATBLOCK();
            expectWithSkipToFirstOrFollow(TokenType::Else, "Expected 'else'", FIRST_STATBLOCK, FOLLOW_STATEMENT, true);
            auto *elseBlock = STATBLOCK();
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after if statement", {}, FOLLOW_STATEMENT, true);
            return make<IfStatNode>(cond, thenBlock, elseBlock);
        }

        case TokenType::While:
        {
            writeDerivation("STATEMENT -> while lpar RELEXPR rpar STATBLOCK semi");
            match(TokenType::While);
            expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' after 'while'", FIRST_RELEXPR, FOLLOW_STATEMENT);
            auto *cond = RELEXPR();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after condition", FIRST_STATBLOCK, FOLLOW_STATEMENT, true);
            auto *body = STATBLOCK();
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after while statement", {}, FOLLOW_STATEMENT, true);
            return make<WhileStatNode>(cond, body);
        }

        case TokenType::Read:
        {
            writeDerivation("STATEMENT -> read lpar VARIABLE rpar semi");
            match(TokenType::Read);
            expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' after 'read'", FIRST_VARIABLE, FOLLOW_STATEMENT);
            auto *var = VARIABLE();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after variable", {}, FOLLOW_STATEMENT, true);
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after read statement", {}, FOLLOW_STATEMENT, true);
            return make<ReadStatNode>(var);
        }

        case TokenType::Write:
        {
            writeDerivation("STATEMENT -> write lpar EXPR rpar semi");
            match(TokenType::Write);
            expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' after 'write'", FIRST_EXPR, FOLLOW_STATEMENT);
            auto *expr = EXPR();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after expression", {}, FOLLOW_STATEMENT, true);
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after write statement", {}, FOLLOW_STATEMENT, true);
            return make<WriteStatNode>(expr);
        }

        case TokenType::Return:
        {
            writeDerivation("STATEMENT -> return lpar EXPR rpar semi");
            match(TokenType::Return);
            expectWithSkipToFirstOrFollow(TokenType::OpenPar, "Expected '(' after 'return'", FIRST_EXPR, FOLLOW_STATEMENT);
            auto *expr = EXPR();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after expression", {}, FOLLOW_STATEMENT, true);
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after return statement", {}, FOLLOW_STATEMENT, true);
            return make<ReturnStatNode>(expr);
        }

        default:
            syntaxError("Expected statement");
            skipErrorsToFirstOrFollow({}, FOLLOW_STATEMENT);
            return nullptr;
    }
}

ASTNode *Parser::IDSTATEMENT()
{
    writeDerivation("IDSTATEMENT -> INDICELIST IDSTATEMENTTAIL");
    auto *indices = INDICELIST();
    auto *tail = IDSTATEMENTTAIL();
    if (tail)
    {
        if (indices)
        {
            tail->addChild(indices);
        }
        return tail;
    }
    return indices;
}

ASTNode *Parser::IDSTATEMENTTAIL()
{
    Token *current = lookahead();

    if (!current)
    {
        syntaxError("Expected assignment, function call, or member access");
        return nullptr;
    }

    switch (current->type)
    {
        case TokenType::Assign:
        {
            writeDerivation("IDSTATEMENTTAIL -> assign EXPR semi");
            match(TokenType::Assign);
            auto *expr = EXPR();
            expectWithSkipToFirstOrFollow(TokenType::Semi, "Expected ';' after assignment", {}, FOLLOW_IDSTATEMENTTAIL, true);
            return make<AssignStatNode>(expr);
        }

        case TokenType::OpenPar:
        {
            writeDerivation("IDSTATEMENTTAIL -> lpar APARAMS rpar CALLORSCHAIN");
            match(TokenType::OpenPar);
            auto *args = APARAMS();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after arguments", FIRST_CALLORSCHAIN, FOLLOW_IDSTATEMENTTAIL, true);
            auto *chain = CALLORSCHAIN();
            auto *funcCall = make<FuncCallNode>(args);
            if (chain)
            {
                chain->addChild(funcCall);
                return chain;
            }
            return funcCall;
        }

        case TokenType::Dot:
        {
            writeDerivation("IDSTATEMENTTAIL -> dot id IDSTATEMENT");
            match(TokenType::Dot);
            Token *idToken = lookahead();
            expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after '.'", FIRST_IDSTATEMENT, FOLLOW_IDSTATEMENTTAIL);
            auto *nextStmt = IDSTATEMENT();
            auto *dotOp = make<DotOpNode>(makeWithData<IdNode>(idToken->lexeme, idToken->length), nextStmt);
            return dotOp;
        }

        default:
            syntaxError("Expected '=', '(', or '.' after identifier", true);
            skipErrorsToFirstOrFollow({}, FOLLOW_IDSTATEMENTTAIL);
            return nullptr;
    }
}

ASTNode *Parser::CALLORSCHAIN()
{
    if (checkToken(TokenType::Semi))
    {
        writeDerivation("CALLORSCHAIN -> semi");
        match(TokenType::Semi);
        return nullptr;
    }
    else if (checkToken(TokenType::Dot))
    {
        writeDerivation("CALLORSCHAIN -> dot id IDSTATEMENT");
        match(TokenType::Dot);
        Token *idToken = lookahead();
        expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after '.'", FIRST_IDSTATEMENT, FOLLOW_CALLORSCHAIN);
        auto *nextStmt = IDSTATEMENT();
        return make<DotOpNode>(makeWithData<IdNode>(idToken->lexeme, idToken->length), nextStmt);
    }
    else
    {
        syntaxError("Expected ';' or '.' after function call", true);
        skipErrorsToFirstOrFollow({}, FOLLOW_CALLORSCHAIN);
        return nullptr;
    }
}

ASTNode *Parser::CHAINPART()
{
    writeDerivation("CHAINPART -> INDICELIST IDSTATEMENTTAIL");
    auto *indices = INDICELIST();
    auto *tail = IDSTATEMENTTAIL();
    if (tail)
    {
        if (indices)
        {
            tail->addChild(indices);
        }
        return tail;
    }
    return indices;
}

ASTNode *Parser::STATBLOCK()
{
    Token *current = lookahead();

    if (!current)
    {
        writeDerivation("STATBLOCK -> EPSILON");
        return nullptr;
    }

    switch (current->type)
    {
        case TokenType::Do:
        {
            writeDerivation("STATBLOCK -> do STATBLOCKLIST end");
            match(TokenType::Do);
            auto *stmtList = STATBLOCKLIST();
            expectWithSkipToFirstOrFollow(TokenType::End, "Expected 'end' after statement block", {}, FOLLOW_STATBLOCK, true);
            return stmtList;
        }

        case TokenType::If:
        case TokenType::While:
        case TokenType::Read:
        case TokenType::Write:
        case TokenType::Return:
        case TokenType::Identifier:
            writeDerivation("STATBLOCK -> STATEMENT");
            return STATEMENT();

        default:
            writeDerivation("STATBLOCK -> EPSILON");
            return nullptr;
    }
}

ASTNode *Parser::EXPR()
{
    writeDerivation("EXPR -> ARITHEXPR EXPRTAIL");
    auto *left = ARITHEXPR();
    auto *op = EXPRTAIL();
    if (op)
    {
        op->addChild(left);
        return op;
    }
    return left;
}

ASTNode *Parser::EXPRTAIL()
{
    if (checkOneOf({TokenType::Eq, TokenType::NotEq, TokenType::Lt, TokenType::Gt, TokenType::Leq, TokenType::Geq}))
    {
        writeDerivation("EXPRTAIL -> RELOP ARITHEXPR");
        auto *op = RELOP();
        auto *right = ARITHEXPR();
        if (op)
        {
            op->addChild(right);
        }
        return op;
    }
    else
    {
        writeDerivation("EXPRTAIL -> EPSILON");
        return nullptr;
    }
}

ASTNode *Parser::RELEXPR()
{
    writeDerivation("RELEXPR -> ARITHEXPR RELOP ARITHEXPR");
    auto *left = ARITHEXPR();
    auto *op = RELOP();
    auto *right = ARITHEXPR();
    return make<RelOpNode>(left, op, right);
}

ASTNode *Parser::ARITHEXPR()
{
    writeDerivation("ARITHEXPR -> TERM ARITHEXPRTAIL");
    auto *term = TERM();
    auto *tail = ARITHEXPRTAIL();
    if (tail)
    {
        tail->addChild(term);
        return tail;
    }
    return term;
}

ASTNode *Parser::TERM()
{
    writeDerivation("TERM -> FACTOR TERMTAIL");
    auto *factor = FACTOR();
    auto *tail = TERMTAIL();
    if (tail)
    {
        tail->addChild(factor);
        return tail;
    }
    return factor;
}

ASTNode *Parser::FACTOR()
{
    Token *current = lookahead();

    if (!current)
    {
        syntaxError("Expected factor");
        return nullptr;
    }

    switch (current->type)
    {
        case TokenType::Identifier:
        {
            writeDerivation("FACTOR -> id FACTORTAIL CHAINEDCALLS");
            Token *idToken = current;
            match(TokenType::Identifier);
            auto *tail = FACTORTAIL();
            auto *chain = CHAINEDCALLS();
            auto *idNode = makeWithData<IdNode>(idToken->lexeme, idToken->length);
            if (tail)
            {
                if (chain)
                {
                    chain->addChild(tail);
                    tail->addChild(idNode);
                    return chain;
                }
                tail->addChild(idNode);
                return tail;
            }
            if (chain)
            {
                chain->addChild(idNode);
                return chain;
            }
            return idNode;
        }

        case TokenType::IntNum:
        {
            writeDerivation("FACTOR -> intlit");
            Token *token = current;
            match(TokenType::IntNum);
            return makeWithData<IntLitNode>(token->lexeme, token->length);
        }

        case TokenType::FloatNum:
        {
            writeDerivation("FACTOR -> floatlit");
            Token *token = current;
            match(TokenType::FloatNum);
            return makeWithData<FloatLitNode>(token->lexeme, token->length);
        }

        case TokenType::OpenPar:
        {
            writeDerivation("FACTOR -> lpar ARITHEXPR rpar");
            match(TokenType::OpenPar);
            auto *expr = ARITHEXPR();
            expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after expression", {}, FOLLOW_FACTOR);
            return expr;
        }

        case TokenType::Not:
        {
            writeDerivation("FACTOR -> not FACTOR");
            match(TokenType::Not);
            auto *factor = FACTOR();
            return make<NotOpNode>(factor);
        }

        case TokenType::Plus:
        case TokenType::Minus:
        {
            writeDerivation("FACTOR -> SIGN FACTOR");
            auto *sign = SIGN();
            auto *factor = FACTOR();
            if (sign)
            {
                sign->addChild(factor);
                return sign;
            }
            return factor;
        }

        default:
            syntaxError("Expected factor");
            skipErrorsToFirstOrFollow({}, FOLLOW_FACTOR);
            return nullptr;
    }
}

ASTNode *Parser::FACTORTAIL()
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("FACTORTAIL -> lpar APARAMS rpar");
        match(TokenType::OpenPar);
        auto *args = APARAMS();
        expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after arguments", {}, FOLLOW_FACTORTAIL, true);
        return make<FuncCallNode>(args);
    }
    else
    {
        writeDerivation("FACTORTAIL -> INDICELIST");
        return INDICELIST();
    }
}

ASTNode *Parser::VARIABLE()
{
    writeDerivation("VARIABLE -> id VARIABLETAIL");
    Token *idToken = lookahead();
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier", FIRST_VARIABLETAIL, FOLLOW_VARIABLE);
    auto *tail = VARIABLETAIL();
    auto *idNode = makeWithData<IdNode>(idToken->lexeme, idToken->length);
    if (tail)
    {
        return make<DataMemberNode>(idNode, tail);
    }
    return idNode;
}

ASTNode *Parser::VARIABLETAIL()
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("VARIABLETAIL -> lpar APARAMS rpar VARDOTID");
        match(TokenType::OpenPar);
        auto *args = APARAMS();
        expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after arguments", FIRST_VARDOTID, FOLLOW_VARIABLETAIL, true);
        auto *dotChain = VARDOTID();
        auto *funcCall = make<FuncCallNode>(args);
        if (dotChain)
        {
            dotChain->addChild(funcCall);
            return dotChain;
        }
        return funcCall;
    }
    else
    {
        writeDerivation("VARIABLETAIL -> INDICELIST DOTCHAIN");
        auto *indices = INDICELIST();
        auto *dotChain = DOTCHAIN();
        if (dotChain)
        {
            if (indices)
            {
                dotChain->addChild(indices);
            }
            return dotChain;
        }
        return indices;
    }
}

ASTNode *Parser::VARDOTID()
{
    writeDerivation("VARDOTID -> dot id VARDOTIDTAIL");
    expectWithSkipToFirstOrFollow(TokenType::Dot, "Expected '.'", FIRST_VARDOTIDTAIL, FOLLOW_VARDOTID, true);
    Token *idToken = lookahead();
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after '.'", FIRST_VARDOTIDTAIL, FOLLOW_VARDOTID);
    auto *tail = VARDOTIDTAIL();
    auto *idNode = makeWithData<IdNode>(idToken->lexeme, idToken->length);
    if (tail)
    {
        return make<DotOpNode>(idNode, tail);
    }
    return idNode;
}

ASTNode *Parser::VARDOTIDTAIL()
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("VARDOTIDTAIL -> lpar APARAMS rpar VARDOTID");
        match(TokenType::OpenPar);
        auto *args = APARAMS();
        expectWithSkipToFirstOrFollow(TokenType::ClosePar, "Expected ')' after arguments", FIRST_VARDOTID, FOLLOW_VARDOTIDTAIL);
        auto *next = VARDOTID();
        auto *funcCall = make<FuncCallNode>(args);
        if (next)
        {
            next->addChild(funcCall);
            return next;
        }
        return funcCall;
    }
    else
    {
        writeDerivation("VARDOTIDTAIL -> INDICELIST");
        return INDICELIST();
    }
}

ASTNode *Parser::IDNEST()
{
    writeDerivation("IDNEST -> dot id FACTORTAIL");
    expectWithSkipToFirstOrFollow(TokenType::Dot, "Expected '.'", FIRST_FACTORTAIL, FOLLOW_IDNEST, true);
    Token *idToken = lookahead();
    expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after '.'", FIRST_FACTORTAIL, FOLLOW_IDNEST);
    auto *tail = FACTORTAIL();
    auto *idNode = makeWithData<IdNode>(idToken->lexeme, idToken->length);
    if (tail)
    {
        return make<DotOpNode>(idNode, tail);
    }
    return idNode;
}

ASTNode *Parser::INDICE()
{
    writeDerivation("INDICE -> lsqbr ARITHEXPR rsqbr");
    expectWithSkipToFirstOrFollow(TokenType::OpenSqBr, "Expected '['", FIRST_ARITHEXPR, FOLLOW_INDICE);
    auto *expr = ARITHEXPR();
    expectWithSkipToFirstOrFollow(TokenType::CloseSqBr, "Expected ']'", {}, FOLLOW_INDICE);
    return make<DimNode>(expr);
}

ASTNode *Parser::VISIBILITY()
{
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Public, "VISIBILITY -> public"},
        {TokenType::Private, "VISIBILITY -> private"}
    }, "Expected 'public' or 'private'", {}, FOLLOW_VISIBILITY);
    return nullptr;
}

ASTNode *Parser::SIGN()
{
    Token *token = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Plus, "SIGN -> plus"},
        {TokenType::Minus, "SIGN -> minus"}
    }, "Expected '+' or '-'", {}, FOLLOW_SIGN);
    return makeWithData<AddOpNode>(token->lexeme, token->length);
}

ASTNode *Parser::ADDOP()
{
    Token *token = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Plus, "ADDOP -> plus"},
        {TokenType::Minus, "ADDOP -> minus"},
        {TokenType::Or, "ADDOP -> or"}
    }, "Expected '+', '-', or 'or'", {}, FOLLOW_ADDOP);
    return makeWithData<AddOpNode>(token->lexeme, token->length);
}

ASTNode *Parser::MULTOP()
{
    Token *token = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Mult, "MULTOP -> mult"},
        {TokenType::Div, "MULTOP -> div"},
        {TokenType::And, "MULTOP -> and"}
    }, "Expected '*', '/', or 'and'", {}, FOLLOW_MULTOP);
    return makeWithData<MultOpNode>(token->lexeme, token->length);
}

ASTNode *Parser::RELOP()
{
    Token *token = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow({
        {TokenType::Eq, "RELOP -> eq"},
        {TokenType::NotEq, "RELOP -> neq"},
        {TokenType::Lt, "RELOP -> lt"},
        {TokenType::Gt, "RELOP -> gt"},
        {TokenType::Leq, "RELOP -> leq"},
        {TokenType::Geq, "RELOP -> geq"}
    }, "Expected relational operator", {}, FOLLOW_RELOP);
    return makeWithData<RelOpNode>(token->lexeme, token->length);
}

ASTNode *Parser::INHERITCLAUSE()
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
    return nullptr;
}

ASTNode *Parser::LOCALVARS()
{
    if (checkToken(TokenType::Local))
    {
        writeDerivation("LOCALVARS -> local VARDECLLIST");
        match(TokenType::Local);
        return VARDECLLIST();
    }
    else
    {
        writeDerivation("LOCALVARS -> EPSILON");
        return nullptr;
    }
}

ASTNode *Parser::CLASSDECLLIST()
{
    auto *list = makeNode<ClassListNode>();
    while (checkToken(TokenType::Class))
    {
        writeDerivation("CLASSDECLLIST -> CLASSDECL CLASSDECLLIST");
        auto *classDecl = CLASSDECL();
        if (classDecl)
        {
            list->addChild(classDecl);
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("CLASSDECLLIST -> EPSILON");
    }
    return list;
}

ASTNode *Parser::FUNCDEFLIST()
{
    auto *list = makeNode<FuncDefListNode>();
    while (checkToken(TokenType::Identifier))
    {
        writeDerivation("FUNCDEFLIST -> FUNCDEF FUNCDEFLIST");
        auto *funcDef = FUNCDEF();
        if (funcDef)
        {
            list->addChild(funcDef);
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("FUNCDEFLIST -> EPSILON");
    }
    return list;
}

ASTNode *Parser::MEMBERDECLLIST()
{
    auto *list = makeNode<ClassNode>();

    while (checkOneOf({TokenType::Public, TokenType::Private}))
    {
        writeDerivation("MEMBERDECLLIST -> VISIBILITY MEMBERDECL MEMBERDECLLIST");
        VISIBILITY();
        auto *memberDecl = MEMBERDECL();
        if (memberDecl)
        {
            list->addChild(memberDecl);
        }
    }

    if (list->getChildren().empty())
    {
        writeDerivation("MEMBERDECLLIST -> EPSILON");
    }

    return list;
}

ASTNode *Parser::INHERITLIST()
{
    auto *list = makeNode<ClassListNode>();
    while (checkToken(TokenType::Comma))
    {
        writeDerivation("INHERITLIST -> comma id INHERITLIST");
        match(TokenType::Comma);
        Token *idToken = lookahead();
        expectWithSkipToFirstOrFollow(TokenType::Identifier, "Expected identifier after ','", FIRST_INHERITLIST, FOLLOW_INHERITLIST, true);
        if (idToken)
        {
            list->addChild(makeWithData<IdNode>(idToken->lexeme, idToken->length));
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("INHERITLIST -> EPSILON");
        return nullptr;
    }
    return list;
}

ASTNode *Parser::VARDECLLIST()
{
    auto *list = makeNode<StatBlockNode>();
    while (checkOneOf({TokenType::Integer, TokenType::Float, TokenType::Identifier}))
    {
        writeDerivation("VARDECLLIST -> VARDECL VARDECLLIST");
        auto *varDecl = VARDECL();
        if (varDecl)
        {
            list->addChild(varDecl);
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("VARDECLLIST -> EPSILON");
    }
    return list;
}

ASTNode *Parser::ARRAYSIZELIST()
{
    auto *dimList = makeNode<DimListNode>();
    while (checkToken(TokenType::OpenSqBr))
    {
        writeDerivation("ARRAYSIZELIST -> ARRAYSIZE ARRAYSIZELIST");
        auto *arraySize = ARRAYSIZE();
        if (arraySize)
        {
            dimList->addChild(arraySize);
        }
    }
    if (dimList->getChildren().empty())
    {
        writeDerivation("ARRAYSIZELIST -> EPSILON");
    }
    return dimList;
}

ASTNode *Parser::FPARAMSLIST()
{
    auto *list = makeNode<ParamListNode>();
    while (checkToken(TokenType::Comma))
    {
        writeDerivation("FPARAMSLIST -> FPARAMSTAIL FPARAMSLIST");
        auto *param = FPARAMSTAIL();
        if (param)
        {
            list->addChild(param);
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("FPARAMSLIST -> EPSILON");
    }
    return list;
}

ASTNode *Parser::APARAMSLIST()
{
    auto *list = makeNode<ParamListNode>();
    while (checkToken(TokenType::Comma))
    {
        writeDerivation("APARAMSLIST -> APARAMSTAIL APARAMSLIST");
        auto *param = APARAMSTAIL();
        if (param)
        {
            list->addChild(param);
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("APARAMSLIST -> EPSILON");
        return nullptr;
    }
    return list;
}

ASTNode *Parser::STATEMENTLIST()
{
    auto *list = makeNode<StatBlockNode>();

    while (checkOneOf({TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier}))
    {
        writeDerivation("STATEMENTLIST -> STATEMENT STATEMENTLIST");
        auto *stmt = STATEMENT();
        if (stmt)
        {
            list->addChild(stmt);
        }
    }

    if (list->getChildren().empty())
    {
        writeDerivation("STATEMENTLIST -> EPSILON");
    }

    return list;
}

ASTNode *Parser::STATBLOCKLIST()
{
    auto *list = makeNode<StatBlockNode>();
    while (checkOneOf({TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier}))
    {
        writeDerivation("STATBLOCKLIST -> STATEMENT STATBLOCKLIST");
        auto *stmt = STATEMENT();
        if (stmt)
        {
            list->addChild(stmt);
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("STATBLOCKLIST -> EPSILON");
    }
    return list;
}

ASTNode *Parser::INDICELIST()
{
    auto *list = makeNode<IndexListNode>();
    while (checkToken(TokenType::OpenSqBr))
    {
        writeDerivation("INDICELIST -> INDICE INDICELIST");
        auto *indice = INDICE();
        if (indice)
        {
            list->addChild(indice);
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("INDICELIST -> EPSILON");
    }
    return list;
}

ASTNode *Parser::CHAINEDCALLS()
{
    auto *list = makeNode<IndexListNode>();
    while (checkToken(TokenType::Dot))
    {
        writeDerivation("CHAINEDCALLS -> IDNEST CHAINEDCALLS");
        auto *idnest = IDNEST();
        if (idnest)
        {
            list->addChild(idnest);
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("CHAINEDCALLS -> EPSILON");
        return nullptr;
    }
    return list;
}

ASTNode *Parser::DOTCHAIN()
{
    auto *list = makeNode<DotOpNode>();
    while (checkToken(TokenType::Dot))
    {
        writeDerivation("DOTCHAIN -> VARDOTID DOTCHAIN");
        auto *dotId = VARDOTID();
        if (dotId)
        {
            list->addChild(dotId);
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("DOTCHAIN -> EPSILON");
        return nullptr;
    }
    return list;
}

ASTNode *Parser::ARITHEXPRTAIL()
{
    if (checkOneOf({TokenType::Plus, TokenType::Minus}))
    {
        writeDerivation("ARITHEXPRTAIL -> ADDOP TERM ARITHEXPRTAIL");
        auto *op = ADDOP();
        auto *term = TERM();
        auto *tail = ARITHEXPRTAIL();
        if (op && term)
        {
            op->addChild(term);
            if (tail)
            {
                op->addChild(tail);
            }
            return op;
        }
    }
    else
    {
        writeDerivation("ARITHEXPRTAIL -> EPSILON");
    }
    return nullptr;
}

ASTNode *Parser::TERMTAIL()
{
    if (checkOneOf({TokenType::Mult, TokenType::Div}))
    {
        writeDerivation("TERMTAIL -> MULTOP FACTOR TERMTAIL");
        auto *op = MULTOP();
        auto *factor = FACTOR();
        auto *tail = TERMTAIL();
        if (op && factor)
        {
            op->addChild(factor);
            if (tail)
            {
                op->addChild(tail);
            }
            return op;
        }
    }
    else
    {
        writeDerivation("TERMTAIL -> EPSILON");
    }
    return nullptr;
}
