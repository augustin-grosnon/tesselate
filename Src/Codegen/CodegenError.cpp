#include "Codegen/CodegenError.hpp"

void CodegenErrorCollector::add(CodegenErrorKind kind, std::string_view message,
                                CodegenErrorSeverity severity)
{
    errors_.push_back(CodegenError{
        .kind = kind,
        .severity = severity,
        .message = message
    });
}
