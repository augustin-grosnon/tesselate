#include "Parser.hpp"
#include <string_view>
#include <TokenHelpers.hpp>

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

// TODO: update skipErrors to skip until an element of FIRST(LHS) or FOLLOW(LHS) is encountered
// * -> exact rule: "if lookahead is in [FIRST]" or "epsilon is in [FIRST] and lookahead is in [FOLLOW]"
// * -> correspondance table, remembering the currently checked one and we call this version based on the values from the table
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
    expectWithSkip(TokenType::Main, "Expected 'main'", {TokenType::Do, TokenType::Local, TokenType::EndOfFile});
    FUNCBODY();
}

void Parser::CLASSDECL()
{
    writeDerivation("CLASSDECL -> class id INHERITCLAUSE lcubr MEMBERDECLLIST rcubr semi");

    if (!match(TokenType::Class))
    {
        syntaxError("Expected 'class'");
        return;
    }

    expectWithSkip(TokenType::Identifier, "Expected identifier after 'class'", {TokenType::OpenCubr, TokenType::Semi});
    INHERITCLAUSE();
    expectWithSkip(TokenType::OpenCubr, "Expected '{' after class declaration", {TokenType::Public, TokenType::Private, TokenType::CloseCubr}, true);
    MEMBERDECLLIST();
    expectWithSkip(TokenType::CloseCubr, "Expected '}' after class members", {TokenType::Semi});
    expect(TokenType::Semi, "Expected ';' after class declaration", true);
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
    expectWithSkip(TokenType::Identifier, "Expected function identifier", {TokenType::ColonColon, TokenType::OpenPar});
    FUNCHEADTAIL();
}

void Parser::FUNCHEADTAIL()
{
    if (checkToken(TokenType::ColonColon))
    {
        writeDerivation("FUNCHEADTAIL -> sr id lpar FPARAMS rpar colon RETURNTYPE");
        match(TokenType::ColonColon);
        expect(TokenType::Identifier, "Expected method identifier after '::'");
    }
    else
    {
        writeDerivation("FUNCHEADTAIL -> lpar FPARAMS rpar colon RETURNTYPE");
    }

    expectWithSkip(TokenType::OpenPar, "Expected '(' in function header", {TokenType::ClosePar, TokenType::Colon});
    FPARAMS();
    expectWithSkip(TokenType::ClosePar, "Expected ')' after parameters", {TokenType::Colon}, true);
    expectWithSkip(
        TokenType::Colon,
        "Expected ':' before return type",
        {TokenType::Integer, TokenType::Float, TokenType::Void, TokenType::Identifier},
        true
    );
    RETURNTYPE();
}

void Parser::FUNCBODY()
{
    writeDerivation("FUNCBODY -> LOCALVARS do STATEMENTLIST end");

    LOCALVARS();
    expectWithSkip(
        TokenType::Do,
        "Expected 'do' at start of function body",
        {TokenType::If, TokenType::While, TokenType::Read, TokenType::Write, TokenType::Return, TokenType::Identifier, TokenType::End}
    );
    STATEMENTLIST();
    expect(TokenType::End, "Expected 'end' at end of function body", true);
}

void Parser::VARDECL()
{
    writeDerivation("VARDECL -> TYPE id ARRAYSIZELIST semi");

    TYPE();
    expectWithSkip(TokenType::Identifier, "Expected identifier in variable declaration", {TokenType::Semi, TokenType::OpenSqBr});
    ARRAYSIZELIST();
    expect(TokenType::Semi, "Expected ';' after variable declaration", true);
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
            expect(TokenType::Identifier, "Expected identifier after 'integer'");
            ARRAYSIZELIST();
            expect(TokenType::Semi, "Expected ';' after member declaration", true);
            break;

        case TokenType::Float:
            writeDerivation("MEMBERDECL -> float id ARRAYSIZELIST semi");
            match(TokenType::Float);
            expect(TokenType::Identifier, "Expected identifier after 'float'");
            ARRAYSIZELIST();
            expect(TokenType::Semi, "Expected ';' after member declaration", true);
            break;

        default:
            syntaxError("Expected type or identifier in member declaration");
            skipErrors({TokenType::Public, TokenType::Private, TokenType::CloseCubr});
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
        expect(TokenType::ClosePar, "Expected ')' after parameters", true);
        expect(TokenType::Colon, "Expected ':' before return type", true);
        RETURNTYPE();
        expect(TokenType::Semi, "Expected ';' after member function declaration", true);
    }
    else if (checkToken(TokenType::Identifier))
    {
        writeDerivation("MEMBERDECLTAIL -> id ARRAYSIZELIST semi");
        match(TokenType::Identifier);
        ARRAYSIZELIST();
        expect(TokenType::Semi, "Expected ';' after member variable declaration", true);
    }
    else
    {
        writeDerivation("MEMBERDECLTAIL -> ARRAYSIZELIST semi");
        ARRAYSIZELIST();
        expect(TokenType::Semi, "Expected ';' after member variable declaration", true);
    }
}

