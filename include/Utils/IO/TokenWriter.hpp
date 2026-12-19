#ifndef COMPILER_UTILS_IO_TOKENWRITER_HPP_
#define COMPILER_UTILS_IO_TOKENWRITER_HPP_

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

#endif /* COMPILER_UTILS_IO_TOKENWRITER_HPP_ */
