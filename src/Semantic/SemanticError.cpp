#include "Semantic/SemanticError.hpp"
#include "Memory/Arena.hpp"
#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <string_view>

SemanticErrorCollector::SemanticErrorCollector(Arena &arena) : arena_(arena) {}

void SemanticErrorCollector::add(SemanticErrorKind kind, std::string_view message,
                                  size_t line, size_t column, size_t length,
                                  SemanticErrorSeverity severity)
{
    errors_.push_back({kind, severity, arena_.copyStr(message), line, column, length, {}});
}

void SemanticErrorCollector::addWithRelated(SemanticErrorKind kind, std::string_view message,
                                             size_t line, size_t column, size_t length,
                                             std::span<const SemanticRelatedInfo> related,
                                             SemanticErrorSeverity severity)
{
    const auto relatedCopy = copyRelated(related);
    errors_.push_back({kind, severity, arena_.copyStr(message), line, column, length, relatedCopy});
}

void SemanticErrorCollector::undeclaredVariable(std::string_view name, size_t line, size_t column)
{
    add(SemanticErrorKind::UndeclaredVariable,
        std::format("Undeclared variable '{}'", name),
        line, column, name.size());
}

void SemanticErrorCollector::undeclaredFunction(std::string_view name, size_t line, size_t column)
{
    add(SemanticErrorKind::UndeclaredFunction,
        std::format("Undeclared function '{}'", name),
        line, column, name.size());
}

void SemanticErrorCollector::undeclaredClass(std::string_view name, size_t line, size_t column)
{
    add(SemanticErrorKind::UndeclaredClass,
        std::format("Undeclared class '{}'", name),
        line, column, name.size());
}

void SemanticErrorCollector::duplicateDeclaration(std::string_view name, size_t line, size_t column, size_t originalLine)
{
    const SemanticRelatedInfo related[1] = {{
        .message=arena_.copyStr(std::format("'{}' was first declared here", name)),
        .line=originalLine, .column=0, .length=name.size()
    }};
    addWithRelated(
        SemanticErrorKind::DuplicateDeclaration,
        std::format("Duplicate declaration of '{}'", name),
        line, column, name.size(), related);
}

void SemanticErrorCollector::typeMismatch(std::string_view expected, std::string_view actual,
                                          size_t line, size_t column, size_t length)
{
    add(SemanticErrorKind::TypeMismatch,
        std::format("Type mismatch: expected '{}', got '{}'", expected, actual),
        line, column, length);
}

void SemanticErrorCollector::invalidOperandType(std::string_view op, std::string_view type,
                                                size_t line, size_t column)
{
    add(SemanticErrorKind::InvalidOperandType,
        std::format("Invalid operand type '{}' for operator '{}'", type, op),
        line, column, op.size());
}

void SemanticErrorCollector::argumentCountMismatch(size_t expected, size_t actual,
                                                   size_t line, size_t column, size_t length)
{
    add(SemanticErrorKind::ArgumentCountMismatch,
        std::format("Expected {} argument(s), got {}", expected, actual),
        line, column, length);
}

void SemanticErrorCollector::argumentTypeMismatch(std::string_view paramName,
                                                  std::string_view expected, std::string_view actual,
                                                  size_t line, size_t column, size_t length)
{
    add(SemanticErrorKind::ArgumentTypeMismatch,
        std::format("Argument '{}': expected type '{}', got '{}'", paramName, expected, actual),
        line, column, length);
}

void SemanticErrorCollector::undefinedMember(std::string_view member, std::string_view className,
                                             size_t line, size_t column)
{
    add(SemanticErrorKind::UndefinedMember,
        std::format("Class '{}' has no member '{}'", className, member),
        line, column, member.size());
}

void SemanticErrorCollector::privateMemberAccess(std::string_view member, std::string_view className,
                                                 size_t line, size_t column)
{
    add(SemanticErrorKind::PrivateMemberAccess,
        std::format("'{}' is private in class '{}'", member, className),
        line, column, member.size());
}

