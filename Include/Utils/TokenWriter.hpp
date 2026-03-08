#ifndef COMPILER_UTILS_TOKENWRITER_HPP_
#define COMPILER_UTILS_TOKENWRITER_HPP_

#include "Token.hpp"
#include "FileWriter.hpp"
#include <cstddef>
#include <string_view>

[[nodiscard]] auto needsEscaping(TokenType type) -> bool;

void appendEscapedText(FileWriter &out, const char *text, size_t length, bool escapeNeeded);

void writeToken(FileWriter &tokensOut, FileWriter &flaciOut, FileWriter &errorsOut, const Token *token, std::string_view filePath, size_t &currentLine, bool &firstInLineToken, bool &firstInLineFlaci);

#endif /* COMPILER_UTILS_TOKENWRITER_HPP_ */
