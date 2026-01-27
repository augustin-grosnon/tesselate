#include "Parser.hpp"
#include <iostream>
#include <string_view>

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
    if (current && current->type != TokenType::EndOfFile)
    {
        syntaxError("Unexpected tokens after end of program");
    }

    derivation_.close();
    errors_.close();
}

Token *Parser::lookahead() const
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

bool Parser::match(TokenType type)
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

bool Parser::matchOneOf(const std::initializer_list<TokenType> &types)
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
    writeDerivation("<START> ::= <prog>");
    prog();
}

void Parser::prog()
{
    writeDerivation("<prog> ::= <rept-prog0> <rept-prog1> 'main' <funcBody>");

    prog0();
    prog1();

    if (!match(TokenType::Main))
    {
        syntaxError("Expected 'main'");
        skipErrors({TokenType::Do, TokenType::Local, TokenType::EndOfFile});
    }

    funcBody();
}

void Parser::classDecl()
{
    writeDerivation("<classDecl> ::= 'class' 'id' <opt-classDecl2> '{' <rept-classDecl4> '}' ';'");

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

    classDecl2();

    if (!match(TokenType::OpenCubr))
    {
        syntaxError("Expected '{' after class declaration");
        skipErrors({TokenType::Public, TokenType::Private, TokenType::CloseCubr});
    }

    classDecl4();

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

void Parser::funcDef()
{
    writeDerivation("<funcDef> ::= <funcHead> <funcBody> ';'");

    funcHead();
    funcBody();

    // TODO: remove
    if (!match(TokenType::Semi))
    {
        syntaxError("Expected ';' after function definition");
    }
}

void Parser::funcHead()
{
    writeDerivation("<funcHead> ::= <opt-funcHead0> 'id' '(' <fParams> ')' ':' <type>");

    funcHead0();

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected function identifier");
        skipErrors({TokenType::OpenPar, TokenType::Colon});
    }

    if (!match(TokenType::OpenPar))
    {
        syntaxError("Expected '(' after function identifier");
        skipErrors({TokenType::ClosePar, TokenType::Colon});
    }

    fParams();

    if (!match(TokenType::ClosePar))
    {
        syntaxError("Expected ')' after function parameters");
        skipErrors({TokenType::Colon});
    }

    if (!match(TokenType::Colon))
    {
        syntaxError("Expected ':' after function parameters");
        skipErrors({TokenType::Integer, TokenType::Float, TokenType::Void, TokenType::Identifier});
    }

    if (!match(TokenType::Void))
    {
        type();
    }
}

void Parser::funcBody()
{
    writeDerivation("<funcBody> ::= <opt-funcBody0> 'do' <rept-funcBody2> 'end'");

    funcBody0();

    if (!match(TokenType::Do))
    {
        syntaxError("Expected 'do' at start of function body");
        skipErrors({TokenType::If, TokenType::While, TokenType::Read, TokenType::Write,
                    TokenType::Return, TokenType::Identifier, TokenType::End});
    }

    funcBody2();

    if (!match(TokenType::End))
    {
        syntaxError("Expected 'end' at end of function body");
    }
}

void Parser::varDecl()
{
    writeDerivation("<varDecl> ::= <type> 'id' <rept-varDecl2> ';'");

    type();

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier in variable declaration");
        skipErrors({TokenType::Semi, TokenType::OpenSqBr});
    }

    varDecl2();

    if (!match(TokenType::Semi))
    {
        syntaxError("Expected ';' after variable declaration");
    }
}

void Parser::memberDecl()
{
    writeDerivation("<memberDecl> ::= <funcDecl> | <varDecl>");

    Token *current = lookahead();
    if (!current)
    {
        syntaxError("Expected member declaration");
        return;
    }

    size_t saved = index_;

    if (current->type == TokenType::Integer ||
        current->type == TokenType::Float ||
        current->type == TokenType::Identifier)
    {
        match(current->type);

        Token *next = lookahead();

        index_ = saved;

        if (next && next->type == TokenType::OpenPar)
        {
            funcDecl();
        }
        else
        {
            varDecl();
        }
    }
    else
    {
        syntaxError("Expected type in member declaration");
        skipErrors({TokenType::Public, TokenType::Private, TokenType::CloseCubr});
    }
}