void SemanticErrorCollector::orphanMethodDefinition(std::string_view method, std::string_view className,
                                                    size_t line, size_t column)
{
    add(SemanticErrorKind::OrphanMethodDefinition,
        std::format("'{}' is not declared in class '{}'", method, className),
        line, column, method.size());
}

void SemanticErrorCollector::undefinedMethodDeclaration(std::string_view method, std::string_view className,
                                                        size_t line, size_t column)
{
    add(SemanticErrorKind::UndefinedMethodDeclaration,
    std::format("'{}::{}' is declared but not defined", className, method),
    line, column, method.size());
}

void SemanticErrorCollector::signatureMismatch(std::string_view method, std::string_view className,
                                               std::string_view reason, size_t line, size_t column)
{
    add(SemanticErrorKind::SignatureMismatch,
        std::format("Definition of '{}::{}' does not match its declaration: {}",
                    className, method, reason),
        line, column, method.size());
}

void SemanticErrorCollector::selfInheritance(std::string_view className, size_t line, size_t column)
{
    add(SemanticErrorKind::SelfInheritance,
        std::format("Class '{}' cannot inherit itself", className),
        line, column, className.size());
}

void SemanticErrorCollector::duplicateInheritance(std::string_view className,
                                                  std::string_view parentName,
                                                  size_t line, size_t column)
{
    add(SemanticErrorKind::DuplicateInheritance,
        std::format("Class '{}' inherits '{}' more than once", className, parentName),
        line, column, parentName.size());
}

void SemanticErrorCollector::redundantInheritance(std::string_view className,
                                                  std::string_view directParent,
                                                  std::string_view inheritedParent,
                                                  size_t line, size_t column)
{
    add(SemanticErrorKind::RedundantInheritance,
        std::format("Class '{}' redundantly inherits '{}' and '{}' where '{}' already inherits '{}'",
                    className, directParent, inheritedParent, inheritedParent, directParent),
        line, column, inheritedParent.size(), SemanticErrorSeverity::Warning);
}

void SemanticErrorCollector::circularClassDependency(std::string_view className, size_t line, size_t column)
{
    add(SemanticErrorKind::CircularClassDependency,
        std::format("Circular class dependency detected through members in class '{}'", className),
        line, column, className.size());
}

void SemanticErrorCollector::selfMemberDependency(std::string_view className,
                                                  std::string_view memberName,
                                                  size_t line, size_t column)
{
    add(SemanticErrorKind::SelfMemberDependency,
        std::format("Class '{}' cannot contain itself as data member '{}'", className, memberName),
        line, column, memberName.size());
}

void SemanticErrorCollector::shadowedInheritedMember(std::string_view member, std::string_view className,
                                                     std::string_view inheritedFrom,
                                                     size_t line, size_t column)
{
    add(SemanticErrorKind::ShadowedInheritedMember,
        std::format("Data member '{}::{}' shadows inherited member from '{}'", className, member, inheritedFrom),
        line, column, member.size(), SemanticErrorSeverity::Warning);
}

void SemanticErrorCollector::classVariableShadowsMethod(std::string_view variable,
                                                        std::string_view className,
                                                        size_t line, size_t column)
{
    add(SemanticErrorKind::ClassVariableShadowsMethod,
        std::format("Data member '{}::{}' shadows method '{}::{}'", className, variable, className, variable),
        line, column, variable.size(), SemanticErrorSeverity::Warning);
}

void SemanticErrorCollector::localVariableShadowsFunction(std::string_view variable,
                                                          size_t line, size_t column)
{
    add(SemanticErrorKind::LocalVariableShadowsFunction,
        std::format("Local variable '{}' shadows free function '{}'", variable, variable),
        line, column, variable.size(), SemanticErrorSeverity::Warning);
}

void SemanticErrorCollector::localVariableShadowsClassMember(std::string_view variable,
                                                             std::string_view className,
                                                             size_t line, size_t column)
{
    add(SemanticErrorKind::LocalVariableShadowsClassMember,
    std::format("Local variable '{}::{}' shadows data member '{}::{}'", className, variable, className, variable),
    line, column, variable.size(), SemanticErrorSeverity::Warning);
}

