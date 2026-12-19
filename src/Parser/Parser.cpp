#include "Parser/Parser.hpp"

#include "AST/ASTNode.hpp"
#include "Lexer/Lexer.hpp"
#include "Lexer/Token.hpp"
#include "Memory/Arena.hpp"

#include <Lexer/TokenHelpers.hpp>
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <filesystem>
#include <format>
#include <initializer_list>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

static auto getOperatorPrecedence(
    const ASTNode* node
) -> int
{
    if (node == nullptr)
    {
        return 0;
    }
    switch (node->getType())
    {
    case ASTNodeType::AddOp:
        return (node->getAddOp() == AddOpKind::Or) ? 1 : 3;
    case ASTNodeType::MultOp:
        return (node->getMultOp() == MultOpKind::And) ? 2 : 4;
    default:
        return 0;
    }
}

static void normalizePrecedence(
    ASTNode* node
)
{
    if (node == nullptr)
    {
        return;
    }

    for (ASTNode* child : node->getChildren())
    {
        normalizePrecedence(child);
    }

    auto& children = node->getChildren();
    for (size_t i = 0; i + 1 < children.size(); ++i)
    {
        ASTNode* first = children[i];
        ASTNode* second = children[i + 1];

        const int p1 = getOperatorPrecedence(first);
        const int p2 = getOperatorPrecedence(second);

        if (p1 > p2 && p1 > 0 && p2 > 0)
        {
            children.erase(children.begin() + static_cast<std::ptrdiff_t>(i));
            auto& secondChildren = second->getChildren();
            secondChildren.insert(secondChildren.begin(), first);

            if (i > 0)
            {
                --i;
            }
        }
    }
}

const std::initializer_list<TokenType> Parser::FIRST_START = {
    TokenType::Identifier, TokenType::Main, TokenType::Class};
const std::initializer_list<TokenType> Parser::FIRST_PROGRAM = {
    TokenType::Class, TokenType::Identifier, TokenType::Main};