void Parser::funcDecl()
{
    writeDerivation("<funcDecl> ::= 'id' '(' <fParams> ')' ':' <type> ';'");

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier in function declaration");
        skipErrors({TokenType::OpenPar});
    }

    if (!match(TokenType::OpenPar))
    {
        syntaxError("Expected '(' after function identifier");
        skipErrors({TokenType::ClosePar, TokenType::Colon});
    }

    fParams();

    if (!match(TokenType::ClosePar))
    {
        syntaxError("Expected ')' after function parameters");
        skipErrors({TokenType::Colon});
    }

    if (!match(TokenType::Colon))
    {
        syntaxError("Expected ':' after function parameters");
        skipErrors({TokenType::Integer, TokenType::Float, TokenType::Void, TokenType::Identifier});
    }

    if (!match(TokenType::Void))
    {
        type();
    }

    if (!match(TokenType::Semi))
    {
        syntaxError("Expected ';' after function declaration");
    }
}

void Parser::type()
{
    writeDerivation("<type> ::= 'integer' | 'float' | 'id'");

    if (!matchOneOf({TokenType::Integer, TokenType::Float, TokenType::Identifier}))
    {
        syntaxError("Expected type (integer, float, or identifier)");
        skipErrors({TokenType::Identifier, TokenType::Semi, TokenType::Colon});
    }
}

void Parser::arraySize()
{
    writeDerivation("<arraySize> ::= '[' 'intNum' ']' | '[' ']'");

    if (!match(TokenType::OpenSqBr))
    {
        syntaxError("Expected '[' in array size");
        return;
    }

    match(TokenType::IntNum);

    if (!match(TokenType::CloseSqBr))
    {
        syntaxError("Expected ']' after array size");
    }
}

void Parser::fParams()
{
    writeDerivation("<fParams> ::= <type> 'id' <rept-fParams2> <rept-fParams3> | EPSILON");

    Token *current = lookahead();

    if (!current ||
        (current->type != TokenType::Integer &&
         current->type != TokenType::Float &&
         current->type != TokenType::Identifier))
    {
        return;
    }

    type();

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier in parameter declaration");
        skipErrors({TokenType::OpenSqBr, TokenType::Comma, TokenType::ClosePar});
    }

    fParams2();
    fParams3();
}

void Parser::fParamsTail()
{
    writeDerivation("<fParamsTail> ::= ',' <type> 'id' <rept-fParamsTail3>");

    if (!match(TokenType::Comma))
    {
        syntaxError("Expected ',' in parameter list");
        return;
    }

    type();

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier in parameter declaration");
        skipErrors({TokenType::OpenSqBr, TokenType::Comma, TokenType::ClosePar});
    }

    fParamsTail3();
}

void Parser::aParams()
{
    writeDerivation("<aParams> ::= <expr> <rept-aParams1> | EPSILON");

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
        return;
    }

    expr();
    aParams1();
}

void Parser::aParamsTail()
{
    writeDerivation("<aParamsTail> ::= ',' <expr>");

    if (!match(TokenType::Comma))
    {
        syntaxError("Expected ',' in argument list");
        return;
    }

    expr();
}

