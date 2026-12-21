#include "tesselate/Parser/Parser.hpp"

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Lexer/Lexer.hpp"
#include "tesselate/Lexer/LexerErrorDescriptions.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Memory/Arena.hpp"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

constexpr int relationalPrecedence = 3;

[[nodiscard]] auto binaryPrecedence(
    TokenType type
) noexcept -> int
{
    switch (type)
    {
    case TokenType::OrOr:
        return 1;
    case TokenType::AndAnd:
        return 2;
    case TokenType::Eq:
    case TokenType::NotEq:
    case TokenType::Lt:
    case TokenType::Gt:
    case TokenType::Leq:
    case TokenType::Geq:
        return relationalPrecedence;
    case TokenType::Plus:
    case TokenType::Minus:
        return 4;
    case TokenType::Mult:
    case TokenType::Div:
        return 5;
    default:
        return 0;
    }
}

[[nodiscard]] auto isCall(
    const ASTNode* node
) noexcept -> bool
{
    while (node != nullptr && node->getType() == ASTNodeType::Dot)
    {
        node = node->getChildren().back();
    }
    return node != nullptr && node->getType() == ASTNodeType::FCall;
}

} // namespace

Parser::Parser(
    Lexer& lexer, Arena& arena
)
    : lexer_(lexer)
    , arena_(arena)
{
}

void Parser::parse()
{
    astRoot_ = program();
}

auto Parser::makeNode(
    ASTNodeType type
) -> ASTNode*
{
    return arena_.create<ASTNode>(type, arena_);
}

auto Parser::makeAt(
    ASTNodeType type, const Token* token
) -> ASTNode*
{
    return makeNode(type)->setLocation(token->line, token->column);
}

auto Parser::makeLeaf(
    ASTNodeType type, const Token* token
) -> ASTNode*
{
    return makeLeaf(type, token, token->lexeme);
}

auto Parser::makeLeaf(
    ASTNodeType type, const Token* token, std::string_view data
) -> ASTNode*
{
    ASTNode* node = makeAt(type, token);
    node->setData(data);
    return node;
}

auto Parser::peek() -> Token*
{
    while (current_ == nullptr)
    {
        current_ = lexer_.nextToken();
        if (current_->type == TokenType::InlineComment || current_->type == TokenType::BlockComment)
        {
            current_ = nullptr;
        }
        else if (isErrorToken(current_->type))
        {
            lexicalErrors_.push_back(current_);
        }
    }
    return current_;
}

auto Parser::advance() -> Token*
{
    Token* token = peek();
    if (token->type != TokenType::EndOfFile)
    {
        previous_ = token;
        current_ = nullptr;
    }
    return token;
}

auto Parser::check(
    TokenType type
) -> bool
{
    return peek()->type == type;
}

auto Parser::checkOneOf(
    std::initializer_list<TokenType> types
) -> bool
{
    return std::ranges::contains(types, peek()->type);
}

auto Parser::accept(
    TokenType type
) -> Token*
{
    return check(type) ? advance() : nullptr;
}

auto Parser::expect(
    TokenType type, std::string_view message
) -> Token*
{
    if (Token* token = accept(type))
    {
        return token;
    }
    syntaxError(message, peek());
    return nullptr;
}

void Parser::syntaxError(
    std::string_view message, const Token* token
)
{
    if (isErrorToken(token->type))
    {
        ++lexicalErrorsSeen_;
        return;
    }
    if (token == lastErrorToken_)
    {
        return;
    }
    lastErrorToken_ = token;

    const bool endOfFile = token->type == TokenType::EndOfFile;
    parseErrors_.push_back(
        ParseError{
            .line = endOfFile ? 0 : token->line,
            .column = endOfFile ? 0 : token->column,
            .length = endOfFile ? 0 : token->lexeme.size(),
            .message = std::string(message),
            .found = std::string(token->lexeme),
            .endOfFile = endOfFile,
        }
    );
}

void Parser::skipUntil(
    std::initializer_list<TokenType> stops
)
{
    while (!check(TokenType::EndOfFile) && !checkOneOf(stops))
    {
        advance();
    }
}

void Parser::ensureProgress(
    const Token* start
)
{
    if (peek() == start && !check(TokenType::EndOfFile))
    {
        advance();
    }
}

