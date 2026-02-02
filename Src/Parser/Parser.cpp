#include "Parser.hpp"
#include <iostream>
#include <string_view>
#include <TokenHelpers.hpp>

Parser::Parser(const std::vector<Token*> &tokens, const std::string &outBase)
    : tokens_(tokens), index_(0), hasError_(false)
{
    derivation_.open(outBase + ".outderivation");
    errors_.open(outBase + ".outsyntaxerrors");
}

void Parser::Parse()
{
    START();

    Token *current = lookahead();
    if (current->type == TokenType::EndOfFile)
    {
        std::clog << "Current token type: END OF FILE" << "\n";
    }
    else
    {
        std::clog << "Current token type: " << tokenTypeToStringView(current ? current->type : TokenType::Unknown).str << "\n";
    }
    if (current && current->type != TokenType::EndOfFile)
    {
        std::clog << "Current is null: " << (current == NULL ? "true" : "false") << "\n";
        syntaxError("Unexpected tokens after end of program");
    }

    derivation_.close();
    errors_.close();
}

Token *Parser::lookahead() const // TODO: check if it would be interesting to pass an error to output in case the match fails
{
    size_t idx = index_;

    while (idx < tokens_.size())
    {
        Token *token = tokens_[idx];
        if (token->type != TokenType::InlineComment &&
            token->type != TokenType::BlockComment)
        {
            return token;
        }
        idx++;
    }

    return tokens_.empty() ? nullptr : tokens_.back();
}

void Parser::skipErrors(const std::initializer_list<TokenType> &syncSet)
{
    Token *current = lookahead();

    while (current && current->type != TokenType::EndOfFile)
    {
        for (TokenType type : syncSet)
        {
            if (current->type == type)
                return;
        }

        index_++;
        current = lookahead();
    }
}

bool Parser::match(TokenType type) // TODO: check if it would be interesting to pass an error to output in case the match fails
{
    Token *current = lookahead();

    if (current && current->type == type)
    {
        while (index_ < tokens_.size() &&
               (tokens_[index_]->type == TokenType::InlineComment ||
                tokens_[index_]->type == TokenType::BlockComment))
        {
            index_++;
        }

        if (index_ < tokens_.size() && tokens_[index_]->type == type)
        {
            index_++;
            return true;
        }
    }

    return false;
}

bool Parser::matchOneOf(const std::initializer_list<TokenType> &types) // TODO: check if it would be interesting to pass an error to output in case the match fails
{
    Token *current = lookahead();

    if (!current)
        return false;

    for (TokenType type : types)
    {
        if (current->type == type)
        {
            match(type);
            return true;
        }
    }

    return false;
}

void Parser::writeDerivation(const std::string &production)
{
    derivation_ << production << "\n";
}

void Parser::syntaxError(const std::string &message)
{
    hasError_ = true;
    Token *current = lookahead();

    if (current)
    {
        std::string_view lexeme(current->lexeme, current->length);
        errors_ << "Syntax error at line " << current->line
                << ": " << message
                << " (found: \"" << lexeme << "\")\n";
    }
    else
    {
        errors_ << "Syntax error: " << message << " (at end of file)\n";
    }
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

    if (!match(TokenType::Main))
    {
        syntaxError("Expected 'main'");
        skipErrors({TokenType::Do, TokenType::Local, TokenType::EndOfFile});
    }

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

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier after 'class'");
        skipErrors({TokenType::OpenCubr, TokenType::Semi});
    }

    INHERITCLAUSE();

    if (!match(TokenType::OpenCubr))
    {
        syntaxError("Expected '{' after class declaration");
        skipErrors({TokenType::Public, TokenType::Private, TokenType::CloseCubr});
    }

    MEMBERDECLLIST();

    if (!match(TokenType::CloseCubr))
    {
        syntaxError("Expected '}' after class members");
        skipErrors({TokenType::Semi});
    }

    if (!match(TokenType::Semi))
    {
        syntaxError("Expected ';' after class declaration");
    }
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

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected function identifier");
        skipErrors({TokenType::ColonColon, TokenType::OpenPar});
    }

    FUNCHEADTAIL();
}