void Parser::statement()
{
    Token *current = lookahead();
    if (!current)
    {
        syntaxError("Expected statement");
        return;
    }

    switch (current->type)
    {
        case TokenType::If:
            writeDerivation("<statement> ::= 'if' '(' <relExpr> ')' 'then' <statBlock> 'else' <statBlock> ';'");
            match(TokenType::If);

            if (!match(TokenType::OpenPar))
            {
                syntaxError("Expected '(' after 'if'");
                skipErrors({TokenType::ClosePar, TokenType::Then});
            }

            relExpr();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after if condition");
                skipErrors({TokenType::Then});
            }

            if (!match(TokenType::Then))
            {
                syntaxError("Expected 'then' after if condition");
                skipErrors({TokenType::Do, TokenType::If, TokenType::While, TokenType::Read,
                           TokenType::Write, TokenType::Return, TokenType::Identifier});
            }

            statBlock();

            if (!match(TokenType::Else))
            {
                syntaxError("Expected 'else' after then block");
                skipErrors({TokenType::Semi});
            }

            statBlock();

            if (!match(TokenType::Semi))
            {
                syntaxError("Expected ';' after if statement");
            }
            break;

        case TokenType::While:
            writeDerivation("<statement> ::= 'while' '(' <relExpr> ')' <statBlock> ';'");
            match(TokenType::While);

            if (!match(TokenType::OpenPar))
            {
                syntaxError("Expected '(' after 'while'");
                skipErrors({TokenType::ClosePar});
            }

            relExpr();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after while condition");
                skipErrors({TokenType::Do, TokenType::If, TokenType::While, TokenType::Read,
                           TokenType::Write, TokenType::Return, TokenType::Identifier});
            }

            statBlock();

            if (!match(TokenType::Semi))
            {
                syntaxError("Expected ';' after while statement");
            }
            break;

        case TokenType::Read:
            writeDerivation("<statement> ::= 'read' '(' <variable> ')' ';'");
            match(TokenType::Read);

            if (!match(TokenType::OpenPar))
            {
                syntaxError("Expected '(' after 'read'");
                skipErrors({TokenType::Identifier, TokenType::ClosePar});
            }

            variable();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after read variable");
                skipErrors({TokenType::Semi});
            }

            if (!match(TokenType::Semi))
            {
                syntaxError("Expected ';' after read statement");
            }
            break;

        case TokenType::Write:
            writeDerivation("<statement> ::= 'write' '(' <expr> ')' ';'");
            match(TokenType::Write);

            if (!match(TokenType::OpenPar))
            {
                syntaxError("Expected '(' after 'write'");
                skipErrors({TokenType::ClosePar});
            }

            expr();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after write expression");
                skipErrors({TokenType::Semi});
            }

            if (!match(TokenType::Semi))
            {
                syntaxError("Expected ';' after write statement");
            }
            break;

        case TokenType::Return:
            writeDerivation("<statement> ::= 'return' '(' <expr> ')' ';'");
            match(TokenType::Return);

            if (!match(TokenType::OpenPar))
            {
                syntaxError("Expected '(' after 'return'");
                skipErrors({TokenType::ClosePar});
            }

            expr();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after return expression");
                skipErrors({TokenType::Semi});
            }

            if (!match(TokenType::Semi))
            {
                syntaxError("Expected ';' after return statement");
            }
            break;

        case TokenType::Identifier:
        {
            size_t saved = index_;

            int depth = 0;
            bool foundAssign = false;

            while (index_ < tokens_.size())
            {
                Token *t = lookahead();
                if (!t || t->type == TokenType::EndOfFile) break;

                if (t->type == TokenType::Semi && depth == 0) break;

                if (t->type == TokenType::OpenPar || t->type == TokenType::OpenSqBr)
                    depth++;
                else if (t->type == TokenType::ClosePar || t->type == TokenType::CloseSqBr)
                    depth--;
                else if (t->type == TokenType::Assign && depth == 0)
                {
                    foundAssign = true;
                    break;
                }

                index_++;
            }

            index_ = saved;

            if (foundAssign)
            {
                writeDerivation("<statement> ::= <assignStat> ';'");
                assignStat();

                if (!match(TokenType::Semi))
                {
                    syntaxError("Expected ';' after assignment");
                }
            }
            else
            {
                writeDerivation("<statement> ::= <functionCall> ';'");
                functionCall();

                if (!match(TokenType::Semi))
                {
                    syntaxError("Expected ';' after function call");
                }
            }
            break;
        }

        default:
            syntaxError("Expected statement");
            skipErrors({TokenType::Semi, TokenType::End, TokenType::Else});
            break;
    }
}

void Parser::statBlock()
{
    writeDerivation("<statBlock> ::= 'do' <rept-statBlock1> 'end' | <statement> | EPSILON");

    Token *current = lookahead();

    if (!current)
    {
        return;
    }

    if (current->type == TokenType::Do)
    {
        match(TokenType::Do);
        statBlock1();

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
        statement();
    }
}

void Parser::assignStat()
{
    writeDerivation("<assignStat> ::= <variable> <assignOp> <expr>");

    variable();

    if (!match(TokenType::Assign))
    {
        syntaxError("Expected ':=' in assignment");
        skipErrors({TokenType::Semi});
    }

    expr();
}

