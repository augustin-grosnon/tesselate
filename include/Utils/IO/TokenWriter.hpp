#ifndef UTILS_IO_TOKENWRITER_HPP
#define UTILS_IO_TOKENWRITER_HPP

#include "Lexer/Token.hpp"
#include "Utils/IO/FileWriter.hpp"

#include <cstddef>
#include <span>
#include <string_view>

[[nodiscard]] auto needsEscaping(TokenType type) noexcept -> bool;

void appendEscapedText(FileWriter& out, std::span<const char> text, bool escapeNeeded);

void writeToken(
    FileWriter& tokensOut,
    FileWriter& flaciOut,
    FileWriter& errorsOut,
    const Token* token,
    std::string_view filePath,
    size_t& currentLine,
    bool& firstInLineToken,
    bool& firstInLineFlaci
);

#endif // UTILS_IO_TOKENWRITER_HPP