void Parser::FUNCHEADTAIL() // TODO: check if we can update in the grammar to have an underlying element called in both branches instead of this weird unique logic
{
    Token *current = lookahead();

    if (current && current->type == TokenType::ColonColon)
    {
        writeDerivation("FUNCHEADTAIL -> sr id lpar FPARAMS rpar colon RETURNTYPE");
        match(TokenType::ColonColon);

        if (!match(TokenType::Identifier))
        {
            syntaxError("Expected method identifier after '::'");
        }
    }
    else
    {
        writeDerivation("FUNCHEADTAIL -> lpar FPARAMS rpar colon RETURNTYPE");
    }

    if (!match(TokenType::OpenPar))
    {
        syntaxError("Expected '(' in function header");
        skipErrors({TokenType::ClosePar, TokenType::Colon});
    }

    FPARAMS();

    if (!match(TokenType::ClosePar))
    {
        syntaxError("Expected ')' after parameters");
        skipErrors({TokenType::Colon});
    }

    if (!match(TokenType::Colon))
    {
        syntaxError("Expected ':' before return type");
        skipErrors({TokenType::Integer, TokenType::Float, TokenType::Void, TokenType::Identifier});
    }

    RETURNTYPE();
}

void Parser::FUNCBODY()
{
    writeDerivation("FUNCBODY -> LOCALVARS do STATEMENTLIST end");

    LOCALVARS();

    if (!match(TokenType::Do))
    {
        syntaxError("Expected 'do' at start of function body");
        skipErrors({TokenType::If, TokenType::While, TokenType::Read, TokenType::Write,
                    TokenType::Return, TokenType::Identifier, TokenType::End});
    }

    STATEMENTLIST();

    if (!match(TokenType::End))
    {
        syntaxError("Expected 'end' at end of function body");
    }
}

void Parser::VARDECL()
{
    writeDerivation("VARDECL -> TYPE id ARRAYSIZELIST semi");

    TYPE();

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier in variable declaration");
        skipErrors({TokenType::Semi, TokenType::OpenSqBr});
    }

    ARRAYSIZELIST();

    if (!match(TokenType::Semi))
    {
        syntaxError("Expected ';' after variable declaration");
    }
}

void Parser::MEMBERDECL()
{
    Token *current = lookahead();

    if (!current)
    {
        syntaxError("Expected member declaration");
        return;
    }

    if (current->type == TokenType::Identifier)
    {
        writeDerivation("MEMBERDECL -> id MEMBERDECLTAIL");
        match(TokenType::Identifier);
        MEMBERDECLTAIL();
    }
    else if (current->type == TokenType::Integer)
    {
        writeDerivation("MEMBERDECL -> integer id ARRAYSIZELIST semi");
        match(TokenType::Integer);

        if (!match(TokenType::Identifier))
        {
            syntaxError("Expected identifier after 'integer'");
        }

        ARRAYSIZELIST();

        if (!match(TokenType::Semi))
        {
            syntaxError("Expected ';' after member declaration");
        }
    }
    else if (current->type == TokenType::Float)
    {
        writeDerivation("MEMBERDECL -> float id ARRAYSIZELIST semi");
        match(TokenType::Float);

        if (!match(TokenType::Identifier))
        {
            syntaxError("Expected identifier after 'float'");
        }

        ARRAYSIZELIST();

        if (!match(TokenType::Semi))
        {
            syntaxError("Expected ';' after member declaration");
        }
    }
    else
    {
        syntaxError("Expected type or identifier in member declaration");
        skipErrors({TokenType::Public, TokenType::Private, TokenType::CloseCubr});
    }
}

void Parser::MEMBERDECLTAIL()
{
    Token *current = lookahead();

    if (current && current->type == TokenType::OpenPar) // TODO: check: why don't we directly match on TokenType::OpenPar?
    {
        writeDerivation("MEMBERDECLTAIL -> lpar FPARAMS rpar colon RETURNTYPE semi");
        match(TokenType::OpenPar);
        FPARAMS();

        if (!match(TokenType::ClosePar))
        {
            syntaxError("Expected ')' after parameters");
        }

        if (!match(TokenType::Colon))
        {
            syntaxError("Expected ':' before return type");
        }

        RETURNTYPE();

        if (!match(TokenType::Semi))
        {
            syntaxError("Expected ';' after member function declaration");
        }
    }
    else
    {
        writeDerivation("MEMBERDECLTAIL -> ARRAYSIZELIST semi");
        ARRAYSIZELIST();

        if (!match(TokenType::Semi))
        {
            syntaxError("Expected ';' after member variable declaration");
        }
    }
}

