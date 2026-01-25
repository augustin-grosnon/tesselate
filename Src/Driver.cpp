#include "Lexer.hpp"
#include "Arena.hpp"
#include "TokenHelpers.hpp"
#include "ErrorDescriptions.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <iostream>
#include <array>
#include <algorithm>
#include <format>
#include <span>
#include <ranges>
#include <chrono>
#include <cstring>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

namespace fs = std::filesystem;

struct MappedFile
{
    char *data;
    size_t size;

    MappedFile() : data(nullptr), size(0) {}

    MappedFile(char *d, size_t s) : data(d), size(s) {}

    ~MappedFile()
    {
        if (data && data != MAP_FAILED)
        {
            munmap(data, size + 1);
        }
    }

    MappedFile(const MappedFile&) = delete;
    MappedFile &operator=(const MappedFile&) = delete;

    MappedFile(MappedFile &&other) noexcept : data(other.data), size(other.size)
    {
        other.data = nullptr;
        other.size = 0;
    }

    MappedFile &operator=(MappedFile &&other) noexcept
    {
        if (this != &other)
        {
            if (data && data != MAP_FAILED)
            {
                munmap(data, size + 1);
            }
            data = other.data;
            size = other.size;
            other.data = nullptr;
            other.size = 0;
        }
        return *this;
    }

    explicit operator bool() const { return data && data != MAP_FAILED; }
};

class FastFileWriter
{
    private:
        int fd_;
        static constexpr size_t BUF_SIZE = 1 << 20;
        std::unique_ptr<char[]> buf_;
        size_t pos_;

    public:
        FastFileWriter(const fs::path &path) : fd_(-1), pos_(0)
        {
            fd_ = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd_ >= 0)
            {
                buf_ = std::make_unique<char[]>(BUF_SIZE);
            }
        }

        ~FastFileWriter()
        {
            flush();
            if (fd_ >= 0) close(fd_);
        }

        explicit operator bool() const { return fd_ >= 0; }

        __attribute__((always_inline)) inline void append(const char *p, size_t n)
        {
            if (n >= BUF_SIZE / 2)
            {
                flush();
                ::write(fd_, p, n);
                return;
            }

            if (pos_ + n > BUF_SIZE)
            {
                flush();
            }
            std::memcpy(buf_.get() + pos_, p, n);
            pos_ += n;
        }

        __attribute__((always_inline)) inline void append(char c)
        {
            if (pos_ >= BUF_SIZE) flush();
            buf_[pos_++] = c;
        }

        __attribute__((always_inline)) inline void appendInt(size_t value)
        {
            // TODO: cleanup this part
            if (value < 10)
            {
                append(static_cast<char>('0' + value));
                return;
            }
            if (value < 100)
            {
                append(static_cast<char>('0' + value / 10));
                append(static_cast<char>('0' + value % 10));
                return;
            }
            if (value < 1000)
            {
                append(static_cast<char>('0' + value / 100));
                append(static_cast<char>('0' + (value / 10) % 10));
                append(static_cast<char>('0' + value % 10));
                return;
            }
            if (value < 10000)
            {
                append(static_cast<char>('0' + value / 1000));
                append(static_cast<char>('0' + (value / 100) % 10));
                append(static_cast<char>('0' + (value / 10) % 10));
                append(static_cast<char>('0' + value % 10));
                return;
            }
            if (value < 100000)
            {
                append(static_cast<char>('0' + value / 10000));
                append(static_cast<char>('0' + (value / 1000) % 10));
                append(static_cast<char>('0' + (value / 100) % 10));
                append(static_cast<char>('0' + (value / 10) % 10));
                append(static_cast<char>('0' + value % 10));
                return;
            }
            if (value < 1000000)
            {
                append(static_cast<char>('0' + value / 100000));
                append(static_cast<char>('0' + (value / 10000) % 10));
                append(static_cast<char>('0' + (value / 1000) % 10));
                append(static_cast<char>('0' + (value / 100) % 10));
                append(static_cast<char>('0' + (value / 10) % 10));
                append(static_cast<char>('0' + value % 10));
                return;
            }
            if (value < 10000000)
            {
                append(static_cast<char>('0' + value / 1000000));
                append(static_cast<char>('0' + (value / 100000) % 10));
                append(static_cast<char>('0' + (value / 10000) % 10));
                append(static_cast<char>('0' + (value / 1000) % 10));
                append(static_cast<char>('0' + (value / 100) % 10));
                append(static_cast<char>('0' + (value / 10) % 10));
                append(static_cast<char>('0' + value % 10));
                return;
            }
            if (value < 100000000)
            {
                append(static_cast<char>('0' + value / 10000000));
                append(static_cast<char>('0' + (value / 1000000) % 10));
                append(static_cast<char>('0' + (value / 100000) % 10));
                append(static_cast<char>('0' + (value / 10000) % 10));
                append(static_cast<char>('0' + (value / 1000) % 10));
                append(static_cast<char>('0' + (value / 100) %  10));
                append(static_cast<char>('0' + (value / 10) % 10));
                append(static_cast<char>('0' + value % 10));
                return;
            }
            if (value < 1000000000)
            {
                append(static_cast<char>('0' + value / 100000000));
                append(static_cast<char>('0' + (value / 10000000) % 10));
                append(static_cast<char>('0' + (value / 1000000) % 10));
                append(static_cast<char>('0' + (value / 100000) % 10));
                append(static_cast<char>('0' + (value / 10000) % 10));
                append(static_cast<char>('0' + (value / 1000) % 10));
                append(static_cast<char>('0' + (value / 100) % 10));
                append(static_cast<char>('0' + (value / 10) % 10));
                append(static_cast<char>('0' + value % 10));
                return;
            }

            char temp[20];
            int digits = 0;
            size_t v = value;
            do
            {
                temp[digits++] = '0' + (v % 10);
                v /= 10;
            }
            while (v > 0);

            while (digits > 0)
            {
                append(temp[--digits]);
            }
        }

        void flush()
        {
            if (pos_ > 0 && fd_ >= 0)
            {
                ::write(fd_, buf_.get(), pos_);
                pos_ = 0;
            }
        }
};

