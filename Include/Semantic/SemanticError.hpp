#ifndef COMPILER_SEMANTIC_SEMANTICERROR_HPP_
#define COMPILER_SEMANTIC_SEMANTICERROR_HPP_

#include "Memory/Arena.hpp"
#include <algorithm>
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
    SignatureMismatch,
    CircularInheritance,

    UnreachableCode,
    MissingReturnStatement,

    InvalidOperation,
    ConstantModification,

    Unknown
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
        "SignatureMismatch"sv,
        "CircularInheritance"sv,
        "UnreachableCode"sv,
        "MissingReturnStatement"sv,
        "InvalidOperation"sv,
        "ConstantModification"sv,
        "Unknown"sv
    };
} /* namespace semantic_error_literals */

static_assert(semantic_error_literals::KIND_NAMES.size() ==
              static_cast<size_t>(std::to_underlying(SemanticErrorKind::Unknown)) + 1,
              "KIND_NAMES size mismatch with SemanticErrorKind enum");

[[nodiscard]] constexpr auto semanticErrorKindName(SemanticErrorKind kind) noexcept -> std::string_view
{
    const auto idx = static_cast<size_t>(std::to_underlying(kind));
    return (idx < semantic_error_literals::KIND_NAMES.size())
               ? semantic_error_literals::KIND_NAMES[idx]
               : "Unknown";
}

enum class SemanticErrorSeverity : uint8_t
{
    Error = 0,
    Warning = 1,
    Info = 2,
    Hint = 3
};

static_assert(sizeof(SemanticErrorSeverity) == 1, "SemanticErrorSeverity must fit in 1 byte");

[[nodiscard]] constexpr auto semanticErrorSeverityName(SemanticErrorSeverity sev) noexcept -> std::string_view
{
    using std::literals::string_view_literals::operator""sv;
    switch (sev)
    {
        case SemanticErrorSeverity::Error:   return "error"sv;
        case SemanticErrorSeverity::Warning: return "warning"sv;
        case SemanticErrorSeverity::Info:    return "info"sv;
        case SemanticErrorSeverity::Hint:    return "hint"sv;
    }
    return "error"sv;
}

[[nodiscard]] constexpr auto enumName(SemanticErrorKind kind) noexcept -> std::string_view { return semanticErrorKindName(kind); }
[[nodiscard]] constexpr auto enumName(SemanticErrorSeverity sev) noexcept -> std::string_view { return semanticErrorSeverityName(sev); }

struct SemanticRelatedInfo
{
    std::string_view message;
    size_t           line   = 0;
    size_t           column = 0;
    size_t           length = 0;
};

struct SemanticError
{
    SemanticErrorKind     kind     = SemanticErrorKind::Unknown;
    SemanticErrorSeverity severity = SemanticErrorSeverity::Error;
    std::string_view      message;
    size_t                line   = 0;
    size_t                column = 0;
    size_t                length = 0;
    std::span<const SemanticRelatedInfo> related;
};

class SemanticErrorCollector
{
    public:
        explicit SemanticErrorCollector(Arena &arena) : arena_(arena) {}
        ~SemanticErrorCollector() = default;

        SemanticErrorCollector(const SemanticErrorCollector &) = delete;
        auto operator=(const SemanticErrorCollector &) -> SemanticErrorCollector & = delete;
        SemanticErrorCollector(SemanticErrorCollector &&) = delete;
        auto operator=(SemanticErrorCollector &&) -> SemanticErrorCollector & = delete;

        void add(SemanticErrorKind kind, std::string_view message,
                 size_t line, size_t column, size_t length,
                 SemanticErrorSeverity severity = SemanticErrorSeverity::Error)
        {
            errors_.push_back({kind, severity, arena_.copyStr(message), line, column, length, {}});
        }

        void addWithRelated(SemanticErrorKind kind, std::string_view message,
                            size_t line, size_t column, size_t length,
                            std::span<const SemanticRelatedInfo> related,
                            SemanticErrorSeverity severity = SemanticErrorSeverity::Error)
        {
            const auto relatedCopy = copyRelated(related);
            errors_.push_back({kind, severity, arena_.copyStr(message), line, column, length, relatedCopy});
        }

        void undeclaredVariable(std::string_view name, size_t line, size_t column)
        {
            add(SemanticErrorKind::UndeclaredVariable,
                std::format("Undeclared variable '{}'", name),
                line, column, name.size());
        }

        void undeclaredFunction(std::string_view name, size_t line, size_t column)
        {
            add(SemanticErrorKind::UndeclaredFunction,
                std::format("Undeclared function '{}'", name),
                line, column, name.size());
        }

        void undeclaredClass(std::string_view name, size_t line, size_t column)
        {
            add(SemanticErrorKind::UndeclaredClass,
                std::format("Undeclared class '{}'", name),
                line, column, name.size());
        }

        void duplicateDeclaration(std::string_view name, size_t line, size_t column, size_t originalLine)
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

        void typeMismatch(std::string_view expected, std::string_view actual,
                          size_t line, size_t column, size_t length)
        {
            add(SemanticErrorKind::TypeMismatch,
                std::format("Type mismatch: expected '{}', got '{}'", expected, actual),
                line, column, length);
        }