const std::initializer_list<TokenType> Parser::FIRST_CLASSDECL = {TokenType::Class};
const std::initializer_list<TokenType> Parser::FIRST_CLASSDECLLIST = {TokenType::Class};
const std::initializer_list<TokenType> Parser::FIRST_FUNCDEF = {TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_FUNCDEFLIST = {TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_FUNCHEAD = {TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_FUNCHEADTAIL = {
    TokenType::OpenPar, TokenType::ColonColon};
const std::initializer_list<TokenType> Parser::FIRST_FUNCBODY = {TokenType::Local, TokenType::Do};
const std::initializer_list<TokenType> Parser::FIRST_MEMBERDECL = {
    TokenType::Identifier, TokenType::Integer, TokenType::Float};
const std::initializer_list<TokenType> Parser::FIRST_MEMBERDECLLIST = {
    TokenType::Public, TokenType::Private};
const std::initializer_list<TokenType> Parser::FIRST_MEMBERDECLTAIL = {
    TokenType::OpenPar, TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_VARDECL = {
    TokenType::Identifier, TokenType::Integer, TokenType::Float};
const std::initializer_list<TokenType> Parser::FIRST_VARDECLLIST = {
    TokenType::Identifier, TokenType::Integer, TokenType::Float};
const std::initializer_list<TokenType> Parser::FIRST_TYPE = {
    TokenType::Integer, TokenType::Float, TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_RETURNTYPE = {
    TokenType::Void, TokenType::Integer, TokenType::Float, TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_ARRAYSIZE = {TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_ARRAYSIZEBODY = {
    TokenType::IntNum, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FIRST_ARRAYSIZELIST = {TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_FPARAMS = {
    TokenType::Identifier, TokenType::Integer, TokenType::Float};
const std::initializer_list<TokenType> Parser::FIRST_FPARAMSLIST = {TokenType::Comma};
const std::initializer_list<TokenType> Parser::FIRST_FPARAMSTAIL = {TokenType::Comma};
const std::initializer_list<TokenType> Parser::FIRST_APARAMS = {
    TokenType::OpenPar,
    TokenType::Identifier,
    TokenType::Plus,
    TokenType::IntNum,
    TokenType::Minus,
    TokenType::FloatNum,
    TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_APARAMSLIST = {TokenType::Comma};
const std::initializer_list<TokenType> Parser::FIRST_APARAMSTAIL = {TokenType::Comma};
const std::initializer_list<TokenType> Parser::FIRST_STATEMENT = {
    TokenType::Write,
    TokenType::Return,
    TokenType::Identifier,
    TokenType::If,
    TokenType::Read,
    TokenType::While};
const std::initializer_list<TokenType> Parser::FIRST_STATEMENTLIST = {
    TokenType::Write,
    TokenType::Return,
    TokenType::Identifier,
    TokenType::If,
    TokenType::Read,
    TokenType::While};
const std::initializer_list<TokenType> Parser::FIRST_STATBLOCK = {
    TokenType::Write,
    TokenType::Return,
    TokenType::Identifier,
    TokenType::If,
    TokenType::Do,
    TokenType::Read,
    TokenType::While};
const std::initializer_list<TokenType> Parser::FIRST_STATBLOCKLIST = {
    TokenType::Write,
    TokenType::Return,
    TokenType::Identifier,
    TokenType::If,
    TokenType::Read,
    TokenType::While};
const std::initializer_list<TokenType> Parser::FIRST_IDSTATEMENT = {
    TokenType::OpenPar, TokenType::OpenSqBr, TokenType::Assign, TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_IDSTATEMENTTAIL = {
    TokenType::OpenPar, TokenType::Assign, TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_CALLORSCHAIN = {
    TokenType::Semi, TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_EXPR = {
    TokenType::OpenPar,
    TokenType::Identifier,
    TokenType::Plus,
    TokenType::IntNum,
    TokenType::Minus,
    TokenType::FloatNum,
    TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_EXPRTAIL = {
    TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq};
const std::initializer_list<TokenType> Parser::FIRST_RELEXPR = {
    TokenType::OpenPar,
    TokenType::Identifier,
    TokenType::Plus,
    TokenType::IntNum,
    TokenType::Minus,
    TokenType::FloatNum,
    TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_ARITHEXPR = {
    TokenType::OpenPar,
    TokenType::Identifier,
    TokenType::Plus,
    TokenType::IntNum,
    TokenType::Minus,
    TokenType::FloatNum,
    TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_ARITHEXPRTAIL = {
    TokenType::Or, TokenType::Plus, TokenType::Minus};
const std::initializer_list<TokenType> Parser::FIRST_TERM = {
    TokenType::OpenPar,
    TokenType::Identifier,
    TokenType::Plus,
    TokenType::IntNum,
    TokenType::Minus,
    TokenType::FloatNum,
    TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_TERMTAIL = {
    TokenType::Mult, TokenType::And, TokenType::Div};
const std::initializer_list<TokenType> Parser::FIRST_FACTOR = {
    TokenType::OpenPar,
    TokenType::Identifier,
    TokenType::Plus,
    TokenType::IntNum,
    TokenType::Minus,
    TokenType::FloatNum,
    TokenType::Not};
const std::initializer_list<TokenType> Parser::FIRST_FACTORTAIL = {
    TokenType::OpenPar, TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_VARIABLE = {TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FIRST_VARIABLETAIL = {
    TokenType::OpenPar, TokenType::OpenSqBr, TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_VARDOTID = {TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_VARDOTIDTAIL = {
    TokenType::OpenPar, TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_IDNEST = {TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_INDICE = {TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_INDICELIST = {TokenType::OpenSqBr};
const std::initializer_list<TokenType> Parser::FIRST_CHAINEDCALLS = {TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_DOTCHAIN = {TokenType::Dot};
const std::initializer_list<TokenType> Parser::FIRST_VISIBILITY = {
    TokenType::Public, TokenType::Private};
const std::initializer_list<TokenType> Parser::FIRST_SIGN = {TokenType::Plus, TokenType::Minus};
const std::initializer_list<TokenType> Parser::FIRST_ADDOP = {
    TokenType::Or, TokenType::Plus, TokenType::Minus};
const std::initializer_list<TokenType> Parser::FIRST_MULTOP = {
    TokenType::Mult, TokenType::And, TokenType::Div};
const std::initializer_list<TokenType> Parser::FIRST_RELOP = {
    TokenType::Leq, TokenType::Gt, TokenType::NotEq, TokenType::Lt, TokenType::Eq, TokenType::Geq};
const std::initializer_list<TokenType> Parser::FIRST_INHERITCLAUSE = {TokenType::Inherits};
const std::initializer_list<TokenType> Parser::FIRST_INHERITLIST = {TokenType::Comma};
const std::initializer_list<TokenType> Parser::FIRST_LOCALVARS = {TokenType::Local};

const std::initializer_list<TokenType> Parser::FOLLOW_PROGRAM = {TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_CLASSDECL = {
    TokenType::Class, TokenType::Identifier, TokenType::Main, TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_CLASSDECLLIST = {
    TokenType::Identifier, TokenType::Main, TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_FUNCDEF = {
    TokenType::Identifier, TokenType::Main, TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_FUNCDEFLIST = {
    TokenType::Main, TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_FUNCHEAD = {TokenType::Local, TokenType::Do};
const std::initializer_list<TokenType> Parser::FOLLOW_FUNCHEADTAIL = {
    TokenType::Local, TokenType::Do};
const std::initializer_list<TokenType> Parser::FOLLOW_FUNCBODY = {
    TokenType::Identifier, TokenType::Main, TokenType::EndOfFile};
const std::initializer_list<TokenType> Parser::FOLLOW_MEMBERDECL = {
    TokenType::Public, TokenType::Private, TokenType::CloseCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_MEMBERDECLLIST = {TokenType::CloseCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_MEMBERDECLTAIL = {
    TokenType::Public, TokenType::Private, TokenType::CloseCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_VARDECL = {
    TokenType::Identifier, TokenType::Integer, TokenType::Float, TokenType::Do};
const std::initializer_list<TokenType> Parser::FOLLOW_VARDECLLIST = {TokenType::Do};
const std::initializer_list<TokenType> Parser::FOLLOW_TYPE = {TokenType::Identifier};
const std::initializer_list<TokenType> Parser::FOLLOW_RETURNTYPE = {
    TokenType::Local, TokenType::Do, TokenType::Semi};
const std::initializer_list<TokenType> Parser::FOLLOW_ARRAYSIZE = {
    TokenType::OpenSqBr, TokenType::Semi, TokenType::Comma, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_ARRAYSIZEBODY = {
    TokenType::OpenSqBr, TokenType::Semi, TokenType::Comma, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_ARRAYSIZELIST = {
    TokenType::Semi, TokenType::Comma, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_FPARAMS = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_FPARAMSLIST = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_FPARAMSTAIL = {
    TokenType::Comma, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_APARAMS = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_APARAMSLIST = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_APARAMSTAIL = {
    TokenType::Comma, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_STATEMENT = {
    TokenType::If,
    TokenType::While,
    TokenType::Read,
    TokenType::Write,
    TokenType::Return,
    TokenType::Identifier,
    TokenType::End,
    TokenType::Else};
const std::initializer_list<TokenType> Parser::FOLLOW_STATEMENTLIST = {TokenType::End};
const std::initializer_list<TokenType> Parser::FOLLOW_STATBLOCK = {
    TokenType::Else, TokenType::Semi};
const std::initializer_list<TokenType> Parser::FOLLOW_STATBLOCKLIST = {TokenType::End};
const std::initializer_list<TokenType> Parser::FOLLOW_IDSTATEMENT = {
    TokenType::If,
    TokenType::While,
    TokenType::Read,
    TokenType::Write,
    TokenType::Return,
    TokenType::Identifier,
    TokenType::End,
    TokenType::Else};
const std::initializer_list<TokenType> Parser::FOLLOW_IDSTATEMENTTAIL = {
    TokenType::If,
    TokenType::While,
    TokenType::Read,
    TokenType::Write,
    TokenType::Return,
    TokenType::Identifier,
    TokenType::End,
    TokenType::Else};
const std::initializer_list<TokenType> Parser::FOLLOW_CALLORSCHAIN = {
    TokenType::If,
    TokenType::While,
    TokenType::Read,
    TokenType::Write,
    TokenType::Return,
    TokenType::Identifier,
    TokenType::End,
    TokenType::Else};
const std::initializer_list<TokenType> Parser::FOLLOW_EXPR = {
    TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_EXPRTAIL = {
    TokenType::Semi, TokenType::ClosePar, TokenType::Comma, TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_RELEXPR = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_ARITHEXPR = {
    TokenType::Leq,
    TokenType::Gt,
    TokenType::NotEq,
    TokenType::Lt,
    TokenType::Eq,
    TokenType::Geq,
    TokenType::Semi,
    TokenType::ClosePar,
    TokenType::Comma,
    TokenType::CloseSqBr,
    TokenType::CloseCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_ARITHEXPRTAIL = {
    TokenType::Leq,
    TokenType::Gt,
    TokenType::NotEq,
    TokenType::Lt,
    TokenType::Eq,
    TokenType::Geq,
    TokenType::Semi,
    TokenType::ClosePar,
    TokenType::Comma,
    TokenType::CloseSqBr,
    TokenType::CloseCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_TERM = {
    TokenType::Or,
    TokenType::Plus,
    TokenType::Minus,
    TokenType::Leq,
    TokenType::Gt,
    TokenType::NotEq,
    TokenType::Lt,
    TokenType::Eq,
    TokenType::Geq,
    TokenType::Semi,
    TokenType::ClosePar,
    TokenType::Comma,
    TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_TERMTAIL = {
    TokenType::Or,
    TokenType::Plus,
    TokenType::Minus,
    TokenType::Leq,
    TokenType::Gt,
    TokenType::NotEq,
    TokenType::Lt,
    TokenType::Eq,
    TokenType::Geq,
    TokenType::Semi,
    TokenType::ClosePar,
    TokenType::Comma,
    TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_FACTOR = {
    TokenType::Mult,
    TokenType::And,
    TokenType::Div,
    TokenType::Or,
    TokenType::Plus,
    TokenType::Minus,
    TokenType::Leq,
    TokenType::Gt,
    TokenType::NotEq,
    TokenType::Lt,
    TokenType::Eq,
    TokenType::Geq,
    TokenType::Semi,
    TokenType::ClosePar,
    TokenType::Comma,
    TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_FACTORTAIL = {
    TokenType::Dot,
    TokenType::Mult,
    TokenType::And,
    TokenType::Div,
    TokenType::Or,
    TokenType::Plus,
    TokenType::Minus,
    TokenType::Leq,
    TokenType::Gt,
    TokenType::NotEq,
    TokenType::Lt,
    TokenType::Eq,
    TokenType::Geq,
    TokenType::Semi,
    TokenType::ClosePar,
    TokenType::Comma,
    TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_VARIABLE = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_VARIABLETAIL = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_VARDOTID = {
    TokenType::Dot, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_VARDOTIDTAIL = {
    TokenType::Dot, TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_IDNEST = {
    TokenType::Dot,
    TokenType::Mult,
    TokenType::And,
    TokenType::Div,
    TokenType::Or,
    TokenType::Plus,
    TokenType::Minus,
    TokenType::Leq,
    TokenType::Gt,
    TokenType::NotEq,
    TokenType::Lt,
    TokenType::Eq,
    TokenType::Geq,
    TokenType::Semi,
    TokenType::ClosePar,
    TokenType::Comma,
    TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_INDICE = {
    TokenType::OpenSqBr,
    TokenType::Assign,
    TokenType::Dot,
    TokenType::Semi,
    TokenType::Comma,
    TokenType::ClosePar,
    TokenType::Mult,
    TokenType::And,
    TokenType::Div,
    TokenType::Or,
    TokenType::Plus,
    TokenType::Minus,
    TokenType::Leq,
    TokenType::Gt,
    TokenType::NotEq,
    TokenType::Lt,
    TokenType::Eq,
    TokenType::Geq,
    TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_INDICELIST = {
    TokenType::Assign,
    TokenType::Dot,
    TokenType::Semi,
    TokenType::Comma,
    TokenType::ClosePar,
    TokenType::OpenPar,
    TokenType::Mult,
    TokenType::And,
    TokenType::Div,
    TokenType::Or,
    TokenType::Plus,
    TokenType::Minus,
    TokenType::Leq,
    TokenType::Gt,
    TokenType::NotEq,
    TokenType::Lt,
    TokenType::Eq,
    TokenType::Geq,
    TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_CHAINEDCALLS = {
    TokenType::Mult,
    TokenType::And,
    TokenType::Div,
    TokenType::Or,
    TokenType::Plus,
    TokenType::Minus,
    TokenType::Leq,
    TokenType::Gt,
    TokenType::NotEq,
    TokenType::Lt,
    TokenType::Eq,
    TokenType::Geq,
    TokenType::Semi,
    TokenType::ClosePar,
    TokenType::Comma,
    TokenType::CloseSqBr};
const std::initializer_list<TokenType> Parser::FOLLOW_DOTCHAIN = {TokenType::ClosePar};
const std::initializer_list<TokenType> Parser::FOLLOW_VISIBILITY = {
    TokenType::Identifier, TokenType::Integer, TokenType::Float};
const std::initializer_list<TokenType> Parser::FOLLOW_SIGN = {
    TokenType::OpenPar,
    TokenType::Identifier,
    TokenType::Plus,
    TokenType::IntNum,
    TokenType::Minus,
    TokenType::FloatNum,
    TokenType::Not};
const std::initializer_list<TokenType> Parser::FOLLOW_ADDOP = {
    TokenType::OpenPar,
    TokenType::Identifier,
    TokenType::Plus,
    TokenType::IntNum,
    TokenType::Minus,
    TokenType::FloatNum,
    TokenType::Not};
const std::initializer_list<TokenType> Parser::FOLLOW_MULTOP = {
    TokenType::OpenPar,
    TokenType::Identifier,
    TokenType::Plus,
    TokenType::IntNum,
    TokenType::Minus,
    TokenType::FloatNum,
    TokenType::Not};
const std::initializer_list<TokenType> Parser::FOLLOW_RELOP = {
    TokenType::OpenPar,
    TokenType::Identifier,
    TokenType::Plus,
    TokenType::IntNum,
    TokenType::Minus,
    TokenType::FloatNum,
    TokenType::Not};
const std::initializer_list<TokenType> Parser::FOLLOW_INHERITCLAUSE = {TokenType::OpenCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_INHERITLIST = {TokenType::OpenCubr};
const std::initializer_list<TokenType> Parser::FOLLOW_LOCALVARS = {TokenType::Do};

Parser::Parser(
    Lexer& lexer,
    Arena& arena,
    const std::filesystem::path& outBase,
    bool shouldLogDerivation,
    bool shouldLogErrors,
    std::vector<std::string>* errorList
)
    : lexer_(lexer)
    , arena_(arena)
    , astRoot_(nullptr)
    , previous_(nullptr)
    , next_(nullptr)
    , hasError_(false)
    , shouldLogDerivation_(shouldLogDerivation)
    , shouldLogErrors_(shouldLogErrors)
    , errorList_(errorList)
{
    if (shouldLogDerivation_)
    {
        derivation_.open(std::filesystem::path(outBase).replace_extension(".outderivation"));
    }
    if (shouldLogErrors_)
    {
        errors_.open(std::filesystem::path(outBase).replace_extension(".outsyntaxerrors"));
    }
}

void Parser::parse()
{
    astRoot_ = START();

    const Token* current = lookahead();
    if ((current != nullptr) && current->type != TokenType::EndOfFile)
    {
        syntaxError("Unexpected tokens after end of program");
    }

    derivation_.flush();
    errors_.flush();
}

auto Parser::lookahead() -> Token*
{
    if (next_ != nullptr)
    {
        return next_;
    }

    do
    {
        next_ = lexer_.nextToken();
    } while (next_->type == TokenType::InlineComment || next_->type == TokenType::BlockComment);

    return next_;
}

void Parser::skipErrors(
    const std::initializer_list<TokenType>& syncSet
)
{
    Token* current = nullptr;

    do
    {
        current = lookahead();

        if (std::ranges::contains(syncSet, current->type))
        {
            return;
        }

        previous_ = current;
        next_ = nullptr;
    } while ((current != nullptr) && current->type != TokenType::EndOfFile);
}

void Parser::skipErrorsToFirstOrFollow(
    const std::initializer_list<TokenType>& firstSet,
    const std::initializer_list<TokenType>& followSet
)
{
    Token* current = nullptr;

    do
    {
        current = lookahead();

        if (std::ranges::contains(firstSet, current->type) ||
            std::ranges::contains(followSet, current->type))
        {
            return;
        }

        previous_ = current;
        next_ = nullptr;
    } while ((current != nullptr) && current->type != TokenType::EndOfFile);
}

auto Parser::match(
    TokenType type
) -> bool
{
    Token* current = lookahead();
    if ((current != nullptr) && current->type == type)
    {
        previous_ = current;
        next_ = nullptr;
        return true;
    }

    return false;
}

auto Parser::matchOneOf(
    const std::initializer_list<TokenType>& types
) -> bool
{
    return std::ranges::any_of(types, [this](TokenType type) -> bool { return match(type); });
}

void Parser::writeDerivation(
    std::string_view production
)
{
    if (not shouldLogDerivation_)
    {
        return;
    }

    derivation_.append(production.data(), production.size());
    derivation_.append('\n');
}

void Parser::syntaxError(
    std::string_view message, bool usePrevious
)
{
    hasError_ = true;

    Token* errorToken = usePrevious ? previous_ : lookahead();

    if (errorToken != nullptr)
    {
        parseErrors_.push_back(
            ParseError{
                .line = errorToken->line,
                .column = errorToken->column,
                .length = errorToken->lexeme.size(),
                .message = std::string(message),
                .found = std::string(errorToken->lexeme),
                .endOfFile = false}
        );

        auto errorMessage = std::format(
            "Syntax error at line {}, column {}, size {}: {} (found: \"{}\")",
            errorToken->line,
            errorToken->column,
            errorToken->lexeme.size(),
            message,
            errorToken->lexeme
        );
        if (shouldLogErrors_)
        {
            errors_.append(errorMessage.data(), errorMessage.size());
            errors_.append('\n');
        }
        if (errorList_ != nullptr)
        {
            errorList_->push_back(errorMessage);
        }
    }
    else
    {
        parseErrors_.push_back(
            ParseError{
                .line = 0,
                .column = 0,
                .length = 0,
                .message = std::string(message),
                .found = {},
                .endOfFile = true}
        );

        auto errorMessage = std::format("Syntax error at end of file: {}", message);
        if (shouldLogErrors_)
        {
            errors_.append(errorMessage.data(), errorMessage.size());
            errors_.append('\n');
        }
        if (errorList_ != nullptr)
        {
            errorList_->push_back(errorMessage);
        }
    }
}

auto Parser::expect(
    TokenType type, std::string_view message, bool usePrevious
) -> bool
{
    if (match(type))
    {
        return true;
    }
    syntaxError(message, usePrevious);
    return false;
}

auto Parser::expectWithSkip(
    TokenType type,
    std::string_view message,
    const std::initializer_list<TokenType>& syncSet,
    bool usePrevious
) -> bool
{
    if (match(type))
    {
        return true;
    }
    syntaxError(message, usePrevious);
    skipErrors(syncSet);
    return false;
}

auto Parser::expectWithSkipToFirstOrFollow(
    TokenType type,
    std::string_view message,
    const std::initializer_list<TokenType>& firstSet,
    const std::initializer_list<TokenType>& followSet,
    bool usePrevious
) -> bool
{
    if (match(type))
    {
        return true;
    }
    syntaxError(message, usePrevious);
    skipErrorsToFirstOrFollow(firstSet, followSet);
    return false;
}

template <std::invocable Func>
void Parser::parseList(
    TokenType triggerToken,
    std::string_view epsilonProduction,
    std::string_view recursiveProduction,
    Func elementParser
)
{
    while (true)
    {
        const Token* current = lookahead();

        if (!current || current->type != triggerToken)
        {
            writeDerivation(epsilonProduction);
            break;
        }

        writeDerivation(recursiveProduction);
        elementParser();
    }
}

template <std::invocable Func>
void Parser::parseListMultiToken(
    const std::initializer_list<TokenType>& triggerTokens,
    std::string_view epsilonProduction,
    std::string_view recursiveProduction,
    Func elementParser
)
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

void Parser::matchTerminal(
    const std::initializer_list<TokenType>& types,
    std::string_view production,
    std::string_view errorMessage
)
{
    writeDerivation(production);

    if (!matchOneOf(types))
    {
        syntaxError(errorMessage);
    }
}

void Parser::matchTerminalWithDerivation(
    const std::initializer_list<std::tuple<TokenType, std::string_view>>& typesAndProductions,
    std::string_view errorMessage
)
{
    for (const auto& [type, production] : typesAndProductions)
    {
        if (match(type))
        {
            writeDerivation(production);
            return;
        }
    }

    syntaxError(errorMessage);
}

void Parser::matchTerminalWithDerivationAndSkipToFirstOrFollow(
    const std::initializer_list<std::tuple<TokenType, std::string_view>>& typesAndProductions,
    std::string_view errorMessage,
    const std::initializer_list<TokenType>& firstSet,
    const std::initializer_list<TokenType>& followSet,
    bool usePrevious
)
{
    for (const auto& [type, production] : typesAndProductions)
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

auto Parser::checkToken(
    TokenType type
) -> bool
{
    const Token* current = lookahead();
    return (current != nullptr) && current->type == type;
}

auto Parser::checkOneOf(
    const std::initializer_list<TokenType>& types
) -> bool
{
    const Token* current = lookahead();
    if (current == nullptr)
    {
        return false;
    }

    return std::ranges::any_of(types, [current](TokenType type) -> bool {
        return current->type == type;
    });
}

auto Parser::START() -> ASTNode*
{
    writeDerivation("START -> PROGRAM eof");
    return PROGRAM();
}

auto Parser::PROGRAM() -> ASTNode*
{
    writeDerivation("PROGRAM -> CLASSDECLLIST FUNCDEFLIST main FUNCBODY");

    auto* classList = CLASSDECLLIST();
    auto* funcDefList = FUNCDEFLIST();
    auto* prog = make<ProgNode>(classList, funcDefList);

    expectWithSkipToFirstOrFollow(
        TokenType::Main, "Expected 'main'", FIRST_FUNCBODY, FOLLOW_PROGRAM
    );
    prog->addChild(FUNCBODY());

    return prog;
}

auto Parser::CLASSDECL() -> ASTNode*
{
    writeDerivation("CLASSDECL -> class id INHERITCLAUSE lcubr MEMBERDECLLIST rcubr semi");

    if (!match(TokenType::Class))
    {
        syntaxError("Expected 'class'");
        skipErrorsToFirstOrFollow({}, FOLLOW_CLASSDECL);
        return nullptr;
    }

    auto* classNode = makeNode<ClassDeclNode>();

    Token* idToken = lookahead();
    if (expectWithSkipToFirstOrFollow(
            TokenType::Identifier,
            "Expected class identifier",
            FIRST_INHERITCLAUSE,
            FOLLOW_CLASSDECL
        ))
    {
        classNode->addChild(setLocationFromToken<IdNode>(idToken));
    }

    auto* inherit = INHERITCLAUSE();
    if (inherit != nullptr)
    {
        classNode->addChild(inherit);
    }
    expectWithSkipToFirstOrFollow(
        TokenType::OpenCubr,
        "Expected '{' after class declaration",
        FIRST_MEMBERDECLLIST,
        FOLLOW_CLASSDECL
    );
    auto* members = MEMBERDECLLIST();
    if (members != nullptr)
    {
        classNode->addChild(members);
    }
    expectWithSkipToFirstOrFollow(
        TokenType::CloseCubr, "Expected '}' after class members", {}, FOLLOW_CLASSDECL, true
    );
    expectWithSkipToFirstOrFollow(
        TokenType::Semi, "Expected ';' after class declaration", {}, FOLLOW_CLASSDECL, true
    );

    return classNode;
}

auto Parser::FUNCDEF() -> ASTNode*
{
    writeDerivation("FUNCDEF -> FUNCHEAD FUNCBODY");

    auto* head = FUNCHEAD();
    auto* funcNode = makeNode<FuncDefNode>();

    if (head != nullptr)
    {
        for (auto* child : head->getChildren())
        {
            funcNode->addChild(child);
        }
    }

    auto* body = FUNCBODY();
    if (body != nullptr)
    {
        funcNode->addChild(body);
    }

    return funcNode;
}

auto Parser::FUNCHEAD() -> ASTNode*
{
    writeDerivation("FUNCHEAD -> id FUNCHEADTAIL");

    Token* scopeOrFuncToken = lookahead();
    auto* container = makeNode<StatBlockNode>();

    if (expectWithSkipToFirstOrFollow(
            TokenType::Identifier,
            "Expected function identifier",
            FIRST_FUNCHEADTAIL,
            FOLLOW_FUNCHEAD
        ))
    {
        auto* tail = FUNCHEADTAIL(scopeOrFuncToken);
        if (tail != nullptr)
        {
            for (auto* child : tail->getChildren())
            {
                container->addChild(child);
            }
        }
    }

    return container;
}

auto Parser::FUNCHEADTAIL(
    Token* scopeOrFuncToken
) -> ASTNode*
{
    auto* container = makeNode<StatBlockNode>();

    auto* scopeSpec = makeNode<ScopeSpecNode>();
    ASTNode* funcName = nullptr;

    if (checkToken(TokenType::ColonColon))
    {
        writeDerivation("FUNCHEADTAIL -> sr id lpar FPARAMS rpar colon RETURNTYPE");
        match(TokenType::ColonColon);

        scopeSpec->addChild(setLocationFromToken<IdNode>(scopeOrFuncToken));

        Token* funcToken = lookahead();
        if (expectWithSkipToFirstOrFollow(
                TokenType::Identifier,
                "Expected method identifier after '::'",
                FIRST_FPARAMS,
                FOLLOW_FUNCHEADTAIL
            ))
        {
            funcName = setLocationFromToken<IdNode>(funcToken);
        }
    }
    else
    {
        writeDerivation("FUNCHEADTAIL -> lpar FPARAMS rpar colon RETURNTYPE");
        funcName = setLocationFromToken<IdNode>(scopeOrFuncToken);
    }

    expectWithSkipToFirstOrFollow(
        TokenType::OpenPar, "Expected '(' in function header", FIRST_FPARAMS, FOLLOW_FUNCHEADTAIL
    );
    auto* params = FPARAMS();
    expectWithSkipToFirstOrFollow(
        TokenType::ClosePar,
        "Expected ')' after parameters",
        FIRST_RETURNTYPE,
        FOLLOW_FUNCHEADTAIL,
        true
    );
    expectWithSkipToFirstOrFollow(
        TokenType::Colon,
        "Expected ':' before return type",
        FIRST_RETURNTYPE,
        FOLLOW_FUNCHEADTAIL,
        true
    );
    auto* returnType = RETURNTYPE();

    container->addChild(returnType);
    container->addChild(scopeSpec);
    container->addChild(funcName);
    container->addChild(params);

    return container;
}

auto Parser::FUNCBODY() -> ASTNode*
{
    writeDerivation("FUNCBODY -> LOCALVARS do STATEMENTLIST end");

    auto* statBlock = makeNode<StatBlockNode>();

    auto* localVars = LOCALVARS();
    if (localVars != nullptr)
    {
        for (auto* varDecl : localVars->getChildren())
        {
            statBlock->addChild(varDecl);
        }
    }

    expectWithSkipToFirstOrFollow(
        TokenType::Do,
        "Expected 'do' at start of function body",
        FIRST_STATEMENTLIST,
        FOLLOW_FUNCBODY
    );

    auto* statements = STATEMENTLIST();
    if (statements != nullptr)
    {
        for (auto* stmt : statements->getChildren())
        {
            statBlock->addChild(stmt);
        }
    }

    expectWithSkipToFirstOrFollow(
        TokenType::End, "Expected 'end' at end of function body", {}, FOLLOW_FUNCBODY, true
    );

    return statBlock;
}

auto Parser::VARDECL() -> ASTNode*
{
    writeDerivation("VARDECL -> TYPE id ARRAYSIZELIST semi");

    auto* varDecl = makeNode<VarDeclNode>();

    auto* typeNode = TYPE();
    varDecl->addChild(typeNode);

    Token* idToken = lookahead();
    if (expectWithSkipToFirstOrFollow(
            TokenType::Identifier,
            "Expected identifier in variable declaration",
            FIRST_ARRAYSIZELIST,
            FOLLOW_VARDECL
        ))
    {
        varDecl->addChild(setLocationFromToken<IdNode>(idToken));
    }

    auto* dimList = ARRAYSIZELIST();
    if (dimList != nullptr && !dimList->getChildren().empty())
    {
        varDecl->addChild(dimList);
    }

    expectWithSkipToFirstOrFollow(
        TokenType::Semi, "Expected ';' after variable declaration", {}, FOLLOW_VARDECL, true
    );

    return varDecl;
}

auto Parser::MEMBERDECL() -> ASTNode*
{
    Token* current = lookahead();

    if (current == nullptr)
    {
        syntaxError("Expected member declaration");
        return nullptr;
    }

    switch (current->type)
    {
    case TokenType::Identifier: {
        writeDerivation("MEMBERDECL -> id MEMBERDECLTAIL");
        match(TokenType::Identifier);
        return MEMBERDECLTAIL(current);
    }

    case TokenType::Integer: {
        writeDerivation("MEMBERDECL -> integer id ARRAYSIZELIST semi");
        Token* typeToken = current;
        match(TokenType::Integer);
        Token* idToken = lookahead();
        expectWithSkipToFirstOrFollow(
            TokenType::Identifier,
            "Expected identifier after 'integer'",
            FIRST_ARRAYSIZELIST,
            FOLLOW_MEMBERDECL
        );
        auto* dimList = ARRAYSIZELIST();
        expectWithSkipToFirstOrFollow(
            TokenType::Semi, "Expected ';' after member declaration", {}, FOLLOW_MEMBERDECL, true
        );
        auto* typeNode = setLocationFromToken<TypeNode>(typeToken);
        auto* idNode = setLocationFromToken<IdNode>(idToken);
        if (dimList != nullptr && dimList->getChildren().empty())
        {
            return make<VarDeclNode>(typeNode, idNode);
        }
        return make<VarDeclNode>(typeNode, idNode, dimList);
    }

    case TokenType::Float: {
        writeDerivation("MEMBERDECL -> float id ARRAYSIZELIST semi");
        Token* typeToken = current;
        match(TokenType::Float);
        Token* idToken = lookahead();
        expectWithSkipToFirstOrFollow(
            TokenType::Identifier,
            "Expected identifier after 'float'",
            FIRST_ARRAYSIZELIST,
            FOLLOW_MEMBERDECL
        );
        auto* dimList = ARRAYSIZELIST();
        expectWithSkipToFirstOrFollow(
            TokenType::Semi, "Expected ';' after member declaration", {}, FOLLOW_MEMBERDECL, true
        );
        auto* typeNode = setLocationFromToken<TypeNode>(typeToken);
        auto* idNode = setLocationFromToken<IdNode>(idToken);
        if (dimList != nullptr && dimList->getChildren().empty())
        {
            return make<VarDeclNode>(typeNode, idNode);
        }
        return make<VarDeclNode>(typeNode, idNode, dimList);
    }

    default:
        syntaxError("Expected type or identifier in member declaration");
        skipErrorsToFirstOrFollow({}, FOLLOW_MEMBERDECL);
        return nullptr;
    }
}

auto Parser::MEMBERDECLTAIL(
    Token* typeToken
) -> ASTNode*
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("MEMBERDECLTAIL -> lpar FPARAMS rpar colon RETURNTYPE semi");
        match(TokenType::OpenPar);
        auto* params = FPARAMS();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar,
            "Expected ')' after parameters",
            FIRST_RETURNTYPE,
            FOLLOW_MEMBERDECLTAIL,
            true
        );
        expectWithSkipToFirstOrFollow(
            TokenType::Colon,
            "Expected ':' before return type",
            FIRST_RETURNTYPE,
            FOLLOW_MEMBERDECLTAIL,
            true
        );
        auto* returnType = RETURNTYPE();
        expectWithSkipToFirstOrFollow(
            TokenType::Semi,
            "Expected ';' after member function declaration",
            {},
            FOLLOW_MEMBERDECLTAIL,
            true
        );

        auto* funcDecl = makeNode<FuncDeclNode>();
        funcDecl->addChild(returnType);
        funcDecl->addChild(setLocationFromToken<IdNode>(typeToken));

        auto* paramList = makeNode<FParamListNode>();
        if (params != nullptr)
        {
            for (auto* param : params->getChildren())
            {
                paramList->addChild(param);
            }
        }
        funcDecl->addChild(paramList);
        return funcDecl;
    }

    if (checkToken(TokenType::Identifier))
    {
        writeDerivation("MEMBERDECLTAIL -> id ARRAYSIZELIST semi");
        Token* idToken = lookahead();
        match(TokenType::Identifier);
        auto* dimList = ARRAYSIZELIST();
        expectWithSkipToFirstOrFollow(
            TokenType::Semi,
            "Expected ';' after member variable declaration",
            {},
            FOLLOW_MEMBERDECLTAIL,
            true
        );
        auto* typeNode = setLocationFromToken<TypeNode>(typeToken);
        auto* idNode = setLocationFromToken<IdNode>(idToken);
        if (dimList != nullptr && dimList->getChildren().empty())
        {
            return make<VarDeclNode>(typeNode, idNode);
        }
        return make<VarDeclNode>(typeNode, idNode, dimList);
    }

    syntaxError("Expected variable or function declaration");
    skipErrorsToFirstOrFollow({}, FOLLOW_MEMBERDECLTAIL);
    return nullptr;
}

auto Parser::TYPE() -> ASTNode*
{
    Token* typeToken = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow(
        {{TokenType::Integer, "TYPE -> integer"},
         {TokenType::Float, "TYPE -> float"},
         {TokenType::Identifier, "TYPE -> id"}},
        "Expected type",
        {},
        FOLLOW_TYPE
    );

    if (typeToken != nullptr)
    {
        return setLocationFromToken<TypeNode>(typeToken);
    }
    return makeNode<TypeNode>();
}

auto Parser::RETURNTYPE() -> ASTNode*
{
    if (checkToken(TokenType::Void))
    {
        writeDerivation("RETURNTYPE -> void");
        Token* voidToken = lookahead();
        match(TokenType::Void);
        return setLocationFromToken<TypeNode>(voidToken);
    }

    writeDerivation("RETURNTYPE -> TYPE");
    return TYPE();
}

auto Parser::ARRAYSIZE() -> ASTNode*
{
    writeDerivation("ARRAYSIZE -> lsqbr ARRAYSIZEBODY");
    expectWithSkipToFirstOrFollow(
        TokenType::OpenSqBr, "Expected '['", FIRST_ARRAYSIZEBODY, FOLLOW_ARRAYSIZE
    );
    return ARRAYSIZEBODY();
}

auto Parser::ARRAYSIZEBODY() -> ASTNode*
{
    if (checkToken(TokenType::IntNum))
    {
        writeDerivation("ARRAYSIZEBODY -> intlit rsqbr");
        Token* sizeToken = lookahead();
        match(TokenType::IntNum);
        expectWithSkipToFirstOrFollow(
            TokenType::CloseSqBr, "Expected ']'", {}, FOLLOW_ARRAYSIZEBODY
        );
        return setLocationFromToken<DimNode>(sizeToken);
    }

    writeDerivation("ARRAYSIZEBODY -> rsqbr");
    expectWithSkipToFirstOrFollow(TokenType::CloseSqBr, "Expected ']'", {}, FOLLOW_ARRAYSIZEBODY);
    return makeNode<DimNode>();
}

auto Parser::FPARAMS() -> ASTNode*
{
    auto* paramList = makeNode<FParamListNode>();

    if (!checkOneOf({TokenType::Integer, TokenType::Float, TokenType::Identifier}))
    {
        writeDerivation("FPARAMS -> EPSILON");
        return paramList;
    }

    writeDerivation("FPARAMS -> TYPE id ARRAYSIZELIST FPARAMSLIST");

    auto* fparam = makeNode<FParamNode>();

    auto* typeNode = TYPE();
    fparam->addChild(typeNode);

    Token* idToken = lookahead();
    if (expectWithSkipToFirstOrFollow(
            TokenType::Identifier,
            "Expected parameter identifier",
            FIRST_ARRAYSIZELIST,
            FOLLOW_FPARAMS
        ))
    {
        fparam->addChild(setLocationFromToken<IdNode>(idToken));
    }

    auto* dimList = ARRAYSIZELIST();
    if (dimList != nullptr && !dimList->getChildren().empty())
    {
        fparam->addChild(dimList);
    }

    paramList->addChild(fparam);

    auto* rest = FPARAMSLIST();
    if (rest != nullptr)
    {
        for (auto* child : rest->getChildren())
        {
            paramList->addChild(child);
        }
    }

    return paramList;
}

auto Parser::FPARAMSTAIL() -> ASTNode*
{
    writeDerivation("FPARAMSTAIL -> comma TYPE id ARRAYSIZELIST");
    expectWithSkipToFirstOrFollow(TokenType::Comma, "Expected ','", FIRST_TYPE, FOLLOW_FPARAMSTAIL);
    auto* type = TYPE();
    Token* idToken = lookahead();
    expectWithSkipToFirstOrFollow(
        TokenType::Identifier,
        "Expected parameter identifier",
        FIRST_ARRAYSIZELIST,
        FOLLOW_FPARAMSTAIL
    );
    auto* dimList = ARRAYSIZELIST();
    auto* idNode = setLocationFromToken<IdNode>(idToken);
    auto* fparam = makeNode<FParamNode>();
    fparam->addChild(type);
    fparam->addChild(idNode);
    if (dimList != nullptr && !dimList->getChildren().empty())
    {
        fparam->addChild(dimList);
    }
    return fparam;
}

auto Parser::APARAMS() -> ASTNode*
{
    if (!checkOneOf(
            {TokenType::IntNum,
             TokenType::FloatNum,
             TokenType::OpenPar,
             TokenType::Identifier,
             TokenType::Plus,
             TokenType::Minus,
             TokenType::Not}
        ))
    {
        writeDerivation("APARAMS -> EPSILON");
        return makeNode<AParamsNode>();
    }

    writeDerivation("APARAMS -> EXPR APARAMSLIST");
    auto* expr = EXPR();
    auto* restArgs = APARAMSLIST();

    auto* argList = makeNode<AParamsNode>();
    argList->addChild(expr);
    if (restArgs != nullptr)
    {
        for (auto* child : restArgs->getChildren())
        {
            argList->addChild(child);
        }
    }
    return argList;
}

auto Parser::APARAMSTAIL() -> ASTNode*
{
    writeDerivation("APARAMSTAIL -> comma EXPR");
    expectWithSkipToFirstOrFollow(TokenType::Comma, "Expected ','", FIRST_EXPR, FOLLOW_APARAMSTAIL);
    return EXPR();
}

auto Parser::STATEMENT() -> ASTNode*
{
    Token* current = lookahead();

    if (current == nullptr)
    {
        syntaxError("Expected statement");
        return nullptr;
    }

    switch (current->type)
    {
    case TokenType::Identifier: {
        writeDerivation("STATEMENT -> id IDSTATEMENT");
        Token* idToken = current;
        match(TokenType::Identifier);
        auto* idNode = setLocationFromToken<IdNode>(idToken);
        auto* indices = INDICELIST();
        return IDSTATEMENTTAIL(idNode, indices);
    }

    case TokenType::If: {
        writeDerivation("STATEMENT -> if lpar EXPR rpar then STATBLOCK else STATBLOCK semi");
        match(TokenType::If);
        expectWithSkipToFirstOrFollow(
            TokenType::OpenPar, "Expected '(' after 'if'", FIRST_EXPR, FOLLOW_STATEMENT
        );
        auto* cond = EXPR();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar,
            "Expected ')' after condition",
            FIRST_STATBLOCK,
            FOLLOW_STATEMENT,
            true
        );
        expectWithSkipToFirstOrFollow(
            TokenType::Then, "Expected 'then'", FIRST_STATBLOCK, FOLLOW_STATEMENT, true
        );
        auto* thenBlock = STATBLOCK();
        expectWithSkipToFirstOrFollow(
            TokenType::Else, "Expected 'else'", FIRST_STATBLOCK, FOLLOW_STATEMENT, true
        );
        auto* elseBlock = STATBLOCK();
        expectWithSkipToFirstOrFollow(
            TokenType::Semi, "Expected ';' after if statement", {}, FOLLOW_STATEMENT, true
        );
        return make<IfStatNode>(cond, thenBlock, elseBlock);
    }

    case TokenType::While: {
        writeDerivation("STATEMENT -> while lpar EXPR rpar STATBLOCK semi");
        match(TokenType::While);
        expectWithSkipToFirstOrFollow(
            TokenType::OpenPar, "Expected '(' after 'while'", FIRST_EXPR, FOLLOW_STATEMENT
        );
        auto* cond = EXPR();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar,
            "Expected ')' after condition",
            FIRST_STATBLOCK,
            FOLLOW_STATEMENT,
            true
        );
        auto* body = STATBLOCK();
        expectWithSkipToFirstOrFollow(
            TokenType::Semi, "Expected ';' after while statement", {}, FOLLOW_STATEMENT, true
        );
        return make<WhileStatNode>(cond, body);
    }

    case TokenType::Read: {
        writeDerivation("STATEMENT -> read lpar VARIABLE rpar semi");
        match(TokenType::Read);
        expectWithSkipToFirstOrFollow(
            TokenType::OpenPar, "Expected '(' after 'read'", FIRST_VARIABLE, FOLLOW_STATEMENT
        );
        auto* var = VARIABLE();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar, "Expected ')' after variable", {}, FOLLOW_STATEMENT, true
        );
        expectWithSkipToFirstOrFollow(
            TokenType::Semi, "Expected ';' after read statement", {}, FOLLOW_STATEMENT, true
        );
        return make<GetStatNode>(var);
    }

    case TokenType::Write: {
        writeDerivation("STATEMENT -> write lpar EXPR rpar semi");
        match(TokenType::Write);
        expectWithSkipToFirstOrFollow(
            TokenType::OpenPar, "Expected '(' after 'write'", FIRST_EXPR, FOLLOW_STATEMENT
        );
        auto* expr = EXPR();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar, "Expected ')' after expression", {}, FOLLOW_STATEMENT, true
        );
        expectWithSkipToFirstOrFollow(
            TokenType::Semi, "Expected ';' after write statement", {}, FOLLOW_STATEMENT, true
        );
        return make<PutStatNode>(expr);
    }

    case TokenType::Return: {
        writeDerivation("STATEMENT -> return lpar EXPR rpar semi");
        match(TokenType::Return);
        expectWithSkipToFirstOrFollow(
            TokenType::OpenPar, "Expected '(' after 'return'", FIRST_EXPR, FOLLOW_STATEMENT
        );
        auto* expr = EXPR();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar, "Expected ')' after expression", {}, FOLLOW_STATEMENT, true
        );
        expectWithSkipToFirstOrFollow(
            TokenType::Semi, "Expected ';' after return statement", {}, FOLLOW_STATEMENT, true
        );
        return make<ReturnStatNode>(expr);
    }

    default:
        syntaxError("Expected statement");
        skipErrorsToFirstOrFollow({}, FOLLOW_STATEMENT);
        return nullptr;
    }
}

auto Parser::IDSTATEMENT() -> ASTNode*
{
    writeDerivation("IDSTATEMENT -> INDICELIST IDSTATEMENTTAIL");
    auto* indices = INDICELIST();
    auto* tail = IDSTATEMENTTAIL();
    if (tail != nullptr)
    {
        if (indices != nullptr)
        {
            tail->addChild(indices);
        }
        return tail;
    }
    return indices;
}

auto Parser::IDSTATEMENTTAIL() -> ASTNode*
{
    const Token* current = lookahead();

    if (current == nullptr)
    {
        syntaxError("Expected assignment, function call, or member access");
        return nullptr;
    }

    switch (current->type)
    {
    case TokenType::Assign: {
        writeDerivation("IDSTATEMENTTAIL -> assign EXPR semi");
        match(TokenType::Assign);
        auto* expr = EXPR();
        expectWithSkipToFirstOrFollow(
            TokenType::Semi, "Expected ';' after assignment", {}, FOLLOW_IDSTATEMENTTAIL, true
        );
        return make<AssignStatNode>(expr);
    }

    case TokenType::OpenPar: {
        writeDerivation("IDSTATEMENTTAIL -> lpar APARAMS rpar CALLORSCHAIN");
        match(TokenType::OpenPar);
        auto* args = APARAMS();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar,
            "Expected ')' after arguments",
            FIRST_CALLORSCHAIN,
            FOLLOW_IDSTATEMENTTAIL,
            true
        );
        auto* chain = CALLORSCHAIN();
        auto* funcCall = make<FCallNode>(args);
        if (chain != nullptr)
        {
            chain->addChild(funcCall);
            return chain;
        }
        return funcCall;
    }

    case TokenType::Dot: {
        writeDerivation("IDSTATEMENTTAIL -> dot id IDSTATEMENT");
        match(TokenType::Dot);
        Token* idToken = lookahead();
        expectWithSkipToFirstOrFollow(
            TokenType::Identifier,
            "Expected identifier after '.'",
            FIRST_IDSTATEMENT,
            FOLLOW_IDSTATEMENTTAIL
        );
        auto* nextIdNode = setLocationFromToken<IdNode>(idToken);
        auto* nextIndices = INDICELIST();
        auto* nextTail = IDSTATEMENTTAIL(nextIdNode, nextIndices);

        return nextTail;
    }

    default:
        syntaxError("Expected '=', '(', or '.' after identifier", true);
        skipErrorsToFirstOrFollow({}, FOLLOW_IDSTATEMENTTAIL);
        return nullptr;
    }
}

auto Parser::IDSTATEMENTTAIL(
    ASTNode* idNode, ASTNode* indices
) -> ASTNode*
{
    if (checkToken(TokenType::Assign))
    {
        writeDerivation("IDSTATEMENTTAIL -> assign EXPR semi");
        match(TokenType::Assign);
        auto* expr = EXPR();
        expectWithSkipToFirstOrFollow(
            TokenType::Semi, "Expected ';' after assignment", {}, FOLLOW_IDSTATEMENTTAIL, true
        );

        ASTNode* lvalue = idNode;
        if (indices != nullptr && indices->getChildren().size() > 0)
        {
            lvalue = make<DataMemberNode>(idNode, indices);
        }
        return make<AssignStatNode>(lvalue, expr);
    }

    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("IDSTATEMENTTAIL -> lpar APARAMS rpar CALLORSCHAIN");
        match(TokenType::OpenPar);
        auto* args = APARAMS();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar,
            "Expected ')' after arguments",
            FIRST_CALLORSCHAIN,
            FOLLOW_IDSTATEMENTTAIL,
            true
        );
        auto* chain = CALLORSCHAIN();
        auto* funcCall = make<FCallNode>(args);

        ASTNode* accessor = idNode;
        if (indices != nullptr && indices->getChildren().size() > 0)
        {
            accessor = make<DataMemberNode>(idNode, indices);
        }
        funcCall->addChild(accessor);

        if (chain != nullptr)
        {
            chain->addChild(funcCall);
            return chain;
        }
        return funcCall;
    }

    if (checkToken(TokenType::Dot))
    {
        writeDerivation("IDSTATEMENTTAIL -> dot id IDSTATEMENT");
        match(TokenType::Dot);
        Token* nextIdToken = lookahead();
        expectWithSkipToFirstOrFollow(
            TokenType::Identifier,
            "Expected identifier after '.'",
            FIRST_IDSTATEMENT,
            FOLLOW_IDSTATEMENTTAIL
        );

        auto* nextIdNode = setLocationFromToken<IdNode>(nextIdToken);
        auto* nextIndices = INDICELIST();
        auto* nextTail = IDSTATEMENTTAIL(nextIdNode, nextIndices);

        ASTNode* accessor = idNode;
        if (indices != nullptr && indices->getChildren().size() > 0)
        {
            accessor = make<DataMemberNode>(idNode, indices);
        }

        if (nextTail != nullptr && nextTail->getType() == ASTNodeType::AssignStat)
        {
            auto& children = nextTail->getChildren();
            if (children.size() >= 2)
            {
                auto prependAccessor = [&](auto&& self, ASTNode* lhsRoot) -> ASTNode* {
                    if (lhsRoot == nullptr)
                    {
                        return make<DotNode>(accessor, nextIdNode);
                    }

                    if (lhsRoot->getType() == ASTNodeType::Dot)
                    {
                        auto dotChildren = lhsRoot->getChildren();
                        if (dotChildren.size() >= 2)
                        {
                            ASTNode* newLeft = self(self, dotChildren[0]);
                            return make<DotNode>(newLeft, dotChildren[1]);
                        }
                    }

                    return make<DotNode>(accessor, lhsRoot);
                };

                ASTNode* nestedLValue = children[0];
                auto* rvalue = children[1];
                auto* dotOp = prependAccessor(prependAccessor, nestedLValue);
                children.clear();
                children.push_back(dotOp);
                children.push_back(rvalue);
            }
            return nextTail;
        }

        if (nextTail != nullptr && nextTail->getType() == ASTNodeType::FCall)
        {
            ASTNode* memberAccess = nextIdNode;
            if (nextIndices != nullptr && nextIndices->getChildren().size() > 0)
            {
                memberAccess = make<DataMemberNode>(nextIdNode, nextIndices);
            }

            auto* dotOp = make<DotNode>(accessor, memberAccess);
            nextTail->addChild(dotOp);
            return nextTail;
        }

        ASTNode* memberAccess = nextIdNode;
        if (nextIndices != nullptr && nextIndices->getChildren().size() > 0)
        {
            memberAccess = make<DataMemberNode>(nextIdNode, nextIndices);
        }

        auto* dotOp = make<DotNode>(accessor, memberAccess);
        if (nextTail != nullptr)
        {
            dotOp->addChild(nextTail);
        }
        return dotOp;
    }

    syntaxError("Expected '=', '(', or '.' after identifier", true);
    skipErrorsToFirstOrFollow({}, FOLLOW_IDSTATEMENTTAIL);
    return nullptr;
}

auto Parser::CALLORSCHAIN() -> ASTNode*
{
    if (checkToken(TokenType::Semi))
    {
        writeDerivation("CALLORSCHAIN -> semi");
        match(TokenType::Semi);
        return nullptr;
    }

    if (checkToken(TokenType::Dot))
    {
        writeDerivation("CALLORSCHAIN -> dot id IDSTATEMENT");
        match(TokenType::Dot);
        Token* idToken = lookahead();
        expectWithSkipToFirstOrFollow(
            TokenType::Identifier,
            "Expected identifier after '.'",
            FIRST_IDSTATEMENT,
            FOLLOW_CALLORSCHAIN
        );
        auto* nextStmt = IDSTATEMENT();
        if (idToken != nullptr)
        {
            auto* idNode = setLocationFromToken<IdNode>(idToken);
            return make<DotNode>(idNode, nextStmt);
        }
        return nextStmt;
    }

    syntaxError("Expected ';' or '.' after function call", true);
    skipErrorsToFirstOrFollow({}, FOLLOW_CALLORSCHAIN);
    return nullptr;
}

auto Parser::CHAINPART() -> ASTNode*
{
    writeDerivation("CHAINPART -> INDICELIST IDSTATEMENTTAIL");
    auto* indices = INDICELIST();
    auto* tail = IDSTATEMENTTAIL();
    if (tail != nullptr)
    {
        if (indices != nullptr)
        {
            tail->addChild(indices);
        }
        return tail;
    }
    return indices;
}

auto Parser::STATBLOCK() -> ASTNode*
{
    const Token* current = lookahead();

    if (current == nullptr)
    {
        writeDerivation("STATBLOCK -> EPSILON");
        return nullptr;
    }

    switch (current->type)
    {
    case TokenType::Do: {
        writeDerivation("STATBLOCK -> do STATBLOCKLIST end");
        match(TokenType::Do);
        auto* stmtList = STATBLOCKLIST();
        expectWithSkipToFirstOrFollow(
            TokenType::End, "Expected 'end' after statement block", {}, FOLLOW_STATBLOCK, true
        );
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
        if (checkOneOf({TokenType::End, TokenType::Else, TokenType::Semi}))
        {
            writeDerivation("STATBLOCK -> EPSILON");
            return nullptr;
        }

        syntaxError("Unexpected token in statement block");
        skipErrorsToFirstOrFollow(FIRST_STATEMENT, FOLLOW_STATBLOCK);

        if (checkOneOf(
                {TokenType::If,
                 TokenType::While,
                 TokenType::Read,
                 TokenType::Write,
                 TokenType::Return,
                 TokenType::Identifier}
            ))
        {
            writeDerivation("STATBLOCK -> STATEMENT");
            return STATEMENT();
        }

        writeDerivation("STATBLOCK -> EPSILON");
        return nullptr;
    }
}

auto Parser::EXPR() -> ASTNode*
{
    writeDerivation("EXPR -> ARITHEXPR EXPRTAIL");
    auto* left = ARITHEXPR();
    auto* oper = EXPRTAIL();
    if (oper != nullptr)
    {
        oper->addChild(left);
        normalizePrecedence(oper);
        return oper;
    }
    normalizePrecedence(left);
    return left;
}

auto Parser::EXPRTAIL() -> ASTNode*
{
    if (checkOneOf(
            {TokenType::Eq,
             TokenType::NotEq,
             TokenType::Lt,
             TokenType::Gt,
             TokenType::Leq,
             TokenType::Geq}
        ))
    {
        writeDerivation("EXPRTAIL -> RELOP ARITHEXPR");
        auto* oper = RELOP();
        auto* right = ARITHEXPR();
        if (oper != nullptr)
        {
            oper->addChild(right);
        }
        return oper;
    }

    writeDerivation("EXPRTAIL -> EPSILON");
    return nullptr;
}

auto Parser::RELEXPR() -> ASTNode*
{
    writeDerivation("RELEXPR -> ARITHEXPR RELOP ARITHEXPR");
    auto* left = ARITHEXPR();
    auto* oper = RELOP();
    auto* right = ARITHEXPR();
    auto* relExpr = make<RelExprNode>(left, oper, right);
    if (oper != nullptr)
    {
        relExpr->setLocation(oper->getLine(), oper->getColumn());
    }
    return relExpr;
}

auto Parser::ARITHEXPR() -> ASTNode*
{
    writeDerivation("ARITHEXPR -> precedence_expr");
    return parsePrecedenceExpr(1);
}

static auto tokenPrecedence(
    TokenType type
) -> int
{
    switch (type)
    {
    case TokenType::Mult:
    case TokenType::Div:
        return 4;
    case TokenType::Plus:
    case TokenType::Minus:
        return 3;
    case TokenType::And:
        return 2;
    case TokenType::Or:
        return 1;
    default:
        return 0;
    }
}

auto Parser::parsePrecedenceExpr(
    int minPrec
) -> ASTNode*
{
    auto* left = FACTOR();

    while (true)
    {
        const Token* la = lookahead();
        if (la == nullptr)
        {
            break;
        }

        const int prec = tokenPrecedence(la->type);
        if (prec < minPrec)
        {
            break;
        }

        ASTNode* oper = nullptr;
        if (la->type == TokenType::Plus || la->type == TokenType::Minus ||
            la->type == TokenType::Or)
        {
            oper = ADDOP();
        }
        else if (
            la->type == TokenType::Mult || la->type == TokenType::Div || la->type == TokenType::And)
        {
            oper = MULTOP();
        }
        else
        {
            break;
        }

        if (oper == nullptr)
        {
            break;
        }

        auto* right = parsePrecedenceExpr(prec + 1);

        oper->addChild(left);
        if (right != nullptr)
        {
            oper->addChild(right);
        }

        left = oper;
    }

    return left;
}

auto Parser::TERM() -> ASTNode*
{
    writeDerivation("TERM -> FACTOR TERMTAIL");
    auto* factor = FACTOR();
    auto* tail = TERMTAIL();
    if (tail != nullptr)
    {
        ASTNode* leftmost = tail;
        while (!leftmost->getChildren().empty() &&
               (leftmost->getChildren()[0]->getType() == ASTNodeType::MultOp))
        {
            leftmost = leftmost->getChildren()[0];
        }

        auto& children = leftmost->getChildren();
        children.insert(children.begin(), factor);
        return tail;
    }
    return factor;
}

auto Parser::FACTOR() -> ASTNode*
{
    Token* current = lookahead();

    if (current == nullptr)
    {
        syntaxError("Expected factor");
        return nullptr;
    }

    switch (current->type)
    {
    case TokenType::Identifier: {
        writeDerivation("FACTOR -> id FACTORTAIL CHAINEDCALLS");
        Token* idToken = current;
        match(TokenType::Identifier);
        auto* tail = FACTORTAIL();
        auto* idNode = setLocationFromToken<IdNode>(idToken);

        ASTNode* base = nullptr;
        if (tail != nullptr && tail->getType() == ASTNodeType::FCall)
        {
            tail->addChild(idNode);
            base = tail;
        }
        else if (tail != nullptr)
        {
            base = make<DataMemberNode>(idNode, tail);
        }
        else
        {
            base = idNode;
        }

        return CHAINEDCALLS(base);
    }

    case TokenType::IntNum: {
        writeDerivation("FACTOR -> intlit");
        Token* token = current;
        match(TokenType::IntNum);
        return setLocationFromToken<IntLitNode>(token);
    }

    case TokenType::FloatNum: {
        writeDerivation("FACTOR -> floatlit");
        Token* token = current;
        match(TokenType::FloatNum);
        return setLocationFromToken<FloatLitNode>(token);
    }

    case TokenType::OpenPar: {
        writeDerivation("FACTOR -> lpar EXPR rpar");
        match(TokenType::OpenPar);
        auto* expr = EXPR();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar, "Expected ')' after expression", {}, FOLLOW_FACTOR
        );
        return expr;
    }

    case TokenType::Not: {
        writeDerivation("FACTOR -> not FACTOR");
        match(TokenType::Not);
        auto* factor = FACTOR();
        return make<NotNode>(factor);
    }

    case TokenType::Plus:
    case TokenType::Minus: {
        writeDerivation("FACTOR -> SIGN FACTOR");
        auto* sign = SIGN();
        auto* factor = FACTOR();
        if (sign != nullptr)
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

auto Parser::FACTORTAIL() -> ASTNode*
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("FACTORTAIL -> lpar APARAMS rpar");
        match(TokenType::OpenPar);
        auto* args = APARAMS();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar, "Expected ')' after arguments", {}, FOLLOW_FACTORTAIL, true
        );
        return make<FCallNode>(args);
    }

    writeDerivation("FACTORTAIL -> INDICELIST");
    auto* list = INDICELIST();
    if (list != nullptr && list->getChildren().size() > 0)
    {
        return list;
    }
    return nullptr;
}

auto Parser::VARIABLE() -> ASTNode*
{
    writeDerivation("VARIABLE -> id VARIABLETAIL");
    Token* idToken = lookahead();
    expectWithSkipToFirstOrFollow(
        TokenType::Identifier, "Expected identifier", FIRST_VARIABLETAIL, FOLLOW_VARIABLE
    );
    if (idToken == nullptr)
    {
        return nullptr;
    }

    auto* idNode = setLocationFromToken<IdNode>(idToken);

    if (checkToken(TokenType::OpenPar))
    {
        match(TokenType::OpenPar);
        auto* args = APARAMS();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar,
            "Expected ')' after arguments",
            FIRST_VARDOTID,
            FOLLOW_VARIABLETAIL,
            true
        );
        auto* funcCall = make<FCallNode>(args);
        funcCall->addChild(idNode);
        return DOTCHAIN(funcCall);
    }

    auto* indices = INDICELIST();
    ASTNode* base = nullptr;
    if (indices != nullptr && !indices->getChildren().empty())
    {
        base = make<DataMemberNode>(idNode, indices);
    }
    else
    {
        base = idNode;
    }
    return DOTCHAIN(base);
}

auto Parser::VARIABLETAIL() -> ASTNode*
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("VARIABLETAIL -> lpar APARAMS rpar VARDOTID");
        match(TokenType::OpenPar);
        auto* args = APARAMS();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar,
            "Expected ')' after arguments",
            FIRST_VARDOTID,
            FOLLOW_VARIABLETAIL,
            true
        );
        auto* dotChain = VARDOTID();
        auto* funcCall = make<FCallNode>(args);
        if (dotChain != nullptr)
        {
            dotChain->addChild(funcCall);
            return dotChain;
        }
        return funcCall;
    }

    writeDerivation("VARIABLETAIL -> EPSILON");
    return nullptr;
}

auto Parser::VARDOTID() -> ASTNode*
{
    writeDerivation("VARDOTID -> dot id VARDOTIDTAIL");
    expectWithSkipToFirstOrFollow(
        TokenType::Dot, "Expected '.'", FIRST_VARDOTIDTAIL, FOLLOW_VARDOTID, true
    );
    Token* idToken = lookahead();
    expectWithSkipToFirstOrFollow(
        TokenType::Identifier, "Expected identifier after '.'", FIRST_VARDOTIDTAIL, FOLLOW_VARDOTID
    );
    auto* tail = VARDOTIDTAIL();
    if (idToken == nullptr)
    {
        return tail;
    }
    auto* idNode = setLocationFromToken<IdNode>(idToken);
    if (tail == nullptr)
    {
        return idNode;
    }
    if (tail->getType() == ASTNodeType::FCall)
    {
        tail->addChild(idNode);
        return tail;
    }
    return make<DataMemberNode>(idNode, tail);
}

auto Parser::VARDOTIDTAIL() -> ASTNode*
{
    if (checkToken(TokenType::OpenPar))
    {
        writeDerivation("VARDOTIDTAIL -> lpar APARAMS rpar");
        match(TokenType::OpenPar);
        auto* args = APARAMS();
        expectWithSkipToFirstOrFollow(
            TokenType::ClosePar, "Expected ')' after arguments", {}, FOLLOW_VARDOTIDTAIL
        );
        return make<FCallNode>(args);
    }

    writeDerivation("VARDOTIDTAIL -> INDICELIST");
    auto* list = INDICELIST();
    if (list != nullptr && list->getChildren().empty())
    {
        return nullptr;
    }
    return list;
}

auto Parser::IDNEST() -> ASTNode*
{
    writeDerivation("IDNEST -> dot id FACTORTAIL");
    expectWithSkipToFirstOrFollow(
        TokenType::Dot, "Expected '.'", FIRST_FACTORTAIL, FOLLOW_IDNEST, true
    );
    Token* idToken = lookahead();
    expectWithSkipToFirstOrFollow(
        TokenType::Identifier, "Expected identifier after '.'", FIRST_FACTORTAIL, FOLLOW_IDNEST
    );
    auto* tail = FACTORTAIL();
    if (idToken == nullptr)
    {
        return tail;
    }
    auto* idNode = setLocationFromToken<IdNode>(idToken);
    if (tail == nullptr)
    {
        return idNode;
    }
    if (tail->getType() == ASTNodeType::FCall)
    {
        tail->addChild(idNode);
        return tail;
    }
    return make<DataMemberNode>(idNode, tail);
}

auto Parser::INDICE() -> ASTNode*
{
    writeDerivation("INDICE -> lsqbr ARITHEXPR rsqbr");
    expectWithSkipToFirstOrFollow(
        TokenType::OpenSqBr, "Expected '['", FIRST_ARITHEXPR, FOLLOW_INDICE
    );
    auto* expr = ARITHEXPR();
    expectWithSkipToFirstOrFollow(TokenType::CloseSqBr, "Expected ']'", {}, FOLLOW_INDICE);
    return make<DimNode>(expr);
}

auto Parser::VISIBILITY() -> ASTNode*
{
    Token* token = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow(
        {{TokenType::Public, "VISIBILITY -> public"},
         {TokenType::Private, "VISIBILITY -> private"}},
        "Expected 'public' or 'private'",
        {},
        FOLLOW_VISIBILITY
    );
    if (token != nullptr)
    {
        return setLocationFromToken<MembDeclNode>(token);
    }
    return makeNode<MembDeclNode>();
}

auto Parser::SIGN() -> ASTNode*
{
    Token* token = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow(
        {{TokenType::Plus, "SIGN -> plus"}, {TokenType::Minus, "SIGN -> minus"}},
        "Expected '+' or '-'",
        {},
        FOLLOW_SIGN
    );
    if (token != nullptr)
    {
        return setLocationFromToken<SignNode>(token);
    }
    return makeNode<SignNode>();
}

auto Parser::ADDOP() -> ASTNode*
{
    Token* token = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow(
        {{TokenType::Plus, "ADDOP -> plus"},
         {TokenType::Minus, "ADDOP -> minus"},
         {TokenType::Or, "ADDOP -> or"}},
        "Expected '+', '-', or 'or'",
        {},
        FOLLOW_ADDOP
    );
    if (token != nullptr)
    {
        return setLocationFromToken<AddOpNode>(token);
    }
    return makeNode<AddOpNode>();
}

auto Parser::MULTOP() -> ASTNode*
{
    Token* token = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow(
        {{TokenType::Mult, "MULTOP -> mult"},
         {TokenType::Div, "MULTOP -> div"},
         {TokenType::And, "MULTOP -> and"}},
        "Expected '*', '/', or 'and'",
        {},
        FOLLOW_MULTOP
    );
    if (token != nullptr)
    {
        return setLocationFromToken<MultOpNode>(token);
    }
    return makeNode<MultOpNode>();
}

auto Parser::RELOP() -> ASTNode*
{
    Token* token = lookahead();
    matchTerminalWithDerivationAndSkipToFirstOrFollow(
        {{TokenType::Eq, "RELOP -> eq"},
         {TokenType::NotEq, "RELOP -> neq"},
         {TokenType::Lt, "RELOP -> lt"},
         {TokenType::Gt, "RELOP -> gt"},
         {TokenType::Leq, "RELOP -> leq"},
         {TokenType::Geq, "RELOP -> geq"}},
        "Expected relational operator",
        {},
        FOLLOW_RELOP
    );
    if (token != nullptr)
    {
        return setLocationFromToken<RelOpNode>(token);
    }
    return makeNode<RelOpNode>();
}

auto Parser::INHERITCLAUSE() -> ASTNode*
{
    if (checkToken(TokenType::Inherits))
    {
        writeDerivation("INHERITCLAUSE -> inherits id INHERITLIST");
        match(TokenType::Inherits);
        Token* baseToken = lookahead();
        if (expectWithSkipToFirstOrFollow(
                TokenType::Identifier,
                "Expected identifier after 'inherits'",
                FIRST_INHERITLIST,
                FOLLOW_INHERITCLAUSE
            ))
        {
            auto* inherit = makeNode<InherListNode>();
            if (baseToken != nullptr)
            {
                inherit->addChild(setLocationFromToken<IdNode>(baseToken));
            }
            auto* rest = INHERITLIST();
            if (rest != nullptr)
            {
                for (auto* child : rest->getChildren())
                {
                    inherit->addChild(child);
                }
            }
            return inherit;
        }
    }
    else
    {
        writeDerivation("INHERITCLAUSE -> EPSILON");
    }
    return nullptr;
}

auto Parser::LOCALVARS() -> ASTNode*
{
    if (checkToken(TokenType::Local))
    {
        writeDerivation("LOCALVARS -> local VARDECLLIST");
        match(TokenType::Local);
        return VARDECLLIST();
    }

    writeDerivation("LOCALVARS -> EPSILON");
    return nullptr;
}

auto Parser::CLASSDECLLIST() -> ASTNode*
{
    auto* list = makeNode<ClassListNode>();
    while (checkToken(TokenType::Class))
    {
        writeDerivation("CLASSDECLLIST -> CLASSDECL CLASSDECLLIST");
        auto* classDecl = CLASSDECL();
        if (classDecl != nullptr)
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

auto Parser::FUNCDEFLIST() -> ASTNode*
{
    auto* list = makeNode<FuncDefListNode>();
    while (checkToken(TokenType::Identifier))
    {
        writeDerivation("FUNCDEFLIST -> FUNCDEF FUNCDEFLIST");
        auto* funcDef = FUNCDEF();
        if (funcDef != nullptr)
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

auto Parser::MEMBERDECLLIST() -> ASTNode*
{
    auto* list = makeNode<MembListNode>();

    while (checkOneOf({TokenType::Public, TokenType::Private}))
    {
        writeDerivation("MEMBERDECLLIST -> VISIBILITY MEMBERDECL MEMBERDECLLIST");
        auto* membDecl = VISIBILITY();
        auto* memberDecl = MEMBERDECL();

        if (membDecl != nullptr)
        {
            if (memberDecl != nullptr)
            {
                membDecl->addChild(memberDecl);
            }
            list->addChild(membDecl);
        }
        else if (memberDecl != nullptr)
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

auto Parser::INHERITLIST() -> ASTNode*
{
    auto* list = makeNode<InherListNode>();
    while (checkToken(TokenType::Comma))
    {
        writeDerivation("INHERITLIST -> comma id INHERITLIST");
        match(TokenType::Comma);
        Token* idToken = lookahead();
        expectWithSkipToFirstOrFollow(
            TokenType::Identifier,
            "Expected identifier after ','",
            FIRST_INHERITLIST,
            FOLLOW_INHERITLIST,
            true
        );
        if (idToken != nullptr)
        {
            list->addChild(setLocationFromToken<IdNode>(idToken));
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("INHERITLIST -> EPSILON");
        return nullptr;
    }
    return list;
}

auto Parser::VARDECLLIST() -> ASTNode*
{
    auto* list = makeNode<StatBlockNode>();
    while (checkOneOf({TokenType::Integer, TokenType::Float, TokenType::Identifier}))
    {
        writeDerivation("VARDECLLIST -> VARDECL VARDECLLIST");
        auto* varDecl = VARDECL();
        if (varDecl != nullptr)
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

auto Parser::ARRAYSIZELIST() -> ASTNode*
{
    auto* dimList = makeNode<DimListNode>();
    while (checkToken(TokenType::OpenSqBr))
    {
        writeDerivation("ARRAYSIZELIST -> ARRAYSIZE ARRAYSIZELIST");
        auto* arraySize = ARRAYSIZE();
        if (arraySize != nullptr)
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

auto Parser::FPARAMSLIST() -> ASTNode*
{
    auto* list = makeNode<FParamListNode>();
    while (checkToken(TokenType::Comma))
    {
        writeDerivation("FPARAMSLIST -> FPARAMSTAIL FPARAMSLIST");
        auto* param = FPARAMSTAIL();
        if (param != nullptr)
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

auto Parser::APARAMSLIST() -> ASTNode*
{
    auto* list = makeNode<AParamsNode>();
    while (checkToken(TokenType::Comma))
    {
        writeDerivation("APARAMSLIST -> APARAMSTAIL APARAMSLIST");
        auto* param = APARAMSTAIL();
        if (param != nullptr)
        {
            list->addChild(param);
        }
    }
    if (list->getChildren().empty())
    {
        writeDerivation("APARAMSLIST -> EPSILON");
    }
    return list;
}

auto Parser::STATEMENTLIST() -> ASTNode*
{
    auto* list = makeNode<StatBlockNode>();

    while (true)
    {
        if (checkOneOf(
                {TokenType::If,
                 TokenType::While,
                 TokenType::Read,
                 TokenType::Write,
                 TokenType::Return,
                 TokenType::Identifier}
            ))
        {
            writeDerivation("STATEMENTLIST -> STATEMENT STATEMENTLIST");
            auto* stmt = STATEMENT();
            if (stmt != nullptr)
            {
                list->addChild(stmt);
            }
            continue;
        }

        if (checkOneOf({TokenType::End, TokenType::Else, TokenType::EndOfFile}))
        {
            break;
        }

        syntaxError("Unexpected token while parsing statement list");
        skipErrorsToFirstOrFollow(FIRST_STATEMENT, FOLLOW_STATEMENTLIST);

        if (!checkOneOf(
                {TokenType::If,
                 TokenType::While,
                 TokenType::Read,
                 TokenType::Write,
                 TokenType::Return,
                 TokenType::Identifier}
            ))
        {
            break;
        }

        writeDerivation("STATEMENTLIST -> STATEMENT STATEMENTLIST");
        auto* stmt = STATEMENT();
        if (stmt != nullptr)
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

auto Parser::STATBLOCKLIST() -> ASTNode*
{
    auto* list = makeNode<StatBlockNode>();

    while (true)
    {
        if (checkOneOf(
                {TokenType::If,
                 TokenType::While,
                 TokenType::Read,
                 TokenType::Write,
                 TokenType::Return,
                 TokenType::Identifier}
            ))
        {
            writeDerivation("STATBLOCKLIST -> STATEMENT STATBLOCKLIST");
            auto* stmt = STATEMENT();
            if (stmt != nullptr)
            {
                list->addChild(stmt);
            }
            continue;
        }

        if (checkOneOf({TokenType::End, TokenType::Else, TokenType::EndOfFile}))
        {
            break;
        }

        syntaxError("Unexpected token while parsing block statements");
        skipErrorsToFirstOrFollow(FIRST_STATEMENT, FOLLOW_STATBLOCKLIST);

        if (!checkOneOf(
                {TokenType::If,
                 TokenType::While,
                 TokenType::Read,
                 TokenType::Write,
                 TokenType::Return,
                 TokenType::Identifier}
            ))
        {
            break;
        }

        writeDerivation("STATBLOCKLIST -> STATEMENT STATBLOCKLIST");
        auto* stmt = STATEMENT();
        if (stmt != nullptr)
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

auto Parser::INDICELIST() -> ASTNode*
{
    auto* list = makeNode<IndexListNode>();
    while (checkToken(TokenType::OpenSqBr))
    {
        writeDerivation("INDICELIST -> INDICE INDICELIST");
        auto* indice = INDICE();
        if (indice != nullptr)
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

auto Parser::CHAINEDCALLS(
    ASTNode* left
) -> ASTNode*
{
    if (!checkToken(TokenType::Dot))
    {
        writeDerivation("CHAINEDCALLS -> EPSILON");
        return left;
    }
    writeDerivation("CHAINEDCALLS -> IDNEST CHAINEDCALLS");
    auto* member = IDNEST();
    return CHAINEDCALLS(member != nullptr ? make<DotNode>(left, member) : left);
}

auto Parser::DOTCHAIN(
    ASTNode* left
) -> ASTNode*
{
    if (!checkToken(TokenType::Dot))
    {
        writeDerivation("DOTCHAIN -> EPSILON");
        return left;
    }
    writeDerivation("DOTCHAIN -> VARDOTID DOTCHAIN");
    auto* member = VARDOTID();
    return DOTCHAIN(member != nullptr ? make<DotNode>(left, member) : left);
}

auto Parser::ARITHEXPRTAIL() -> ASTNode*
{
    if (checkOneOf({TokenType::Plus, TokenType::Minus, TokenType::Or}))
    {
        writeDerivation("ARITHEXPRTAIL -> ADDOP TERM ARITHEXPRTAIL");
        auto* oper = ADDOP();
        auto* term = TERM();
        auto* tail = ARITHEXPRTAIL();

        if (tail != nullptr)
        {
            auto* leftOp = makeWithData<AddOpNode>(oper->getData());
            leftOp->setLocation(oper->getLine(), oper->getColumn());
            leftOp->addChild(term);

            const int leftOpPrec = getOperatorPrecedence(leftOp);

            if ((tail->getType() == ASTNodeType::AddOp || tail->getType() == ASTNodeType::MultOp))
            {
                const int tailPrec = getOperatorPrecedence(tail);
                if (tailPrec > leftOpPrec)
                {
                    leftOp->addChild(tail);
                    return leftOp;
                }
            }

            ASTNode* leftmost = tail;
            while (!leftmost->getChildren().empty())
            {
                ASTNode* first = leftmost->getChildren()[0];
                if ((first->getType() == ASTNodeType::AddOp ||
                     first->getType() == ASTNodeType::MultOp))
                {
                    const int firstPrec = getOperatorPrecedence(first);
                    if (firstPrec < leftOpPrec)
                    {
                        leftmost = first;
                        continue;
                    }
                }
                break;
            }

            auto& children = leftmost->getChildren();
            children.insert(children.begin(), leftOp);
            return tail;
        }

        if (oper != nullptr && term != nullptr)
        {
            oper->addChild(term);
            return oper;
        }
    }
    else
    {
        writeDerivation("ARITHEXPRTAIL -> EPSILON");
    }
    return nullptr;
}

auto Parser::TERMTAIL() -> ASTNode*
{
    if (checkOneOf({TokenType::Mult, TokenType::Div, TokenType::And}))
    {
        writeDerivation("TERMTAIL -> MULTOP FACTOR TERMTAIL");
        auto* oper = MULTOP();
        auto* factor = FACTOR();
        auto* tail = TERMTAIL();

        if (tail != nullptr)
        {
            auto* leftOp = makeWithData<MultOpNode>(oper->getData());
            leftOp->setLocation(oper->getLine(), oper->getColumn());
            leftOp->addChild(factor);

            const int leftOpPrec = getOperatorPrecedence(leftOp);

            if ((tail->getType() == ASTNodeType::MultOp || tail->getType() == ASTNodeType::AddOp))
            {
                const int tailPrec = getOperatorPrecedence(tail);
                if (tailPrec > leftOpPrec)
                {
                    leftOp->addChild(tail);
                    return leftOp;
                }
            }

            ASTNode* leftmost = tail;
            while (!leftmost->getChildren().empty())
            {
                ASTNode* first = leftmost->getChildren()[0];
                if ((first->getType() == ASTNodeType::MultOp ||
                     first->getType() == ASTNodeType::AddOp))
                {
                    const int firstPrec = getOperatorPrecedence(first);
                    if (firstPrec < leftOpPrec)
                    {
                        leftmost = first;
                        continue;
                    }
                }
                break;
            }

            auto& children = leftmost->getChildren();
            children.insert(children.begin(), leftOp);
            return tail;
        }

        if (oper != nullptr && factor != nullptr)
        {
            oper->addChild(factor);
            return oper;
        }
    }
    else
    {
        writeDerivation("TERMTAIL -> EPSILON");
    }
    return nullptr;
}

void Parser::addChildrenFrom(
    ASTNode* target, ASTNode* source
)
{
    if ((target == nullptr) || (source == nullptr))
    {
        return;
    }

    for (auto* child : source->getChildren())
    {
        target->addChild(child);
    }
}

auto Parser::attachToContext(
    ASTNode* context, ASTNode* node
) -> ASTNode*
{
    if ((context != nullptr) && (node != nullptr))
    {
        context->addChild(node);
        return context;
    }
    return node;
}