void Parser::TYPE()
{
    writeDerivation("TYPE -> integer | float | id");

    if (!matchOneOf({TokenType::Integer, TokenType::Float, TokenType::Identifier}))
    {
        syntaxError("Expected type");
    }
}

void Parser::RETURNTYPE()
{
    Token *current = lookahead();

    if (current && current->type == TokenType::Void)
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
    Token *current = lookahead();

    if (current && current->type == TokenType::IntNum) // TODO: check: why don't we directly match on TokenType::IntNum?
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
    Token *current = lookahead();

    if (!current ||
        (current->type != TokenType::Integer &&
         current->type != TokenType::Float &&
         current->type != TokenType::Identifier))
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

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected parameter identifier");
    }

    ARRAYSIZELIST();
}

void Parser::APARAMS()
{
    Token *current = lookahead();

    if (!current ||
        (current->type != TokenType::IntNum &&
         current->type != TokenType::FloatNum &&
         current->type != TokenType::OpenPar &&
         current->type != TokenType::Identifier &&
         current->type != TokenType::Plus &&
         current->type != TokenType::Minus &&
         current->type != TokenType::Not))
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

            if (!match(TokenType::OpenPar))
            {
                syntaxError("Expected '(' after 'if'");
            }

            RELEXPR();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after condition");
            }

            if (!match(TokenType::Then))
            {
                syntaxError("Expected 'then'");
            }

            STATBLOCK();

            if (!match(TokenType::Else))
            {
                syntaxError("Expected 'else'");
            }

            STATBLOCK();

            if (!match(TokenType::Semi))
            {
                syntaxError("Expected ';' after if statement");
            }
            break;

        case TokenType::While:
            writeDerivation("STATEMENT -> while lpar RELEXPR rpar STATBLOCK semi");
            match(TokenType::While);

            if (!match(TokenType::OpenPar))
            {
                syntaxError("Expected '(' after 'while'");
            }

            RELEXPR();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after condition");
            }

            STATBLOCK();

            if (!match(TokenType::Semi))
            {
                syntaxError("Expected ';' after while statement");
            }
            break;

        case TokenType::Read:
            writeDerivation("STATEMENT -> read lpar VARIABLE rpar semi");
            match(TokenType::Read);

            if (!match(TokenType::OpenPar))
            {
                syntaxError("Expected '(' after 'read'");
            }

            VARIABLE();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after variable");
            }

            if (!match(TokenType::Semi))
            {
                syntaxError("Expected ';' after read statement");
            }
            break;

        case TokenType::Write:
            writeDerivation("STATEMENT -> write lpar EXPR rpar semi");
            match(TokenType::Write);

            if (!match(TokenType::OpenPar))
            {
                syntaxError("Expected '(' after 'write'");
            }

            EXPR();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after expression");
            }

            if (!match(TokenType::Semi))
            {
                syntaxError("Expected ';' after write statement");
            }
            break;

        case TokenType::Return:
            writeDerivation("STATEMENT -> return lpar EXPR rpar semi");
            match(TokenType::Return);

            if (!match(TokenType::OpenPar))
            {
                syntaxError("Expected '(' after 'return'");
            }

            EXPR();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after expression");
            }

            if (!match(TokenType::Semi))
            {
                syntaxError("Expected ';' after return statement");
            }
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

    if (current->type == TokenType::Assign)
    {
        writeDerivation("IDSTATEMENTTAIL -> ASSIGNOP EXPR semi");
        match(TokenType::Assign);
        EXPR();

        if (!match(TokenType::Semi))
        {
            syntaxError("Expected ';' after assignment");
        }
    }
    else if (current->type == TokenType::OpenPar)
    {
        writeDerivation("IDSTATEMENTTAIL -> lpar APARAMS rpar CALLORSCHAIN");
        match(TokenType::OpenPar);
        APARAMS();

        if (!match(TokenType::ClosePar))
        {
            syntaxError("Expected ')' after arguments");
        }

        CALLORSCHAIN();
    }
    else if (current->type == TokenType::Dot)
    {
        writeDerivation("IDSTATEMENTTAIL -> dot id IDSTATEMENT");
        match(TokenType::Dot);

        if (!match(TokenType::Identifier))
        {
            syntaxError("Expected identifier after '.'");
        }

        IDSTATEMENT();
    }
    else
    {
        syntaxError("Expected '=', '(', or '.' after identifier");
        skipErrors({TokenType::Semi});
    }
}

