#ifndef TESSELATE_SEMANTIC_SEMANTICERROR_HPP
#define TESSELATE_SEMANTIC_SEMANTICERROR_HPP

#include "tesselate/Memory/Arena.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

enum class SemanticErrorKind : uint8_t
{
    UndeclaredVariable = 0,
    UndeclaredFunction,
    UndeclaredClass,
    DuplicateDeclaration,

    TypeMismatch,
    InvalidOperandType,
    InvalidReturnType,
    InvalidAssignment,

    InvalidArrayAccess,
    ArrayDimensionMismatch,
    NonArrayIndexed,

    ArgumentCountMismatch,
    ArgumentTypeMismatch,
    InvalidFunctionCall,
    InvalidMethodCall,

    UndefinedMember,
    InvalidMemberAccess,
    PrivateMemberAccess,
    OrphanMethodDefinition,
    UndefinedMethodDeclaration,
    SignatureMismatch,
    CircularInheritance,
    SelfInheritance,
    DuplicateInheritance,
    RedundantInheritance,
    CircularClassDependency,
    SelfMemberDependency,
    ShadowedInheritedMember,
    ClassVariableShadowsMethod,
    LocalVariableShadowsFunction,
    LocalVariableShadowsClassMember,
    OverloadedFunction,
    OverriddenInheritedMethod,
    InvalidArrayIndexType,
    ArrayIndexOutOfBounds,

    UnreachableCode,
    MissingReturnStatement,

    InvalidOperation,

    Unknown,
};

static_assert(sizeof(SemanticErrorKind) == 1, "SemanticErrorKind must fit in 1 byte");
static_assert(std::is_same_v<std::underlying_type_t<SemanticErrorKind>, uint8_t>);

namespace semantic_error_literals
{

using std::literals::string_view_literals::operator""sv;

inline constexpr auto KIND_NAMES = std::array{
    "UndeclaredVariable"sv,
    "UndeclaredFunction"sv,
    "UndeclaredClass"sv,
    "DuplicateDeclaration"sv,
    "TypeMismatch"sv,
    "InvalidOperandType"sv,
    "InvalidReturnType"sv,
    "InvalidAssignment"sv,
    "InvalidArrayAccess"sv,
    "ArrayDimensionMismatch"sv,
    "NonArrayIndexed"sv,
    "ArgumentCountMismatch"sv,
    "ArgumentTypeMismatch"sv,
    "InvalidFunctionCall"sv,
    "InvalidMethodCall"sv,
    "UndefinedMember"sv,
    "InvalidMemberAccess"sv,
    "PrivateMemberAccess"sv,
    "OrphanMethodDefinition"sv,
    "UndefinedMethodDeclaration"sv,
    "SignatureMismatch"sv,
    "CircularInheritance"sv,
    "SelfInheritance"sv,
    "DuplicateInheritance"sv,
    "RedundantInheritance"sv,
    "CircularClassDependency"sv,
    "SelfMemberDependency"sv,
    "ShadowedInheritedMember"sv,
    "ClassVariableShadowsMethod"sv,
    "LocalVariableShadowsFunction"sv,
    "LocalVariableShadowsClassMember"sv,
    "OverloadedFunction"sv,
    "OverriddenInheritedMethod"sv,
    "InvalidArrayIndexType"sv,
    "ArrayIndexOutOfBounds"sv,
    "UnreachableCode"sv,
    "MissingReturnStatement"sv,
    "InvalidOperation"sv,
    "Unknown"sv,
};

} // namespace semantic_error_literals

static_assert(
    semantic_error_literals::KIND_NAMES.size() ==
        static_cast<size_t>(std::to_underlying(SemanticErrorKind::Unknown)) + 1,
    "KIND_NAMES size mismatch with SemanticErrorKind enum"
);

enum class SemanticErrorSeverity : uint8_t
{
    Error = 0,
    Warning = 1,
    Info = 2,
    Hint = 3,
};

static_assert(sizeof(SemanticErrorSeverity) == 1, "SemanticErrorSeverity must fit in 1 byte");

[[nodiscard]] constexpr auto enumName(
    SemanticErrorKind kind
) noexcept -> std::string_view
{
    const auto idx = static_cast<size_t>(std::to_underlying(kind));
    return (idx < semantic_error_literals::KIND_NAMES.size())
               ? semantic_error_literals::KIND_NAMES[idx]
               : "Unknown";
}

[[nodiscard]] constexpr auto enumName(
    SemanticErrorSeverity sev
) noexcept -> std::string_view
{
    using std::literals::string_view_literals::operator""sv;
    switch (sev)
    {
    case SemanticErrorSeverity::Error:
        return "error"sv;
    case SemanticErrorSeverity::Warning:
        return "warning"sv;
    case SemanticErrorSeverity::Info:
        return "info"sv;
    case SemanticErrorSeverity::Hint:
        return "hint"sv;
    }
    return "error"sv;
}

struct SemanticRelatedInfo
{
    std::string_view message;
    size_t line = 0;
    size_t column = 0;
    size_t length = 0;
};

[[nodiscard]] constexpr auto isAdvisory(
    SemanticErrorKind kind
) noexcept -> bool
{
    switch (kind)
    {
    case SemanticErrorKind::ShadowedInheritedMember:
    case SemanticErrorKind::ClassVariableShadowsMethod:
    case SemanticErrorKind::LocalVariableShadowsFunction:
    case SemanticErrorKind::LocalVariableShadowsClassMember:
    case SemanticErrorKind::OverloadedFunction:
    case SemanticErrorKind::OverriddenInheritedMethod:
        return true;
    default:
        return false;
    }
}

struct SemanticPlace
{
    size_t line = 0;
    size_t column = 0;
    size_t length = 0;
};

