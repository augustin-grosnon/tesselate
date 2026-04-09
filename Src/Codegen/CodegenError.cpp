#include "Codegen/CodegenError.hpp"
#include <string_view>

void CodegenErrorCollector::add(CodegenErrorKind kind, std::string_view message,
                                CodegenErrorSeverity severity)
{
    errors_.push_back(CodegenError{
        .kind = kind,
        .severity = severity,
        .message = message
    });
}