void Parser::CALLORSCHAIN()
{
    Token *current = lookahead();

    if (current && current->type == TokenType::Semi)
    {
        writeDerivation("CALLORSCHAIN -> semi");
        match(TokenType::Semi);
    }
    else if (current && current->type == TokenType::Dot)
    {
        writeDerivation("CALLORSCHAIN -> dot id IDSTATEMENT");
        match(TokenType::Dot);

        if (!match(TokenType::Identifier))
        {
            syntaxError("Expected identifier after '.'");
        }

        IDSTATEMENT();
    }
    else
    {
        syntaxError("Expected ';' or '.' after function call");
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

    if (current->type == TokenType::Do)
    {
        writeDerivation("STATBLOCK -> do STATBLOCKLIST end");
        match(TokenType::Do);
        STATBLOCKLIST();

        if (!match(TokenType::End))
        {
            syntaxError("Expected 'end' after statement block");
        }
    }
    else if (current->type == TokenType::If ||
             current->type == TokenType::While ||
             current->type == TokenType::Read ||
             current->type == TokenType::Write ||
             current->type == TokenType::Return ||
             current->type == TokenType::Identifier)
    {
        writeDerivation("STATBLOCK -> STATEMENT");
        STATEMENT();
    }
    else
    {
        writeDerivation("STATBLOCK -> EPSILON");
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
    Token *current = lookahead();

    if (current &&
        (current->type == TokenType::Eq ||
         current->type == TokenType::NotEq ||
         current->type == TokenType::Lt ||
         current->type == TokenType::Gt ||
         current->type == TokenType::Leq ||
         current->type == TokenType::Geq))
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
    // TODO: check if we could start writing at the start of a function (here, "FACTOR -> ") and finish it somewhere else.
    // * -> That wouldn't directly work but maybe if we store the results of the derivation in some way then it would be usable, instead of dynamically writing the derivation as it massively limits us
    // * -> we might have to build the AST for that but if that makes the rest easier we can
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

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after expression");
            }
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
            skipErrors({TokenType::Plus, TokenType::Minus, TokenType::Mult, TokenType::Div,
                       TokenType::Semi, TokenType::ClosePar, TokenType::Comma});
            break;
    }
}

void Parser::FACTORTAIL()
{
    Token *current = lookahead();

    if (current && current->type == TokenType::OpenPar)
    {
        writeDerivation("FACTORTAIL -> lpar APARAMS rpar");
        match(TokenType::OpenPar);
        APARAMS();

        if (!match(TokenType::ClosePar))
        {
            syntaxError("Expected ')' after arguments");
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

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier");
        return;
    }

    VARIABLETAIL();
}

void Parser::VARIABLETAIL() // TODO: check why we reversed the order from the BNF
{
    Token *current = lookahead();

    if (current && current->type == TokenType::OpenPar)
    {
        writeDerivation("VARIABLETAIL -> lpar APARAMS rpar VARDOTID");
        match(TokenType::OpenPar);
        APARAMS();

        if (!match(TokenType::ClosePar))
        {
            syntaxError("Expected ')' after arguments");
        }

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
        syntaxError("Expected '.'");
        return;
    }

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier after '.'");
        return;
    }

    VARDOTIDTAIL();
}

void Parser::VARDOTIDTAIL()
{
    Token *current = lookahead();

    if (current && current->type == TokenType::OpenPar)
    {
        writeDerivation("VARDOTIDTAIL -> lpar APARAMS rpar VARDOTID");
        match(TokenType::OpenPar);
        APARAMS();

        if (!match(TokenType::ClosePar))
        {
            syntaxError("Expected ')' after arguments");
        }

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
        syntaxError("Expected '.'");
        return;
    }

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier after '.'");
        return;
    }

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