void SemanticErrorCollector::overloadedFunction(std::string_view functionName, std::string_view ownerName,
                                                size_t line, size_t column)
{
    if (!ownerName.empty())
    {
        add(SemanticErrorKind::OverloadedFunction,
            std::format("Overloading member function '{}::{}'", ownerName, functionName),
            line, column, functionName.size(), SemanticErrorSeverity::Warning);
        return;
    }

    add(SemanticErrorKind::OverloadedFunction,
        std::format("Overloading free function '{}'", functionName),
        line, column, functionName.size(), SemanticErrorSeverity::Warning);
}

void SemanticErrorCollector::overriddenInheritedMethod(std::string_view method, std::string_view className,
                                                       std::string_view inheritedFrom,
                                                       size_t line, size_t column)
{
    add(SemanticErrorKind::OverriddenInheritedMethod,
        std::format("Method '{}::{}' overrides inherited method from '{}'", className, method, inheritedFrom),
    line, column, method.size(), SemanticErrorSeverity::Warning);
}

void SemanticErrorCollector::invalidArrayIndexType(std::string_view actualType,
                                                   size_t line, size_t column, size_t length)
{
    add(SemanticErrorKind::InvalidArrayIndexType,
        std::format("Array index must be integer, got '{}'", actualType),
        line, column, length);
}

void SemanticErrorCollector::arrayIndexOutOfBounds(size_t dimension,
                                                    int maxIndex,
                                                    int actualIndex,
                                                    size_t line,
                                                    size_t column,
                                                    size_t length)
{
    add(SemanticErrorKind::ArrayIndexOutOfBounds,
        std::format("Array index out of bounds at dimension {}: maximum valid index is {}, got {}", dimension, maxIndex, actualIndex),
        line, column, length);
}

void SemanticErrorCollector::arrayDimensionMismatch(size_t expected, size_t actual,
                                                    size_t line, size_t column, size_t length)
{
    add(SemanticErrorKind::ArrayDimensionMismatch,
        std::format("Array dimension mismatch: expected {}, got {}", expected, actual),
        line, column, length);
}

void SemanticErrorCollector::nonArrayIndexed(std::string_view type, size_t line, size_t column, size_t length)
{
    add(SemanticErrorKind::NonArrayIndexed,
        std::format("Cannot index non-array type '{}'", type),
        line, column, length);
}

void SemanticErrorCollector::circularInheritance(std::string_view className, size_t line, size_t column)
{
    add(SemanticErrorKind::CircularInheritance,
        std::format("Circular inheritance detected in class '{}'", className),
        line, column, className.size());
}

void SemanticErrorCollector::missingReturnStatement(std::string_view funcName, size_t line, size_t column)
{
    add(SemanticErrorKind::MissingReturnStatement,
        std::format("Function '{}' is missing a return statement", funcName),
        line, column, funcName.size(),
        SemanticErrorSeverity::Warning);
}

void SemanticErrorCollector::unreachableCode(size_t line, size_t column, size_t length)
{
    add(SemanticErrorKind::UnreachableCode,
        "Unreachable code detected",
        line, column, length,
        SemanticErrorSeverity::Warning);
}

auto SemanticErrorCollector::errors() const noexcept -> std::span<const SemanticError> { return errors_; }

auto SemanticErrorCollector::hasErrors() const noexcept -> bool
{
    return std::ranges::contains(errors_, SemanticErrorSeverity::Error, &SemanticError::severity);
}

auto SemanticErrorCollector::errorCount() const noexcept -> size_t
{
    return static_cast<size_t>(std::ranges::count(errors_, SemanticErrorSeverity::Error, &SemanticError::severity));
}

auto SemanticErrorCollector::warningCount() const noexcept -> size_t
{
    return static_cast<size_t>(std::ranges::count(errors_, SemanticErrorSeverity::Warning, &SemanticError::severity));
}

void SemanticErrorCollector::clear() { errors_.clear(); }