void Parser::recover()
{
    if (previous_ != nullptr &&
        (previous_->type == TokenType::Semi || previous_->type == TokenType::CloseCubr) &&
        lastErrorToken_ != peek())
    {
        return;
    }
    skipUntil({
        TokenType::Semi,
        TokenType::CloseCubr,
        TokenType::If,
        TokenType::While,
        TokenType::Read,
        TokenType::Print,
        TokenType::Return,
        TokenType::Let,
        TokenType::Fn,
        TokenType::Class,
    });
    accept(TokenType::Semi);
}

auto Parser::program() -> ASTNode*
{
    auto* classes = makeNode(ASTNodeType::ClassList);
    auto* functions = makeNode(ASTNodeType::FuncDefList);
    ASTNode* mainBody = nullptr;

    while (check(TokenType::Import))
    {
        const Token* start = peek();
        const size_t errorCount = errorMark();
        importDeclaration();
        if (errorMark() != errorCount)
        {
            skipUntil({TokenType::Import, TokenType::Class, TokenType::Fn});
        }
        ensureProgress(start);
    }

    while (!check(TokenType::EndOfFile))
    {
        const Token* start = peek();
        const size_t errorCount = errorMark();
        if (check(TokenType::Import))
        {
            syntaxError("Imports come before classes and functions", advance());
        }
        else if (check(TokenType::Class))
        {
            classes->addChild(classDeclaration(functions));
        }
        else if (const Token* fn = accept(TokenType::Fn))
        {
            const Token* name =
                expect(TokenType::Identifier, "Expected a function name after 'fn'");
            if (name != nullptr && name->lexeme == "main")
            {
                expect(TokenType::OpenPar, "Expected '(' after 'main'");
                expect(TokenType::ClosePar, "'main' takes no parameters");
                if (check(TokenType::Arrow))
                {
                    syntaxError("'main' returns nothing", peek());
                }
                if (hasMain_)
                {
                    syntaxError("'main' is defined twice", name);
                }
                hasMain_ = true;
                mainBody = functionBody();
                mainBody->setLocation(name->line, name->column);
            }
            else if (name != nullptr)
            {
                const Function parsed = function(nullptr, name);
                if (parsed.definition == nullptr)
                {
                    syntaxError("A function outside a class needs a body", fn);
                }
                functions->addChild(parsed.definition);
            }
        }
        else
        {
            syntaxError("Expected 'class' or 'fn'", peek());
            advance();
        }
        if (errorMark() != errorCount)
        {
            skipUntil({TokenType::Class, TokenType::Fn});
        }
        ensureProgress(start);
    }

    if (mainBody == nullptr)
    {
        mainBody = makeNode(ASTNodeType::StatBlock);
    }

    auto* program = makeNode(ASTNodeType::Prog);
    program->addChildren(classes, functions, mainBody);
    return program;
}

void Parser::importDeclaration()
{
    advance();
    const Token* first = expect(TokenType::Identifier, "Expected a module name after 'import'");
    if (first == nullptr)
    {
        return;
    }
    std::string module(first->lexeme);
    while (accept(TokenType::Dot) != nullptr)
    {
        const Token* part = expect(TokenType::Identifier, "Expected a module name after '.'");
        if (part == nullptr)
        {
            return;
        }
        module += '.';
        module += part->lexeme;
    }
    if (expect(TokenType::Semi, "Expected ';' after the module name") != nullptr)
    {
        imports_.push_back({.module = std::move(module), .name = first});
    }
}

auto Parser::classDeclaration(
    ASTNode* functions
) -> ASTNode*
{
    const Token* keyword = advance();
    auto* declaration = makeAt(ASTNodeType::ClassDecl, keyword);
    const Token* name = expect(TokenType::Identifier, "Expected a class name after 'class'");
    if (name != nullptr)
    {
        declaration->addChild(makeLeaf(ASTNodeType::Id, name));
    }
    if (accept(TokenType::Colon) != nullptr)
    {
        declaration->addChild(inheritance());
    }

    auto* members = makeNode(ASTNodeType::MembList);
    if (expect(TokenType::OpenCubr, "Expected '{' after the class name") != nullptr)
    {
        while (!check(TokenType::CloseCubr) && !check(TokenType::EndOfFile))
        {
            const Token* start = peek();
            const size_t errorCount = errorMark();
            members->addChild(classMember(name, functions));
            if (errorMark() != errorCount)
            {
                skipUntil({TokenType::Pub, TokenType::Fn, TokenType::CloseCubr, TokenType::Class});
                if (check(TokenType::Class))
                {
                    break;
                }
            }
            ensureProgress(start);
        }
        closeBlock(declaration, "Expected '}' after the class members");
    }
    declaration->addChild(members);
    return declaration;
}

