#ifndef COMPILER_CODEGEN_CODEGENERROR_HPP_
#define COMPILER_CODEGEN_CODEGENERROR_HPP_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <vector>

enum class CodegenErrorKind : uint8_t
{
    SegmentationMemoryExceeded = 0,
    Unknown
};

static_assert(sizeof(CodegenErrorKind) == 1, "CodegenErrorKind must fit in 1 byte");
static_assert(std::is_same_v<std::underlying_type_t<CodegenErrorKind>, uint8_t>);

enum class CodegenErrorSeverity : uint8_t
{
    Error = 0,
    Warning
};

namespace codegen_error_literals
{
    using std::literals::string_view_literals::operator""sv;

    inline constexpr auto KIND_NAMES = std::array{
        "SegmentationMemoryExceeded"sv,
        "Unknown"sv
    };

    inline constexpr auto SEVERITY_NAMES = std::array{
        "error"sv,
        "warning"sv
    };

    constexpr auto enumName(CodegenErrorKind kind) -> std::string_view { return KIND_NAMES[static_cast<size_t>(kind)]; }
    constexpr auto enumName(CodegenErrorSeverity severity) -> std::string_view { return SEVERITY_NAMES[static_cast<size_t>(severity)]; }
}

using codegen_error_literals::enumName;

struct CodegenError
{
    CodegenErrorKind kind = CodegenErrorKind::Unknown;
    CodegenErrorSeverity severity = CodegenErrorSeverity::Error;
    std::string_view message;
};

class CodegenErrorCollector
{
    public:
        explicit CodegenErrorCollector() = default;
        ~CodegenErrorCollector() = default;
        CodegenErrorCollector(const CodegenErrorCollector &) = delete;
        auto operator=(const CodegenErrorCollector &) -> CodegenErrorCollector & = delete;
        CodegenErrorCollector(CodegenErrorCollector &&) = delete;
        auto operator=(CodegenErrorCollector &&) -> CodegenErrorCollector & = delete;

        void add(CodegenErrorKind kind, std::string_view message,
                 CodegenErrorSeverity severity = CodegenErrorSeverity::Error);

        [[nodiscard]] auto errors() const -> const std::vector<CodegenError> & { return errors_; }
        [[nodiscard]] auto hasErrors() const -> bool
        {
            return std::any_of(errors_.begin(), errors_.end(),
                               [](const CodegenError &err) { return err.severity == CodegenErrorSeverity::Error; });
        }

    private:
        std::vector<CodegenError> errors_;
};

#endif /* COMPILER_CODEGEN_CODEGENERROR_HPP_ */
