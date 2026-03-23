#ifndef COMPILER_SEMANTIC_SEMANTICERROR_HPP_
#define COMPILER_SEMANTIC_SEMANTICERROR_HPP_

#include "Memory/Arena.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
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
    ConstantModification, // TODO: remove if not used anymore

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
        "ConstantModification"sv,
        "Unknown"sv
    };
} /* namespace semantic_error_literals */

static_assert(semantic_error_literals::KIND_NAMES.size() ==
              static_cast<size_t>(std::to_underlying(SemanticErrorKind::Unknown)) + 1,
              "KIND_NAMES size mismatch with SemanticErrorKind enum");

enum class SemanticErrorSeverity : uint8_t
{
    Error = 0,
    Warning = 1,
    Info = 2,
    Hint = 3
};

static_assert(sizeof(SemanticErrorSeverity) == 1, "SemanticErrorSeverity must fit in 1 byte");

[[nodiscard]] constexpr auto enumName(SemanticErrorKind kind) noexcept -> std::string_view
{
    const auto idx = static_cast<size_t>(std::to_underlying(kind));
    return (idx < semantic_error_literals::KIND_NAMES.size())
            ? semantic_error_literals::KIND_NAMES[idx]
            : "Unknown";
}

[[nodiscard]] constexpr auto enumName(SemanticErrorSeverity sev) noexcept -> std::string_view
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
    size_t                line     = 0;
    size_t                column   = 0;
    size_t                length   = 0;
    std::span<const SemanticRelatedInfo> related;
};

class SemanticErrorCollector
{
    public:
        explicit SemanticErrorCollector(Arena &arena);
        ~SemanticErrorCollector()                                                  = default;
        SemanticErrorCollector(const SemanticErrorCollector &)                     = delete;
        auto operator=(const SemanticErrorCollector &) -> SemanticErrorCollector & = delete;
        SemanticErrorCollector(SemanticErrorCollector &&)                          = delete;
        auto operator=(SemanticErrorCollector &&) -> SemanticErrorCollector &      = delete;

        void add(SemanticErrorKind kind, std::string_view message,
                 size_t line, size_t column, size_t length,
                 SemanticErrorSeverity severity = SemanticErrorSeverity::Error);

        void addWithRelated(SemanticErrorKind kind, std::string_view message,
                            size_t line, size_t column, size_t length,
                            std::span<const SemanticRelatedInfo> related,
                            SemanticErrorSeverity severity = SemanticErrorSeverity::Error);

        void undeclaredVariable(std::string_view name, size_t line, size_t column);
        void undeclaredFunction(std::string_view name, size_t line, size_t column);
        void undeclaredClass(std::string_view name, size_t line, size_t column);
        void duplicateDeclaration(std::string_view name, size_t line, size_t column, size_t originalLine);
        void typeMismatch(std::string_view expected, std::string_view actual,
                          size_t line, size_t column, size_t length);
        void invalidOperandType(std::string_view op, std::string_view type,
                                size_t line, size_t column);
        void argumentCountMismatch(size_t expected, size_t actual,
                                   size_t line, size_t column, size_t length);
        void argumentTypeMismatch(std::string_view paramName,
                                  std::string_view expected, std::string_view actual,
                                  size_t line, size_t column, size_t length);
        void undefinedMember(std::string_view member, std::string_view className,
                             size_t line, size_t column);
        void privateMemberAccess(std::string_view member, std::string_view className,
                                 size_t line, size_t column);
        void orphanMethodDefinition(std::string_view method, std::string_view className,
                                    size_t line, size_t column);
        void undefinedMethodDeclaration(std::string_view method, std::string_view className,
                                        size_t line, size_t column);
        void signatureMismatch(std::string_view method, std::string_view className,
                               std::string_view reason, size_t line, size_t column);
        void selfInheritance(std::string_view className, size_t line, size_t column);
        void duplicateInheritance(std::string_view className, std::string_view parentName,
                                  size_t line, size_t column);
        void redundantInheritance(std::string_view className,
                                  std::string_view directParent,
                                  std::string_view inheritedParent,
                                  size_t line, size_t column);
        void circularClassDependency(std::string_view className, size_t line, size_t column);
        void selfMemberDependency(std::string_view className, std::string_view memberName,
                                  size_t line, size_t column);
        void shadowedInheritedMember(std::string_view member, std::string_view className,
                                     std::string_view inheritedFrom, size_t line, size_t column);
        void classVariableShadowsMethod(std::string_view variable, std::string_view className,
                                        size_t line, size_t column);
        void localVariableShadowsFunction(std::string_view variable, size_t line, size_t column);
        void localVariableShadowsClassMember(std::string_view variable, std::string_view className,
                                             size_t line, size_t column);
        void overloadedFunction(std::string_view functionName, std::string_view ownerName,
                                size_t line, size_t column);
        void overriddenInheritedMethod(std::string_view method, std::string_view className,
                                       std::string_view inheritedFrom, size_t line, size_t column);
        void invalidArrayIndexType(std::string_view actualType, size_t line, size_t column, size_t length);
        void arrayIndexOutOfBounds(size_t dimension, int maxIndex, int actualIndex,
                                   size_t line, size_t column, size_t length);
        void arrayDimensionMismatch(size_t expected, size_t actual,
                                    size_t line, size_t column, size_t length);
        void nonArrayIndexed(std::string_view type, size_t line, size_t column, size_t length);
        void circularInheritance(std::string_view className, size_t line, size_t column);
        void missingReturnStatement(std::string_view funcName, size_t line, size_t column);
        void unreachableCode(size_t line, size_t column, size_t length);

        [[nodiscard]] auto errors() const noexcept -> std::span<const SemanticError>;
        [[nodiscard]] auto hasErrors() const noexcept -> bool;
        [[nodiscard]] auto errorCount() const noexcept -> size_t;
        [[nodiscard]] auto warningCount() const noexcept -> size_t;
        void clear();

    private:
        Arena                      &arena_;
        std::vector<SemanticError>  errors_;

        [[nodiscard]] auto copyRelated(std::span<const SemanticRelatedInfo> related) -> std::span<const SemanticRelatedInfo>
        {
            return arena_.copySpan(related);
        }
};

static_assert(!std::is_copy_constructible_v<SemanticErrorCollector>, "SemanticErrorCollector must not be copy-constructible");

#endif /* COMPILER_SEMANTIC_SEMANTICERROR_HPP_ */