auto Parser::inheritance() -> ASTNode*
{
    auto* bases = makeNode(ASTNodeType::InherList);
    do
    {
        if (const Token* base = expect(TokenType::Identifier, "Expected a base class name"))
        {
            bases->addChild(makeLeaf(ASTNodeType::Id, base));
        }
    } while (accept(TokenType::Comma) != nullptr);
    return bases;
}

auto Parser::classMember(
    const Token* className, ASTNode* functions
) -> ASTNode*
{
    const Token* pub = accept(TokenType::Pub);
    auto* member = makeLeaf(
        ASTNodeType::MembDecl, pub != nullptr ? pub : peek(), pub != nullptr ? "public" : "private"
    );

    if (accept(TokenType::Fn) != nullptr)
    {
        const Token* name = expect(TokenType::Identifier, "Expected a method name after 'fn'");
        if (name == nullptr)
        {
            return nullptr;
        }
        const Function parsed = function(className, name);
        member->addChild(parsed.declaration);
        functions->addChild(parsed.definition);
        return member;
    }

    const Token* name = expect(TokenType::Identifier, "Expected a field or 'fn'");
    if (name == nullptr)
    {
        advance();
        return nullptr;
    }
    expect(TokenType::Colon, "Expected ':' after the field name");
    member->addChild(variable(name, typeSpec()));
    expect(TokenType::Semi, "Expected ';' after the field");
    return member;
}

auto Parser::function(
    const Token* className, const Token* name
) -> Function
{
    const std::vector<ParameterSpec> parameters = parameterSpecs();

    TypeSpec returnType{.token = name, .data = "void", .dimensions = {}};
    if (accept(TokenType::Arrow) != nullptr)
    {
        returnType = typeSpec();
        if (!returnType.dimensions.empty())
        {
            syntaxError("A function cannot return an array", returnType.token);
        }
    }

    Function result;
    if (className != nullptr)
    {
        auto* declaration = makeAt(ASTNodeType::FuncDecl, name);
        declaration->addChildren(
            typeNode(returnType), makeLeaf(ASTNodeType::Id, name), parameterList(parameters)
        );
        result.declaration = declaration;
    }

    if (!check(TokenType::OpenCubr))
    {
        expect(TokenType::Semi, "Expected '{' or ';' after the function signature");
        return result;
    }

    auto* scope = makeNode(ASTNodeType::ScopeSpec);
    if (className != nullptr)
    {
        scope->addChild(makeLeaf(ASTNodeType::Id, className));
    }
    auto* definition = makeAt(ASTNodeType::FuncDef, name);
    definition->addChildren(typeNode(returnType), scope, makeLeaf(ASTNodeType::Id, name));
    definition->addChildren(parameterList(parameters), functionBody());
    result.definition = definition;
    return result;
}

auto Parser::parameterSpecs() -> std::vector<ParameterSpec>
{
    std::vector<ParameterSpec> parameters;
    if (expect(TokenType::OpenPar, "Expected '(' after the function name") == nullptr)
    {
        return parameters;
    }
    if (!check(TokenType::ClosePar))
    {
        do
        {
            const Token* name = expect(TokenType::Identifier, "Expected a parameter name");
            if (name == nullptr)
            {
                break;
            }
            expect(TokenType::Colon, "Expected ':' after the parameter name");
            parameters.push_back(ParameterSpec{.name = name, .type = typeSpec()});
        } while (accept(TokenType::Comma) != nullptr);
    }
    expect(TokenType::ClosePar, "Expected ')' after the parameters");
    return parameters;
}