template<typename Predicate, typename Func>
void forEachFile(const fs::path &dir, Predicate &&pred, Func &&func)
{
    for (const auto &entry : fs::directory_iterator(dir))
    {
        if (entry.is_regular_file() and pred(entry))
            func(entry.path());
    }
}

static constexpr bool isValidTokenForFlaci(TokenType type)
{
    return not isErrorToken(type) and
           type != TokenType::InlineComment and
           type != TokenType::BlockComment and
           type != TokenType::EndOfFile and
           type != TokenType::Unknown;
}

__attribute__((always_inline)) static inline constexpr bool needsEscaping(TokenType type)
{
    return type == TokenType::BlockComment or type == TokenType::UnterminatedBlockComment;
}

static void writeErrorToFile(FastFileWriter &errorsOut, const std::string &filePath, const Token *token)
{
    if (not isErrorToken(token->type)) return;

    errorsOut.append(filePath.c_str(), filePath.size());
    errorsOut.append(':');
    errorsOut.appendInt(token->line);
    errorsOut.append(':');
    errorsOut.appendInt(token->column);
    errorsOut.append(": Lexical error: ", 17);

    const char *desc = getErrorDescription(token->type);
    errorsOut.append(desc, std::strlen(desc));
    errorsOut.append(": \"", 3);

    const char *text = token->lexeme;
    size_t length = token->length;
    bool escapeNeeded = needsEscaping(token->type);

    if (!escapeNeeded)
    {
        if (!std::memchr(text, '\r', length))
        {
            errorsOut.append(text, length);
        }
        else
        {
            const char *it = text;
            const char *end = text + length;
            while (it < end)
            {
                const char *cr = static_cast<const char*>(std::memchr(it, '\r', end - it));
                if (!cr)
                {
                    errorsOut.append(it, end - it);
                    break;
                }
                if (cr > it) errorsOut.append(it, cr - it);
                it = cr + 1;
            }
        }
    }
    else
    {
        const char *it = text;
        const char *end = text + length;
        while (it < end)
        {
            const char *special = it;
            while (special < end)
            {
                char c = *special;
                if (c == '\n' || c == '\r' || c == '\t' || c == '\\' || c == '"')
                    break;
                ++special;
            }

            if (special > it)
                errorsOut.append(it, special - it);

            if (special >= end) break;

            char c = *special;
            switch (c)
            {
                case '\n': errorsOut.append("\\n", 2); break;
                case '\r': break;
                case '\t': errorsOut.append("\\t", 2); break;
                case '\\': errorsOut.append("\\\\", 2); break;
                case '"':  errorsOut.append("\\\"", 2); break;
            }
            it = special + 1;
        }
    }

    errorsOut.append("\"\n", 2);
}

static void writeTokenToFile(FastFileWriter &tokensOut, const Token *token, size_t &currentLine, bool &firstInLine)
{
    if (token->line != currentLine)
    {
        if (not firstInLine) tokensOut.append('\n');
        currentLine = token->line;
        firstInLine = true;
    }

    if (not firstInLine) tokensOut.append(' ');

    tokensOut.append('[');
    auto tokenStr = tokenTypeToStringView(token->type);
    tokensOut.append(tokenStr.str, tokenStr.len);
    tokensOut.append(", ", 2);

    const char *text = token->lexeme;
    size_t length = token->length;
    bool escapeNeeded = needsEscaping(token->type);

    if (!escapeNeeded)
    {
        if (!std::memchr(text, '\r', length))
        {
            tokensOut.append(text, length);
        }
        else
        {
            const char *it = text;
            const char *end = text + length;
            while (it < end)
            {
                const char *cr = static_cast<const char*>(std::memchr(it, '\r', end - it));
                if (!cr)
                {
                    tokensOut.append(it, end - it);
                    break;
                }
                if (cr > it) tokensOut.append(it, cr - it);
                it = cr + 1;
            }
        }
    }
    else
    {
        const char *it = text;
        const char *end = text + length;
        while (it < end)
        {
            const char *special = it;
            while (special < end)
            {
                char c = *special;
                if (c == '\n' || c == '\r' || c == '\t' || c == '\\' || c == '"')
                    break;
                ++special;
            }

            if (special > it)
                tokensOut.append(it, special - it);

            if (special >= end) break;

            char c = *special;
            switch (c)
            {
                case '\n': tokensOut.append("\\n", 2); break;
                case '\r': break;
                case '\t': tokensOut.append("\\t", 2); break;
                case '\\': tokensOut.append("\\\\", 2); break;
                case '"':  tokensOut.append("\\\"", 2); break;
            }
            it = special + 1;
        }
    }

    tokensOut.append(", ", 2);
    tokensOut.appendInt(token->line);
    tokensOut.append(':');
    tokensOut.appendInt(token->column);
    tokensOut.append(']');
    firstInLine = false;
}

