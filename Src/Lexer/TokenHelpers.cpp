#include "TokenHelpers.hpp"

std::string tokenTypeToString(TokenType type)
{
    switch (type)
    {
        case TokenType::Identifier: return "id";
        case TokenType::IntNum: return "intnum";
        case TokenType::FloatNum: return "floatnum";

        case TokenType::Plus: return "plus";
        case TokenType::Minus: return "minus";
        case TokenType::Mult: return "mult";
        case TokenType::Div: return "div";
        case TokenType::Eq: return "eq";
        case TokenType::NotEq: return "noteq";
        case TokenType::Lt: return "lt";
        case TokenType::Leq: return "leq";
        case TokenType::Gt: return "gt";
        case TokenType::Geq: return "geq";
        case TokenType::Assign: return "assign";
        case TokenType::OpenPar: return "openpar";
        case TokenType::ClosePar: return "closepar";
        case TokenType::OpenCubr: return "opencubr";
        case TokenType::CloseCubr: return "closecubr";
        case TokenType::OpenSqBr: return "opensqbr";
        case TokenType::CloseSqBr: return "closesqbr";
        case TokenType::Semi: return "semi";
        case TokenType::Comma: return "comma";
        case TokenType::Dot: return "dot";
        case TokenType::Colon: return "colon";
        case TokenType::ColonColon: return "coloncolon";

        case TokenType::Integer: return "integer";
        case TokenType::Float: return "float";
        case TokenType::Void: return "void";
        case TokenType::Class: return "class";
        case TokenType::While: return "while";
        case TokenType::If: return "if";
        case TokenType::Then: return "then";
        case TokenType::Else: return "else";
        case TokenType::Do: return "do";
        case TokenType::End: return "end";
        case TokenType::And: return "and";
        case TokenType::Or: return "or";
        case TokenType::Not: return "not";
        case TokenType::Read: return "read";
        case TokenType::Write: return "write";
        case TokenType::Return: return "return";
        case TokenType::Inherits: return "inherits";
        case TokenType::Local: return "local";
        case TokenType::Main: return "main";
        case TokenType::Public: return "public";
        case TokenType::Private: return "private";

        case TokenType::InlineComment: return "inlinecmt";
        case TokenType::BlockComment: return "blockcmt";

        case TokenType::EndOfFile: return "eof";

        case TokenType::InvalidChar: return "invalidchar";
        case TokenType::InvalidNumLeadingZeroInInteger:
        case TokenType::InvalidNumLeadingZeroInFloat:
        case TokenType::InvalidNumTrailingZeroInFloat:
        case TokenType::InvalidNumLeadingZeroInFloatExponent:
        case TokenType::InvalidNumNoDigitAfterDecimalPoint:
        case TokenType::InvalidNumNoDigitOrSignAfterExponent:
        case TokenType::InvalidNumExponentRequiresFraction:
        case TokenType::InvalidNumAlphabeticCharacterInNumber:
            return "invalidnum"; // TODO: check if we should output something different per case
        case TokenType::InvalidIdStartingWithUnderscore: return "invalidid";
        case TokenType::UnterminatedBlockComment: return "unterminatedblockcomment";

        case TokenType::Unknown: return "unknown";
    }
    return "unknown";
}