[[nodiscard]] constexpr auto severityOf(
    SemanticErrorKind kind
) noexcept -> SemanticErrorSeverity
{
    switch (kind)
    {
    case SemanticErrorKind::RedundantInheritance:
    case SemanticErrorKind::MissingReturnStatement:
    case SemanticErrorKind::UnreachableCode:
        return SemanticErrorSeverity::Warning;
    default:
        return isAdvisory(kind) ? SemanticErrorSeverity::Warning : SemanticErrorSeverity::Error;
    }
}

[[nodiscard]] constexpr auto messageFormat(
    SemanticErrorKind kind
) noexcept -> std::string_view
{
    using enum SemanticErrorKind;
    switch (kind)
    {
    case UndeclaredVariable:
        return "Undeclared variable '{0}'";
    case UndeclaredFunction:
        return "Undeclared function '{0}'";
    case UndeclaredClass:
        return "Undeclared class '{0}'";
    case TypeMismatch:
        return "Type mismatch: expected '{0}', got '{1}'";
    case InvalidOperandType:
        return "Invalid operand type '{1}' for operator '{0}'";
    case ArgumentCountMismatch:
        return "Expected {0} argument(s), got {1}";
    case ArgumentTypeMismatch:
        return "Argument '{0}': expected type '{1}', got '{2}'";
    case UndefinedMember:
        return "Class '{1}' has no member '{0}'";
    case PrivateMemberAccess:
        return "'{0}' is private in class '{1}'";
    case UndefinedMethodDeclaration:
        return "'{1}.{0}' is declared but not defined";
    case SelfInheritance:
        return "Class '{0}' cannot inherit itself";
    case DuplicateInheritance:
        return "Class '{0}' inherits '{1}' more than once";
    case RedundantInheritance:
        return "Class '{0}' redundantly inherits '{1}' and '{2}' where '{2}' already inherits "
               "'{1}'";
    case CircularClassDependency:
        return "Circular class dependency detected through members in class '{0}'";
    case SelfMemberDependency:
        return "Class '{0}' cannot contain itself as data member '{1}'";
    case ShadowedInheritedMember:
        return "Data member '{1}.{0}' shadows inherited member from '{2}'";
    case ClassVariableShadowsMethod:
        return "Data member '{1}.{0}' shadows method '{1}.{0}'";
    case LocalVariableShadowsFunction:
        return "Local variable '{0}' shadows free function '{0}'";
    case LocalVariableShadowsClassMember:
        return "Local variable '{1}.{0}' shadows data member '{1}.{0}'";
    case OverriddenInheritedMethod:
        return "Method '{1}.{0}' overrides inherited method from '{2}'";
    case InvalidArrayIndexType:
        return "Array index must be integer, got '{0}'";
    case ArrayIndexOutOfBounds:
        return "Array index out of bounds at dimension {0}: maximum valid index is {1}, got {2}";
    case NonArrayIndexed:
        return "Cannot index non-array type '{0}'";
    case CircularInheritance:
        return "Circular inheritance detected in class '{0}'";
    case MissingReturnStatement:
        return "Function '{0}' is missing a return statement";
    case UnreachableCode:
        return "Unreachable code detected";
    default:
        return "{}";
    }
}

struct SemanticError
{
    SemanticErrorKind kind = SemanticErrorKind::Unknown;
    SemanticErrorSeverity severity = SemanticErrorSeverity::Error;
    std::string_view message;
    size_t line = 0;
    size_t column = 0;
    size_t length = 0;
    std::span<const SemanticRelatedInfo> related;
};

class SemanticErrorCollector
{
public:

    explicit SemanticErrorCollector(Arena& arena);
    ~SemanticErrorCollector() = default;
    SemanticErrorCollector(const SemanticErrorCollector&) = delete;
    auto operator=(const SemanticErrorCollector&) -> SemanticErrorCollector& = delete;
    SemanticErrorCollector(SemanticErrorCollector&&) = delete;
    auto operator=(SemanticErrorCollector&&) -> SemanticErrorCollector& = delete;

    void
    add(SemanticErrorKind kind,
        std::string_view message,
        size_t line,
        size_t column,
        size_t length,
        SemanticErrorSeverity severity = SemanticErrorSeverity::Error);

    void addWithRelated(
        SemanticErrorKind kind,
        std::string_view message,
        size_t line,
        size_t column,
        size_t length,
        std::span<const SemanticRelatedInfo> related,
        SemanticErrorSeverity severity = SemanticErrorSeverity::Error
    );

    template <typename... Args>
    void report(
        SemanticErrorKind kind, SemanticPlace place, const Args&... args
    )
    {
        add(kind,
            std::vformat(messageFormat(kind), std::make_format_args(args...)),
            place.line,
            place.column,
            place.length,
            severityOf(kind));
    }

    void
    duplicateDeclaration(std::string_view name, size_t line, size_t column, size_t originalLine);
    void overloadedFunction(
        std::string_view functionName, std::string_view ownerName, size_t line, size_t column
    );
    void arrayDimensionMismatch(
        size_t expected, size_t actual, size_t line, size_t column, size_t length
    );

    [[nodiscard]] auto errors() const noexcept -> std::span<const SemanticError>;

private:

    Arena& arena_;
    std::vector<SemanticError> errors_;

    [[nodiscard]] auto copyRelated(
        std::span<const SemanticRelatedInfo> related
    ) -> std::span<const SemanticRelatedInfo>
    {
        return arena_.copySpan(related);
    }
};

static_assert(
    !std::is_copy_constructible_v<SemanticErrorCollector>,
    "SemanticErrorCollector must not be copy-constructible"
);

#endif // TESSELATE_SEMANTIC_SEMANTICERROR_HPP