static void writeFlaciToken(FastFileWriter &flaciOut, const Token *token, bool &firstInLine)
{
    if (firstInLine)
        firstInLine = false;
    else
        flaciOut.append(' ');

    auto tokenStr = tokenTypeToStringView(token->type);
    flaciOut.append(tokenStr.str, tokenStr.len);
}

static fs::path getOutputDirectory(const fs::path &filePath, bool hasParent)
{
    return fs::path("Test/Output/Lexer") /
           (hasParent ? filePath.parent_path().filename().string() : "") /
           filePath.stem().string();
}

static MappedFile mmapSourceFile(const fs::path &filePath)
{
    int fd = open(filePath.c_str(), O_RDONLY);
    if (fd < 0) return {};

    struct stat st;
    if (fstat(fd, &st) < 0)
    {
        close(fd);
        return {};
    }

    size_t size = st.st_size;
    if (size == 0)
    {
        close(fd);
        return {};
    }

    char *addr = (char*)mmap(nullptr, size + 1, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
    close(fd);

    if (addr == MAP_FAILED)
    {
        return {};
    }

    addr[size] = '\0';

    return MappedFile(addr, size);
}

void processFile(const fs::path &filePath, Arena &arena, size_t &totalTokens, bool hasParent = false)
{
    auto source = mmapSourceFile(filePath);
    if (!source) return;

    auto start = std::chrono::high_resolution_clock::now();
    Lexer lexer(source.data, arena);

    const fs::path baseDir = getOutputDirectory(filePath, hasParent);
    fs::create_directories(baseDir);
    const auto sourceName = filePath.stem().string();

    FastFileWriter tokensOut(baseDir / (sourceName + ".outlextokens"));
    FastFileWriter errorsOut(baseDir / (sourceName + ".outlexerrors"));
    FastFileWriter flaciOut(baseDir / (sourceName + ".outlextokensflaci"));

    if (!tokensOut || !errorsOut || !flaciOut) return;

    const std::string filePathStr = filePath.string();
    size_t currentLine{};
    bool firstInLineToken{true};
    bool firstInLineFlaci{true};
    size_t tokenCount{};

    for (Token *token : lexer)
    {
        writeErrorToFile(errorsOut, filePathStr, token);
        writeTokenToFile(tokensOut, token, currentLine, firstInLineToken);
        writeFlaciToken(flaciOut, token, firstInLineFlaci);
        ++tokenCount;
    }

    tokensOut.append('\n');

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    totalTokens += tokenCount;
    std::cout.width(8);
    std::cout << std::right << tokenCount << " tokens in ";
    std::cout.width(7);
    std::cout.precision(2);
    std::cout << std::fixed << std::right << (duration.count() / 1000.0) << " ms: " << filePath.string() << '\n';
}

int main(int argc, char *argv[])
{
    Arena arena;
    size_t totalTokens{};
    auto start = std::chrono::high_resolution_clock::now();

    if (argc > 1)
    {
        fs::path inputFile(argv[1]);

        if (!fs::exists(inputFile))
        {
            std::cerr << "Error: File '" << inputFile << "' does not exist\n";
            return 1;
        }

        if (!fs::is_regular_file(inputFile))
        {
            std::cerr << "Error: '" << inputFile << "' is not a regular file\n";
            return 1;
        }

        processFile(inputFile, arena, totalTokens);
    }
    else
    {
        const fs::path testDir = "Test/Src";
        auto isSrcFile = [](const auto &entry) { return entry.path().extension() == ".src"; };

        forEachFile(testDir, isSrcFile, [&](const auto &path) { processFile(path, arena, totalTokens); });

        for (const auto &entry : fs::directory_iterator(testDir))
        {
            if (entry.is_directory())
                forEachFile(entry.path(), isSrcFile, [&](const auto &path) { processFile(path, arena, totalTokens, true); });
        }
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << "\nTotal: " << totalTokens << " tokens in ";
    std::cout.precision(2);
    std::cout << std::fixed << (duration.count() / 1000.0) << " seconds\n";

    return 0;
}