void Parser::VISIBILITY()
{
    writeDerivation("VISIBILITY -> public | private");

    if (!matchOneOf({TokenType::Public, TokenType::Private}))
    {
        syntaxError("Expected 'public' or 'private'");
    }
}

void Parser::SIGN()
{
    writeDerivation("SIGN -> plus | minus");

    if (!matchOneOf({TokenType::Plus, TokenType::Minus}))
    {
        syntaxError("Expected '+' or '-'");
    }
}

void Parser::ADDOP()
{
    writeDerivation("ADDOP -> plus | minus | or");

    if (!matchOneOf({TokenType::Plus, TokenType::Minus, TokenType::Or}))
    {
        syntaxError("Expected '+', '-', or 'or'");
    }
}

void Parser::MULTOP()
{
    writeDerivation("MULTOP -> mult | div | and");

    if (!matchOneOf({TokenType::Mult, TokenType::Div, TokenType::And}))
    {
        syntaxError("Expected '*', '/', or 'and'");
    }
}

void Parser::RELOP()
{
    writeDerivation("RELOP -> eq | neq | lt | gt | leq | geq");

    if (!matchOneOf({TokenType::Eq, TokenType::NotEq, TokenType::Lt,
                     TokenType::Gt, TokenType::Leq, TokenType::Geq}))
    {
        syntaxError("Expected relational operator");
    }
}

void Parser::ASSIGNOP()
{
    writeDerivation("ASSIGNOP -> equal");

    if (!match(TokenType::Assign))
    {
        syntaxError("Expected '='");
    }
}

void Parser::INHERITCLAUSE()
{
    Token *current = lookahead();

    if (current && current->type == TokenType::Inherits) // TODO: check: why don't we directly match on TokenType::Inherits?
    {
        writeDerivation("INHERITCLAUSE -> inherits id INHERITLIST");
        match(TokenType::Inherits);

        if (!match(TokenType::Identifier))
        {
            syntaxError("Expected identifier after 'inherits'");
        }

        INHERITLIST();
    }
    else
    {
        writeDerivation("INHERITCLAUSE -> EPSILON");
    }
}

void Parser::LOCALVARS()
{
    Token *current = lookahead();

    if (current && current->type == TokenType::Local)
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
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Class)
        {
            writeDerivation("CLASSDECLLIST -> EPSILON");
            break;
        }

        writeDerivation("CLASSDECLLIST -> CLASSDECL CLASSDECLLIST");
        CLASSDECL();
    }
}

void Parser::FUNCDEFLIST()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Identifier)
        {
            writeDerivation("FUNCDEFLIST -> EPSILON");
            break;
        }

        writeDerivation("FUNCDEFLIST -> FUNCDEF FUNCDEFLIST");
        FUNCDEF();

        // size_t saved = index_;
        // match(TokenType::Identifier);
        // Token *next = lookahead();
        // index_ = saved;

        // if (next && (next->type == TokenType::ColonColon || next->type == TokenType::OpenPar))
        // {
        //     writeDerivation("FUNCDEFLIST -> FUNCDEF FUNCDEFLIST");
        //     FENCDEF();
        // }
        // else
        // {
        //     writeDerivation("FUNCDEFLIST -> EPSILON");
        //     break;
        // }
    }
}

void Parser::MEMBERDECLLIST()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current ||
            (current->type != TokenType::Public &&
             current->type != TokenType::Private)) // TODO: check: why don't we directly check visibility?
        {
            writeDerivation("MEMBERDECLLIST -> EPSILON");
            break;
        }

        writeDerivation("MEMBERDECLLIST -> VISIBILITY MEMBERDECL MEMBERDECLLIST");
        VISIBILITY();
        MEMBERDECL();
    }
}

void Parser::INHERITLIST()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Comma) // TODO: check: why don't we directly match on TokenType::Comma?
        {
            writeDerivation("INHERITLIST -> EPSILON");
            break;
        }

        writeDerivation("INHERITLIST -> comma id INHERITLIST");
        match(TokenType::Comma);

        if (!match(TokenType::Identifier))
        {
            syntaxError("Expected identifier after ','");
        }
    }
}