void Parser::expr()
{
    writeDerivation("<expr> ::= <arithExpr> | <relExpr>");

    arithExpr();

    Token *current = lookahead();
    if (current &&
        (current->type == TokenType::Eq ||
         current->type == TokenType::NotEq ||
         current->type == TokenType::Lt ||
         current->type == TokenType::Gt ||
         current->type == TokenType::Leq ||
         current->type == TokenType::Geq))
    {
        relOp();
        arithExpr();
    }
}

void Parser::relExpr()
{
    writeDerivation("<relExpr> ::= <arithExpr> <relOp> <arithExpr>");

    arithExpr();
    relOp();
    arithExpr();
}

void Parser::arithExpr()
{
    writeDerivation("<arithExpr> ::= <term> <rightrec-arithExpr>");

    term();
    arithExpr0();
}

void Parser::term()
{
    writeDerivation("<term> ::= <factor> <rightrec-term>");

    factor();
    term0();
}

void Parser::factor()
{
    Token *current = lookahead();

    if (!current)
    {
        syntaxError("Expected factor");
        return;
    }

    switch (current->type)
    {
        case TokenType::IntNum:
            writeDerivation("<factor> ::= 'intNum'");
            match(TokenType::IntNum);
            break;

        case TokenType::FloatNum:
            writeDerivation("<factor> ::= 'floatNum'");
            match(TokenType::FloatNum);
            break;

        case TokenType::OpenPar:
            writeDerivation("<factor> ::= '(' <arithExpr> ')'");
            match(TokenType::OpenPar);
            arithExpr();

            if (!match(TokenType::ClosePar))
            {
                syntaxError("Expected ')' after expression");
            }
            break;

        case TokenType::Not:
            writeDerivation("<factor> ::= 'not' <factor>");
            match(TokenType::Not);
            factor();
            break;

        case TokenType::Plus:
        case TokenType::Minus:
            writeDerivation("<factor> ::= <sign> <factor>");
            sign();
            factor();
            break;

        case TokenType::Identifier:
        {
            size_t saved = index_;

            bool foundParen = false;
            int depth = 0;

            while (index_ < tokens_.size())
            {
                Token *t = lookahead();
                if (!t) break;

                if (t->type == TokenType::OpenPar && depth == 0)
                {
                    foundParen = true;
                    break;
                }

                if (depth == 0 &&
                    (t->type == TokenType::Plus || t->type == TokenType::Minus ||
                     t->type == TokenType::Mult || t->type == TokenType::Div ||
                     t->type == TokenType::And || t->type == TokenType::Or ||
                     t->type == TokenType::Eq || t->type == TokenType::NotEq ||
                     t->type == TokenType::Lt || t->type == TokenType::Gt ||
                     t->type == TokenType::Leq || t->type == TokenType::Geq ||
                     t->type == TokenType::Semi || t->type == TokenType::Comma ||
                     t->type == TokenType::ClosePar || t->type == TokenType::Assign))
                {
                    break;
                }

                if (t->type == TokenType::OpenSqBr) depth++;
                else if (t->type == TokenType::CloseSqBr) depth--;

                index_++;
            }

            index_ = saved;

            if (foundParen)
            {
                writeDerivation("<factor> ::= <functionCall>");
                functionCall();
            }
            else
            {
                writeDerivation("<factor> ::= <variable>");
                variable();
            }
            break;
        }

        default:
            syntaxError("Expected factor");
            skipErrors({TokenType::Plus, TokenType::Minus, TokenType::Mult, TokenType::Div,
                       TokenType::Semi, TokenType::ClosePar, TokenType::Comma});
            break;
    }
}

void Parser::variable()
{
    writeDerivation("<variable> ::= <rept-variable0> 'id' <rept-variable2>");

    variable0();

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier in variable");
        skipErrors({TokenType::OpenSqBr, TokenType::Assign, TokenType::Semi});
    }

    variable2();
}

void Parser::functionCall()
{
    writeDerivation("<functionCall> ::= <rept-functionCall0> 'id' '(' <aParams> ')'");

    functionCall0();

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier in function call");
        skipErrors({TokenType::OpenPar});
    }

    if (!match(TokenType::OpenPar))
    {
        syntaxError("Expected '(' after function identifier");
        skipErrors({TokenType::ClosePar});
    }

    aParams();

    if (!match(TokenType::ClosePar))
    {
        syntaxError("Expected ')' after function arguments");
    }
}