auto Parser::typeSpec() -> TypeSpec
{
    TypeSpec spec;
    if (const Token* token = accept(TokenType::Int))
    {
        spec = {.token = token, .data = token->lexeme, .dimensions = {}};
    }
    else if (const Token* floatToken = accept(TokenType::Float))
    {
        spec = {.token = floatToken, .data = floatToken->lexeme, .dimensions = {}};
    }
    else if (const Token* className = accept(TokenType::Identifier))
    {
        spec = {.token = className, .data = className->lexeme, .dimensions = {}};
    }
    else
    {
        syntaxError("Expected a type", peek());
        return spec;
    }

    while (accept(TokenType::OpenSqBr) != nullptr)
    {
        spec.dimensions.push_back(accept(TokenType::IntNum));
        expect(TokenType::CloseSqBr, "Expected ']' after the array size");
    }
    return spec;
}

auto Parser::typeNode(
    const TypeSpec& spec
) -> ASTNode*
{
    if (spec.token == nullptr)
    {
        return makeNode(ASTNodeType::Type);
    }
    return makeLeaf(ASTNodeType::Type, spec.token, spec.data);
}

auto Parser::dimensionList(
    const TypeSpec& spec
) -> ASTNode*
{
    if (spec.dimensions.empty())
    {
        return nullptr;
    }
    auto* list = makeNode(ASTNodeType::DimList);
    for (const Token* size : spec.dimensions)
    {
        list->addChild(
            size != nullptr ? makeLeaf(ASTNodeType::Dim, size) : makeNode(ASTNodeType::Dim)
        );
    }
    return list;
}

auto Parser::parameterList(
    const std::vector<ParameterSpec>& specs
) -> ASTNode*
{
    auto* list = makeNode(ASTNodeType::FParamList);
    for (const ParameterSpec& spec : specs)
    {
        auto* parameter = makeAt(ASTNodeType::FParam, spec.name);
        parameter->addChildren(
            typeNode(spec.type), makeLeaf(ASTNodeType::Id, spec.name), dimensionList(spec.type)
        );
        list->addChild(parameter);
    }
    return list;
}

auto Parser::variable(
    const Token* name, const TypeSpec& spec
) -> ASTNode*
{
    auto* declaration = makeAt(ASTNodeType::VarDecl, name);
    declaration->addChildren(typeNode(spec), makeLeaf(ASTNodeType::Id, name), dimensionList(spec));
    return declaration;
}

void Parser::closeBlock(
    ASTNode* node, std::string_view message
)
{
    const Token* close = expect(TokenType::CloseCubr, message);
    if (close == nullptr)
    {
        close = previous_;
    }
    node->setEndLine(close != nullptr ? close->line : node->getLine());
}

auto Parser::functionBody() -> ASTNode*
{
    auto* body = makeNode(ASTNodeType::StatBlock);
    if (expect(TokenType::OpenCubr, "Expected '{' to start the function body") == nullptr)
    {
        return body;
    }

    std::vector<ASTNode*> locals;
    std::vector<ASTNode*> statements;
    while (!check(TokenType::CloseCubr) && !check(TokenType::EndOfFile))
    {
        const Token* start = peek();
        const size_t errorCount = errorMark();
        if (check(TokenType::Let))
        {
            localVariable(locals, statements);
        }
        else
        {
            statements.push_back(statement());
        }
        if (errorMark() != errorCount)
        {
            recover();
        }
        ensureProgress(start);
    }
    closeBlock(body, "Expected '}' to end the function body");

    for (ASTNode* local : locals)
    {
        body->addChild(local);
    }
    for (ASTNode* parsed : statements)
    {
        body->addChild(parsed);
    }
    return body;
}

void Parser::localVariable(
    std::vector<ASTNode*>& locals, std::vector<ASTNode*>& statements
)
{
    advance();
    const Token* name = expect(TokenType::Identifier, "Expected a variable name after 'let'");
    if (name == nullptr)
    {
        return;
    }
    expect(TokenType::Colon, "Expected ':' after the variable name");
    locals.push_back(variable(name, typeSpec()));

    if (const Token* assign = accept(TokenType::Assign))
    {
        auto* assignment = makeAt(ASTNodeType::AssignStat, assign);
        assignment->addChildren(makeLeaf(ASTNodeType::Id, name), expression());
        statements.push_back(assignment);
    }
    expect(TokenType::Semi, "Expected ';' after the variable declaration");
}