        void invalidOperandType(std::string_view op, std::string_view type,
                                size_t line, size_t column)
        {
            add(SemanticErrorKind::InvalidOperandType,
                std::format("Invalid operand type '{}' for operator '{}'", type, op),
                line, column, op.size());
        }

        void argumentCountMismatch(size_t expected, size_t actual,
                                   size_t line, size_t column, size_t length)
        {
            add(SemanticErrorKind::ArgumentCountMismatch,
                std::format("Expected {} argument(s), got {}", expected, actual),
                line, column, length);
        }

        void argumentTypeMismatch(std::string_view paramName,
                                  std::string_view expected, std::string_view actual,
                                  size_t line, size_t column, size_t length)
        {
            add(SemanticErrorKind::ArgumentTypeMismatch,
                std::format("Argument '{}': expected type '{}', got '{}'", paramName, expected, actual),
                line, column, length);
        }

        void undefinedMember(std::string_view member, std::string_view className,
                             size_t line, size_t column)
        {
            add(SemanticErrorKind::UndefinedMember,
                std::format("Class '{}' has no member '{}'", className, member),
                line, column, member.size());
        }

        void privateMemberAccess(std::string_view member, std::string_view className,
                                 size_t line, size_t column)
        {
            add(SemanticErrorKind::PrivateMemberAccess,
                std::format("'{}' is private in class '{}'", member, className),
                line, column, member.size());
        }

        void orphanMethodDefinition(std::string_view method, std::string_view className,
                                    size_t line, size_t column)
        {
            add(SemanticErrorKind::OrphanMethodDefinition,
                std::format("'{}' is not declared in class '{}'", method, className),
                line, column, method.size());
        }

        void signatureMismatch(std::string_view method, std::string_view className,
                               std::string_view reason, size_t line, size_t column)
        {
            add(SemanticErrorKind::SignatureMismatch,
                std::format("Definition of '{}::{}' does not match its declaration: {}",
                            className, method, reason),
                line, column, method.size());
        }

        void arrayDimensionMismatch(size_t expected, size_t actual,
                                    size_t line, size_t column, size_t length)
        {
            add(SemanticErrorKind::ArrayDimensionMismatch,
                std::format("Array dimension mismatch: expected {}, got {}", expected, actual),
                line, column, length);
        }

        void nonArrayIndexed(std::string_view type, size_t line, size_t column, size_t length)
        {
            add(SemanticErrorKind::NonArrayIndexed,
                std::format("Cannot index non-array type '{}'", type),
                line, column, length);
        }

        void circularInheritance(std::string_view className, size_t line, size_t column)
        {
            add(SemanticErrorKind::CircularInheritance,
                std::format("Circular inheritance detected in class '{}'", className),
                line, column, className.size());
        }

        void missingReturnStatement(std::string_view funcName, size_t line, size_t column)
        {
            add(SemanticErrorKind::MissingReturnStatement,
                std::format("Function '{}' is missing a return statement", funcName),
                line, column, funcName.size(),
                SemanticErrorSeverity::Warning);
        }

        void unreachableCode(size_t line, size_t column, size_t length)
        {
            add(SemanticErrorKind::UnreachableCode,
                "Unreachable code detected",
                line, column, length,
                SemanticErrorSeverity::Warning);
        }

        [[nodiscard]] auto errors() const noexcept -> std::span<const SemanticError> { return errors_; }

        [[nodiscard]] auto hasErrors() const noexcept -> bool
        {
            return std::ranges::any_of(errors_, [](const SemanticError &e) -> bool {
                return e.severity == SemanticErrorSeverity::Error;
            });
        }

        [[nodiscard]] auto errorCount() const noexcept -> size_t
        {
            return static_cast<size_t>(std::ranges::count_if(errors_, [](const SemanticError &e) {
                return e.severity == SemanticErrorSeverity::Error;
            }));
        }

        [[nodiscard]] auto warningCount() const noexcept -> size_t
        {
            return static_cast<size_t>(std::ranges::count_if(errors_, [](const SemanticError &e) {
                return e.severity == SemanticErrorSeverity::Warning;
            }));
        }

        void clear() { errors_.clear(); }

    private:
        Arena                      &arena_;
        std::vector<SemanticError>  errors_;

        [[nodiscard]] auto copyRelated(std::span<const SemanticRelatedInfo> related) -> std::span<const SemanticRelatedInfo>
        {
            if (related.empty()) { return {}; }
            auto *copy = static_cast<SemanticRelatedInfo *>(arena_.allocate(
                sizeof(SemanticRelatedInfo) * related.size(),
                alignof(SemanticRelatedInfo)));
            for (size_t i = 0; i < related.size(); ++i) { copy[i] = related[i]; }
            return {copy, related.size()};
        }
};

static_assert(!std::is_copy_constructible_v<SemanticErrorCollector>,
              "SemanticErrorCollector must not be copy-constructible");

#endif /* COMPILER_SEMANTIC_SEMANTICERROR_HPP_ */