void Parser::idnest()
{
    writeDerivation("<idnest> ::= 'id' <rept-idnest1> '.' | 'id' '(' <aParams> ')' '.'");

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier in nested identifier");
        return;
    }

    Token *current = lookahead();

    if (current && current->type == TokenType::OpenPar)
    {
        match(TokenType::OpenPar);
        aParams();

        if (!match(TokenType::ClosePar))
        {
            syntaxError("Expected ')' after arguments");
            skipErrors({TokenType::Dot});
        }
    }
    else
    {
        idnest1();
    }

    if (!match(TokenType::Dot))
    {
        syntaxError("Expected '.' after nested identifier");
    }
}

void Parser::indice()
{
    writeDerivation("<indice> ::= '[' <arithExpr> ']'");

    if (!match(TokenType::OpenSqBr))
    {
        syntaxError("Expected '[' in array index");
        return;
    }

    arithExpr();

    if (!match(TokenType::CloseSqBr))
    {
        syntaxError("Expected ']' after array index");
    }
}

void Parser::visibility()
{
    writeDerivation("<visibility> ::= 'public' | 'private'");

    if (!matchOneOf({TokenType::Public, TokenType::Private}))
    {
        syntaxError("Expected visibility specifier (public or private)");
        skipErrors({TokenType::Integer, TokenType::Float, TokenType::Identifier});
    }
}

void Parser::sign()
{
    writeDerivation("<sign> ::= '+' | '-'");

    if (!matchOneOf({TokenType::Plus, TokenType::Minus}))
    {
        syntaxError("Expected sign (+ or -)");
    }
}

void Parser::addOp()
{
    writeDerivation("<addOp> ::= '+' | '-' | 'or'");

    if (!matchOneOf({TokenType::Plus, TokenType::Minus, TokenType::Or}))
    {
        syntaxError("Expected additive operator (+, -, or)");
    }
}

void Parser::multOp()
{
    writeDerivation("<multOp> ::= '*' | '/' | 'and'");

    if (!matchOneOf({TokenType::Mult, TokenType::Div, TokenType::And}))
    {
        syntaxError("Expected multiplicative operator (*, /, and)");
    }
}

void Parser::relOp()
{
    writeDerivation("<relOp> ::= 'eq' | 'neq' | 'lt' | 'gt' | 'leq' | 'geq'");

    if (!matchOneOf({TokenType::Eq, TokenType::NotEq, TokenType::Lt,
                     TokenType::Gt, TokenType::Leq, TokenType::Geq}))
    {
        syntaxError("Expected relational operator (==, <>, <, >, <=, >=)");
    }
}

void Parser::prog0()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Class)
        {
            return;
        }

        classDecl();
    }
}

void Parser::prog1()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Identifier)
        {
            return;
        }

        funcDef();
    }
}

void Parser::classDecl4()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current ||
            (current->type != TokenType::Public && current->type != TokenType::Private))
        {
            return;
        }

        visibility();
        memberDecl();
    }
}

void Parser::classDecl22()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Comma)
        {
            return;
        }

        match(TokenType::Comma);

        if (!match(TokenType::Identifier))
        {
            syntaxError("Expected identifier after ',' in inheritance list");
            skipErrors({TokenType::Comma, TokenType::OpenCubr});
        }
    }
}

void Parser::classDecl2()
{
    Token *current = lookahead();

    if (!current || current->type != TokenType::Inherits)
    {
        return;
    }

    writeDerivation("<opt-classDecl2> ::= 'inherits' 'id' <rept-opt-classDecl22>");
    match(TokenType::Inherits);

    if (!match(TokenType::Identifier))
    {
        syntaxError("Expected identifier after 'inherits'");
        skipErrors({TokenType::Comma, TokenType::OpenCubr});
    }

    classDecl22();
}

void Parser::funcHead0()
{
    Token *current = lookahead();

    if (!current || current->type != TokenType::Identifier)
    {
        return;
    }

    size_t saved = index_;
    match(TokenType::Identifier);

    Token *next = lookahead();

    if (next && next->type == TokenType::ColonColon)
    {
        writeDerivation("<opt-funcHead0> ::= 'id' 'sr'");
        match(TokenType::ColonColon);
    }
    else
    {
        index_ = saved;
    }
}