void Parser::VARDECLLIST()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current ||
            (current->type != TokenType::Integer &&
             current->type != TokenType::Float &&
             current->type != TokenType::Identifier))
        {
            writeDerivation("VARDECLLIST -> EPSILON");
            break;
        }

        writeDerivation("VARDECLLIST -> VARDECL VARDECLLIST");
        VARDECL();
    }
}

void Parser::ARRAYSIZELIST()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::OpenSqBr)
        {
            writeDerivation("ARRAYSIZELIST -> EPSILON");
            break;
        }

        writeDerivation("ARRAYSIZELIST -> ARRAYSIZE ARRAYSIZELIST");
        ARRAYSIZE();
    }
}

void Parser::FPARAMSLIST()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Comma) // TODO: check why we check that, we should handle it from FPARAMSTAIL -> but there is no indicator of if it failed, maybe return some bool, and do the same in other places?
        {
            writeDerivation("FPARAMSLIST -> EPSILON");
            break;
        }

        writeDerivation("FPARAMSLIST -> FPARAMSTAIL FPARAMSLIST");
        FPARAMSTAIL();
    }
}

void Parser::APARAMSLIST()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Comma)
        {
            writeDerivation("APARAMSLIST -> EPSILON");
            break;
        }

        writeDerivation("APARAMSLIST -> APARAMSTAIL APARAMSLIST");
        APARAMSTAIL();
    }
}

void Parser::STATEMENTLIST()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current ||
            (current->type != TokenType::If &&
             current->type != TokenType::While &&
             current->type != TokenType::Read &&
             current->type != TokenType::Write &&
             current->type != TokenType::Return &&
             current->type != TokenType::Identifier))
        {
            writeDerivation("STATEMENTLIST -> EPSILON");
            break;
        }

        writeDerivation("STATEMENTLIST -> STATEMENT STATEMENTLIST");
        STATEMENT();
    }
}

void Parser::STATBLOCKLIST()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current ||
            (current->type != TokenType::If &&
             current->type != TokenType::While &&
             current->type != TokenType::Read &&
             current->type != TokenType::Write &&
             current->type != TokenType::Return &&
             current->type != TokenType::Identifier))
        {
            writeDerivation("STATBLOCKLIST -> EPSILON");
            break;
        }

        writeDerivation("STATBLOCKLIST -> STATEMENT STATBLOCKLIST");
        STATEMENT();
    }
}

void Parser::INDICELIST()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::OpenSqBr)
        {
            writeDerivation("INDICELIST -> EPSILON");
            break;
        }

        writeDerivation("INDICELIST -> INDICE INDICELIST");
        INDICE();
    }
}

void Parser::CHAINEDCALLS()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Dot)
        {
            writeDerivation("CHAINEDCALLS -> EPSILON");
            break;
        }

        writeDerivation("CHAINEDCALLS -> IDNEST CHAINEDCALLS");
        IDNEST();
    }
}

void Parser::DOTCHAIN()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Dot)
        {
            writeDerivation("DOTCHAIN -> EPSILON");
            break;
        }

        writeDerivation("DOTCHAIN -> VARDOTID DOTCHAIN");
        VARDOTID();
    }
}

void Parser::ARITHEXPRTAIL()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current ||
            (current->type != TokenType::Plus &&
             current->type != TokenType::Minus &&
             current->type != TokenType::Or))
        {
            writeDerivation("ARITHEXPRTAIL -> EPSILON");
            break;
        }

        writeDerivation("ARITHEXPRTAIL -> ADDOP TERM ARITHEXPRTAIL");
        ADDOP();
        TERM();
    }
}

void Parser::TERMTAIL()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current ||
            (current->type != TokenType::Mult &&
             current->type != TokenType::Div &&
             current->type != TokenType::And))
        {
            writeDerivation("TERMTAIL -> EPSILON");
            break;
        }

        writeDerivation("TERMTAIL -> MULTOP FACTOR TERMTAIL");
        MULTOP();
        FACTOR();
    }
}
