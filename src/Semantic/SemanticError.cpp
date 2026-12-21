#include "tesselate/Semantic/SemanticError.hpp"

#include "tesselate/Memory/Arena.hpp"

#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>

SemanticErrorCollector::SemanticErrorCollector(
    Arena& arena
)
    : arena_(arena)
{
}

void SemanticErrorCollector::add(
    SemanticErrorKind kind,
    std::string_view message,
    size_t line,
    size_t column,
    size_t length,
    SemanticErrorSeverity severity
)
{
    errors_.push_back({
        .kind = kind,
        .severity = severity,
        .message = arena_.copyStr(message),
        .line = line,
        .column = column,
        .length = length,
        .related = {},
    });
}

void SemanticErrorCollector::addWithRelated(
    SemanticErrorKind kind,
    std::string_view message,
    size_t line,
    size_t column,
    size_t length,
    std::span<const SemanticRelatedInfo> related,
    SemanticErrorSeverity severity
)
{
    const auto relatedCopy = copyRelated(related);
    errors_.push_back({
        .kind = kind,
        .severity = severity,
        .message = arena_.copyStr(message),
        .line = line,
        .column = column,
        .length = length,
        .related = relatedCopy,
    });
}

void SemanticErrorCollector::duplicateDeclaration(
    std::string_view name, size_t line, size_t column, size_t originalLine
)
{
    const SemanticRelatedInfo related[1] = {
        {
            .message = arena_.copyStr(std::format("'{}' was first declared here", name)),
            .line = originalLine,
            .column = 0,
            .length = name.size(),
        },
    };
    addWithRelated(
        SemanticErrorKind::DuplicateDeclaration,
        std::format("Duplicate declaration of '{}'", name),
        line,
        column,
        name.size(),
        related
    );
}

void SemanticErrorCollector::overloadedFunction(
    std::string_view functionName, std::string_view ownerName, size_t line, size_t column
)
{
    if (!ownerName.empty())
    {
        add(SemanticErrorKind::OverloadedFunction,
            std::format("Overloading member function '{}.{}'", ownerName, functionName),
            line,
            column,
            functionName.size(),
            severityOf(SemanticErrorKind::OverloadedFunction));
        return;
    }

    add(SemanticErrorKind::OverloadedFunction,
        std::format("Overloading free function '{}'", functionName),
        line,
        column,
        functionName.size(),
        severityOf(SemanticErrorKind::OverloadedFunction));
}

void SemanticErrorCollector::arrayDimensionMismatch(
    size_t expected, size_t actual, size_t line, size_t column, size_t length
)
{
    const auto dimensions = [](size_t count) -> std::string {
        return std::format("{} dimension{}", count, count == 1 ? "" : "s");
    };
    std::string message;
    if (expected == 0)
    {
        message = std::format("Expected a single value, got an array with {}", dimensions(actual));
    }
    else if (actual == 0)
    {
        message =
            std::format("Expected an array with {}, got a single value", dimensions(expected));
    }
    else
    {
        message = std::format(
            "Expected an array with {}, got {}", dimensions(expected), dimensions(actual)
        );
    }
    add(SemanticErrorKind::ArrayDimensionMismatch, message, line, column, length);
}

auto SemanticErrorCollector::errors() const noexcept -> std::span<const SemanticError>
{
    return errors_;
}