void Parser::funcBody0()
{
    Token *current = lookahead();

    if (!current || current->type != TokenType::Local)
    {
        return;
    }

    writeDerivation("<opt-funcBody0> ::= 'local' <rept-opt-funcBody01>");
    match(TokenType::Local);
    funcBody01();
}

void Parser::funcBody01()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current ||
            (current->type != TokenType::Integer &&
             current->type != TokenType::Float &&
             current->type != TokenType::Identifier))
        {
            return;
        }

        varDecl();
    }
}

void Parser::funcBody2()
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
            return;
        }

        statement();
    }
}

void Parser::statBlock1()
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
            return;
        }

        statement();
    }
}

void Parser::fParams2()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::OpenSqBr)
        {
            return;
        }

        arraySize();
    }
}

void Parser::fParams3()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Comma)
        {
            return;
        }

        fParamsTail();
    }
}

void Parser::fParamsTail3()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::OpenSqBr)
        {
            return;
        }

        arraySize();
    }
}

void Parser::varDecl2()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::OpenSqBr)
        {
            return;
        }

        arraySize();
    }
}

void Parser::aParams1()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Comma)
        {
            return;
        }

        aParamsTail();
    }
}

void Parser::variable0()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Identifier)
        {
            return;
        }

        size_t saved = index_;

        match(TokenType::Identifier);

        bool foundDot = false;
        int depth = 0;

        while (index_ < tokens_.size())
        {
            Token *t = lookahead();
            if (!t) break;

            if (t->type == TokenType::Dot && depth == 0)
            {
                foundDot = true;
                break;
            }

            if (t->type == TokenType::OpenPar || t->type == TokenType::OpenSqBr)
                depth++;
            else if (t->type == TokenType::ClosePar || t->type == TokenType::CloseSqBr)
                depth--;
            else if (depth == 0 &&
                     (t->type == TokenType::Assign || t->type == TokenType::Semi ||
                      t->type == TokenType::Comma || t->type == TokenType::ClosePar ||
                      t->type == TokenType::Plus || t->type == TokenType::Minus ||
                      t->type == TokenType::Mult || t->type == TokenType::Div))
            {
                break;
            }

            index_++;
        }

        index_ = saved;

        if (foundDot) // TODO: fix: we currently check dot further than necessary (e.g. outside a while, but we are only checking the variable in this while)
        {
            idnest();
        }
        else
        {
            return;
        }
    }
}

void Parser::variable2()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::OpenSqBr)
        {
            return;
        }

        indice();
    }
}

void Parser::functionCall0()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::Identifier)
        {
            return;
        }

        size_t saved = index_;

        match(TokenType::Identifier);

        bool foundDot = false;
        int depth = 0;

        while (index_ < tokens_.size())
        {
            Token *t = lookahead();
            if (!t) break;

            if (t->type == TokenType::Dot && depth == 0)
            {
                foundDot = true;
                break;
            }

            if (t->type == TokenType::OpenPar || t->type == TokenType::OpenSqBr)
                depth++;
            else if (t->type == TokenType::ClosePar || t->type == TokenType::CloseSqBr)
                depth--;
            else if (depth == 0 && t->type == TokenType::OpenPar)
            {
                break;
            }
            else if (depth == 0 &&
                     (t->type == TokenType::Semi || t->type == TokenType::Comma ||
                      t->type == TokenType::Plus || t->type == TokenType::Minus))
            {
                break;
            }

            index_++;
        }

        index_ = saved;

        if (foundDot)
        {
            idnest();
        }
        else
        {
            return;
        }
    }
}

void Parser::idnest1()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current || current->type != TokenType::OpenSqBr)
        {
            return;
        }

        indice();
    }
}

void Parser::arithExpr0()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current ||
            (current->type != TokenType::Plus &&
             current->type != TokenType::Minus &&
             current->type != TokenType::Or))
        {
            return;
        }

        addOp();
        term();
    }
}

void Parser::term0()
{
    while (true)
    {
        Token *current = lookahead();

        if (!current ||
            (current->type != TokenType::Mult &&
             current->type != TokenType::Div &&
             current->type != TokenType::And))
        {
            return;
        }

        multOp();
        factor();
    }
}