void Parser::TYPE()
{
    matchTerminalWithDerivation({
        {TokenType::Integer, "TYPE -> integer"},
        {TokenType::Float, "TYPE -> float"},
        {TokenType::Identifier, "TYPE -> id"}
    }, "Expected type");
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

    if (!match(TokenType::OpenSqBr))
    {
        syntaxError("Expected '['");
        return;
    }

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

    if (!match(TokenType::CloseSqBr))
    {
        syntaxError("Expected ']'");
    }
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

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected parameter identifier");
    }

    ARRAYSIZELIST();
    FPARAMSLIST();
}

void Parser::FPARAMSTAIL()
{
    writeDerivation("FPARAMSTAIL -> comma TYPE id ARRAYSIZELIST");

    if (!match(TokenType::Comma))
    {
        syntaxError("Expected ','");
        return;
    }

    TYPE();
    expect(TokenType::Identifier, "Expected parameter identifier");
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

    if (!match(TokenType::Comma))
    {
        syntaxError("Expected ','");
        return;
    }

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
            expect(TokenType::OpenPar, "Expected '(' after 'if'");
            RELEXPR();
            expect(TokenType::ClosePar, "Expected ')' after condition");
            expect(TokenType::Then, "Expected 'then'", true);
            STATBLOCK();
            expect(TokenType::Else, "Expected 'else'", true);
            STATBLOCK();
            expect(TokenType::Semi, "Expected ';' after if statement", true);
            break;

        case TokenType::While:
            writeDerivation("STATEMENT -> while lpar RELEXPR rpar STATBLOCK semi");
            match(TokenType::While);
            expect(TokenType::OpenPar, "Expected '(' after 'while'");
            RELEXPR();
            expect(TokenType::ClosePar, "Expected ')' after condition", true);
            STATBLOCK();
            expect(TokenType::Semi, "Expected ';' after while statement", true);
            break;

        case TokenType::Read:
            writeDerivation("STATEMENT -> read lpar VARIABLE rpar semi");
            match(TokenType::Read);
            expect(TokenType::OpenPar, "Expected '(' after 'read'");
            VARIABLE();
            expect(TokenType::ClosePar, "Expected ')' after variable", true);
            expect(TokenType::Semi, "Expected ';' after read statement", true);
            break;

        case TokenType::Write:
            writeDerivation("STATEMENT -> write lpar EXPR rpar semi");
            match(TokenType::Write);
            expect(TokenType::OpenPar, "Expected '(' after 'write'");
            EXPR();
            expect(TokenType::ClosePar, "Expected ')' after expression", true);
            expect(TokenType::Semi, "Expected ';' after write statement", true);
            break;

        case TokenType::Return:
            writeDerivation("STATEMENT -> return lpar EXPR rpar semi");
            match(TokenType::Return);
            expect(TokenType::OpenPar, "Expected '(' after 'return'");
            EXPR();
            expect(TokenType::ClosePar, "Expected ')' after expression", true);
            expect(TokenType::Semi, "Expected ';' after return statement", true);
            break;

        default:
            syntaxError("Expected statement");
            skipErrors({TokenType::Semi, TokenType::End, TokenType::Else});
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
            expect(TokenType::Semi, "Expected ';' after assignment", true);
            break;

        case TokenType::OpenPar:
            writeDerivation("IDSTATEMENTTAIL -> lpar APARAMS rpar CALLORSCHAIN");
            match(TokenType::OpenPar);
            APARAMS();
            expect(TokenType::ClosePar, "Expected ')' after arguments", true);
            CALLORSCHAIN();
            break;

        case TokenType::Dot:
            writeDerivation("IDSTATEMENTTAIL -> dot id IDSTATEMENT");
            match(TokenType::Dot);
            expect(TokenType::Identifier, "Expected identifier after '.'");
            IDSTATEMENT();
            break;

        default:
            syntaxError("Expected '=', '(', or '.' after identifier", true);
            skipErrors({TokenType::Semi});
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
        expect(TokenType::Identifier, "Expected identifier after '.'");
        IDSTATEMENT();
    }
    else
    {
        syntaxError("Expected ';' or '.' after function call", true);
        skipErrors({TokenType::Semi});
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
            expect(TokenType::End, "Expected 'end' after statement block", true);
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
            expect(TokenType::ClosePar, "Expected ')' after expression");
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
            skipErrors({TokenType::Plus, TokenType::Minus, TokenType::Mult, TokenType::Div, TokenType::Semi, TokenType::ClosePar, TokenType::Comma});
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

        if (!match(TokenType::ClosePar))
        {
            syntaxError("Expected ')' after arguments", true);
        }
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
    expect(TokenType::Identifier, "Expected identifier");
    VARIABLETAIL();
}