auto Parser::block() -> ASTNode*
{
    auto* body = makeNode(ASTNodeType::StatBlock);
    if (expect(TokenType::OpenCubr, "Expected '{' to start the block") == nullptr)
    {
        return body;
    }
    while (!check(TokenType::CloseCubr) && !check(TokenType::EndOfFile))
    {
        const Token* start = peek();
        const size_t errorCount = errorMark();
        if (check(TokenType::Let))
        {
            syntaxError("Variables are declared at the top level of a function", peek());
            skipUntil({TokenType::Semi, TokenType::CloseCubr});
            accept(TokenType::Semi);
        }
        else
        {
            body->addChild(statement());
        }
        if (errorMark() != errorCount)
        {
            recover();
        }
        ensureProgress(start);
    }
    closeBlock(body, "Expected '}' to end the block");
    return body;
}

auto Parser::statement() -> ASTNode*
{
    switch (peek()->type)
    {
    case TokenType::If:
        return ifStatement();
    case TokenType::While:
        return whileStatement();
    case TokenType::Read:
        return readStatement();
    case TokenType::Print:
        return printStatement();
    case TokenType::Return:
        return returnStatement();
    case TokenType::Identifier:
        return expressionStatement();
    default:
        syntaxError("Expected a statement", peek());
        return nullptr;
    }
}

auto Parser::ifStatement() -> ASTNode*
{
    const Token* keyword = advance();
    ASTNode* condition = expression();
    ASTNode* thenBlock = block();
    ASTNode* elseBlock = nullptr;
    if (accept(TokenType::Else) != nullptr)
    {
        if (check(TokenType::If))
        {
            elseBlock = makeNode(ASTNodeType::StatBlock);
            elseBlock->addChild(ifStatement());
        }
        else
        {
            elseBlock = block();
        }
    }
    else
    {
        elseBlock = makeNode(ASTNodeType::StatBlock);
    }
    auto* statement = makeAt(ASTNodeType::IfStat, keyword);
    statement->addChildren(condition, thenBlock, elseBlock);
    return statement;
}

auto Parser::whileStatement() -> ASTNode*
{
    const Token* keyword = advance();
    ASTNode* condition = expression();
    auto* statement = makeAt(ASTNodeType::WhileStat, keyword);
    statement->addChildren(condition, block());
    return statement;
}

auto Parser::readStatement() -> ASTNode*
{
    const Token* keyword = advance();
    expect(TokenType::OpenPar, "Expected '(' after 'read'");
    const Token* start = peek();
    ASTNode* target = postfix();
    if (isCall(target))
    {
        syntaxError("'read' needs a variable", start);
    }
    expect(TokenType::ClosePar, "Expected ')' after the variable");
    expect(TokenType::Semi, "Expected ';' after 'read'");
    auto* statement = makeAt(ASTNodeType::GetStat, keyword);
    statement->addChild(target);
    return statement;
}

auto Parser::printStatement() -> ASTNode*
{
    const Token* keyword = advance();
    expect(TokenType::OpenPar, "Expected '(' after 'print'");
    ASTNode* value = expression();
    expect(TokenType::ClosePar, "Expected ')' after the value");
    expect(TokenType::Semi, "Expected ';' after 'print'");
    auto* statement = makeAt(ASTNodeType::PutStat, keyword);
    statement->addChild(value);
    return statement;
}

auto Parser::returnStatement() -> ASTNode*
{
    const Token* keyword = advance();
    auto* statement = makeAt(ASTNodeType::ReturnStat, keyword);
    if (accept(TokenType::Semi) != nullptr)
    {
        return statement;
    }
    statement->addChild(expression());
    expect(TokenType::Semi, "Expected ';' after the returned value");
    return statement;
}

auto Parser::expressionStatement() -> ASTNode*
{
    ASTNode* target = postfix();
    if (const Token* assign = accept(TokenType::Assign))
    {
        ASTNode* value = expression();
        expect(TokenType::Semi, "Expected ';' after the assignment");
        auto* statement = makeAt(ASTNodeType::AssignStat, assign);
        statement->addChildren(target, value);
        return statement;
    }
    if (!isCall(target))
    {
        syntaxError("Expected '=' or a call", peek());
        return target;
    }
    expect(TokenType::Semi, "Expected ';' after the call");
    return target;
}