void Parser::VARIABLETAIL()
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("VARIABLETAIL -> lpar APARAMS rpar VARDOTID");
        match(TokenType::OpenPar);
        APARAMS();
        expect(TokenType::ClosePar, "Expected ')' after arguments");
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

    if (!match(TokenType::Dot))
    {
        syntaxError("Expected '.'", true);
        return;
    }

    expect(TokenType::Identifier, "Expected identifier after '.'");
    VARDOTIDTAIL();
}

void Parser::VARDOTIDTAIL()
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("VARDOTIDTAIL -> lpar APARAMS rpar VARDOTID");
        match(TokenType::OpenPar);
        APARAMS();
        expect(TokenType::ClosePar, "Expected ')' after arguments");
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

    if (!match(TokenType::Dot))
    {
        syntaxError("Expected '.'", true);
        return;
    }

    expect(TokenType::Identifier, "Expected identifier after '.'");
    FACTORTAIL();
}

void Parser::INDICE()
{
    writeDerivation("INDICE -> lsqbr ARITHEXPR rsqbr");

    if (!match(TokenType::OpenSqBr))
    {
        syntaxError("Expected '['");
        return;
    }

    ARITHEXPR();

    if (!match(TokenType::CloseSqBr))
    {
        syntaxError("Expected ']'");
    }
}

// TODO: check if we properly skip in case of error, supposedly not
void Parser::VISIBILITY()
{
    matchTerminalWithDerivation({
        {TokenType::Public, "VISIBILITY -> public"},
        {TokenType::Private, "VISIBILITY -> private"}
    }, "Expected 'public' or 'private'");
}

void Parser::SIGN()
{
    matchTerminalWithDerivation({
        {TokenType::Plus, "SIGN -> plus"},
        {TokenType::Minus, "SIGN -> minus"}
    }, "Expected '+' or '-'");
}

void Parser::ADDOP()
{
    matchTerminalWithDerivation({
        {TokenType::Plus, "ADDOP -> plus"},
        {TokenType::Minus, "ADDOP -> minus"},
        {TokenType::Or, "ADDOP -> or"}
    }, "Expected '+', '-', or 'or'");
}

void Parser::MULTOP()
{
    matchTerminalWithDerivation({
        {TokenType::Mult, "MULTOP -> mult"},
        {TokenType::Div, "MULTOP -> div"},
        {TokenType::And, "MULTOP -> and"}
    }, "Expected '*', '/', or 'and'");
}

void Parser::RELOP()
{
    matchTerminalWithDerivation({
        {TokenType::Eq, "RELOP -> eq"},
        {TokenType::NotEq, "RELOP -> neq"},
        {TokenType::Lt, "RELOP -> lt"},
        {TokenType::Gt, "RELOP -> gt"},
        {TokenType::Leq, "RELOP -> leq"},
        {TokenType::Geq, "RELOP -> geq"}
    }, "Expected relational operator");
}

void Parser::INHERITCLAUSE()
{
    if (checkToken(TokenType::Inherits))
    {
        writeDerivation("INHERITCLAUSE -> inherits id INHERITLIST");
        match(TokenType::Inherits);
        expect(TokenType::Identifier, "Expected identifier after 'inherits'");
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
            expect(TokenType::Identifier, "Expected identifier after ','", true);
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