auto Parser::expression(
    int minimumPrecedence
) -> ASTNode*
{
    ASTNode* left = unary();
    while (true)
    {
        const int precedence = binaryPrecedence(peek()->type);
        if (precedence == 0 || precedence < minimumPrecedence)
        {
            return left;
        }
        const Token* op = advance();
        left = binary(op, left, expression(precedence + 1));
        if (precedence == relationalPrecedence &&
            binaryPrecedence(peek()->type) == relationalPrecedence)
        {
            syntaxError("Comparisons cannot be chained", peek());
        }
    }
}

auto Parser::binary(
    const Token* op, ASTNode* left, ASTNode* right
) -> ASTNode*
{
    ASTNode* node = nullptr;
    switch (op->type)
    {
    case TokenType::Plus:
    case TokenType::Minus:
        node = makeLeaf(ASTNodeType::AddOp, op);
        break;
    case TokenType::Mult:
    case TokenType::Div:
        node = makeLeaf(ASTNodeType::MultOp, op);
        break;
    case TokenType::AndAnd:
    case TokenType::OrOr:
        node = makeLeaf(ASTNodeType::LogicOp, op);
        break;
    default:
        node = makeLeaf(ASTNodeType::RelOp, op);
        break;
    }
    node->addChildren(left, right);
    return node;
}

auto Parser::unary() -> ASTNode*
{
    if (const Token* bang = accept(TokenType::Bang))
    {
        auto* node = makeAt(ASTNodeType::Not, bang);
        node->addChild(unary());
        return node;
    }
    if (const Token* sign = checkOneOf({TokenType::Plus, TokenType::Minus}) ? advance() : nullptr)
    {
        auto* node = makeLeaf(ASTNodeType::Sign, sign);
        node->addChild(unary());
        return node;
    }
    return postfix();
}

auto Parser::postfix() -> ASTNode*
{
    const Token* token = peek();
    switch (token->type)
    {
    case TokenType::IntNum:
        return makeLeaf(ASTNodeType::IntLit, advance());
    case TokenType::FloatNum:
        return makeLeaf(ASTNodeType::FloatLit, advance());
    case TokenType::OpenPar: {
        advance();
        ASTNode* inner = expression();
        expect(TokenType::ClosePar, "Expected ')' after the expression");
        return inner;
    }
    case TokenType::Identifier: {
        ASTNode* node = memberAccess();
        while (const Token* dotToken = accept(TokenType::Dot))
        {
            auto* dot = makeAt(ASTNodeType::Dot, dotToken);
            dot->addChildren(node, memberAccess());
            node = dot;
        }
        return node;
    }
    default:
        if (isErrorToken(token->type))
        {
            syntaxError("Expected an expression", token);
            return makeLeaf(ASTNodeType::IntLit, advance(), "0");
        }
        syntaxError("Expected an expression", token);
        return nullptr;
    }
}

auto Parser::memberAccess() -> ASTNode*
{
    const Token* name = expect(TokenType::Identifier, "Expected a name");
    if (name == nullptr)
    {
        return nullptr;
    }
    ASTNode* id = makeLeaf(ASTNodeType::Id, name);

    if (check(TokenType::OpenPar))
    {
        auto* call = makeAt(ASTNodeType::FCall, name);
        call->addChildren(arguments(), id);
        return call;
    }

    if (!check(TokenType::OpenSqBr))
    {
        return id;
    }
    auto* indices = makeNode(ASTNodeType::IndexList);
    while (accept(TokenType::OpenSqBr) != nullptr)
    {
        auto* index = makeNode(ASTNodeType::Dim);
        index->addChild(expression());
        indices->addChild(index);
        expect(TokenType::CloseSqBr, "Expected ']' after the index");
    }
    auto* element = makeAt(ASTNodeType::DataMember, name);
    element->addChildren(id, indices);
    return element;
}

auto Parser::arguments() -> ASTNode*
{
    advance();
    auto* list = makeNode(ASTNodeType::AParams);
    if (!check(TokenType::ClosePar))
    {
        do
        {
            list->addChild(expression());
        } while (accept(TokenType::Comma) != nullptr);
    }
    expect(TokenType::ClosePar, "Expected ')' after the arguments");
    return list;
}
