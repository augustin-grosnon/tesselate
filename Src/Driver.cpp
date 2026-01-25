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

        inline void append(const char *p, size_t n)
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

        inline void append(char c)
        {
            if (pos_ >= BUF_SIZE) flush();
            buf_[pos_++] = c;
        }

        __attribute__((always_inline)) inline void append(char c1, char c2)
        {
            if (pos_ + 2 > BUF_SIZE) flush();
            buf_[pos_++] = c1;
            buf_[pos_++] = c2;
        }

        __attribute__((always_inline)) inline void appendInt(size_t value)
        {
            static constexpr char digits[200] =
            {
                '0','0','0','1','0','2','0','3','0','4','0','5','0','6','0','7','0','8','0','9',
                '1','0','1','1','1','2','1','3','1','4','1','5','1','6','1','7','1','8','1','9',
                '2','0','2','1','2','2','2','3','2','4','2','5','2','6','2','7','2','8','2','9',
                '3','0','3','1','3','2','3','3','3','4','3','5','3','6','3','7','3','8','3','9',
                '4','0','4','1','4','2','4','3','4','4','4','5','4','6','4','7','4','8','4','9',
                '5','0','5','1','5','2','5','3','5','4','5','5','5','6','5','7','5','8','5','9',
                '6','0','6','1','6','2','6','3','6','4','6','5','6','6','6','7','6','8','6','9',
                '7','0','7','1','7','2','7','3','7','4','7','5','7','6','7','7','7','8','7','9',
                '8','0','8','1','8','2','8','3','8','4','8','5','8','6','8','7','8','8','8','9',
                '9','0','9','1','9','2','9','3','9','4','9','5','9','6','9','7','9','8','9','9'
            };

            if (value < 100)
            {
                if (value < 10)
                {
                    if (pos_ >= BUF_SIZE) flush();
                    buf_[pos_++] = static_cast<char>('0' + value);
                    return;
                }
                if (pos_ + 2 > BUF_SIZE) flush();
                buf_[pos_++] = digits[value * 2];
                buf_[pos_++] = digits[value * 2 + 1];
                return;
            }

            if (value < 10000)
            {
                if (value < 1000)
                {
                    if (pos_ + 3 > BUF_SIZE) flush();
                    buf_[pos_++] = static_cast<char>('0' + value / 100);
                    size_t rem = value % 100;
                    buf_[pos_++] = digits[rem * 2];
                    buf_[pos_++] = digits[rem * 2 + 1];
                    return;
                }
                if (pos_ + 4 > BUF_SIZE) flush();
                buf_[pos_++] = static_cast<char>('0' + value / 1000);
                value %= 1000;
                buf_[pos_++] = static_cast<char>('0' + value / 100);
                size_t rem = value % 100;
                buf_[pos_++] = digits[rem * 2];
                buf_[pos_++] = digits[rem * 2 + 1];
                return;
            }

            if (value < 1000000)
            {
                if (value < 100000)
                {
                    if (pos_ + 5 > BUF_SIZE) flush();
                    buf_[pos_++] = static_cast<char>('0' + value / 10000);
                    value %= 10000;
                    buf_[pos_++] = static_cast<char>('0' + value / 1000);
                    value %= 1000;
                    buf_[pos_++] = static_cast<char>('0' + value / 100);
                    size_t rem = value % 100;
                    buf_[pos_++] = digits[rem * 2];
                    buf_[pos_++] = digits[rem * 2 + 1];
                    return;
                }
                if (pos_ + 6 > BUF_SIZE) flush();
                buf_[pos_++] = static_cast<char>('0' + value / 100000);
                value %= 100000;
                buf_[pos_++] = static_cast<char>('0' + value / 10000);
                value %= 10000;
                buf_[pos_++] = static_cast<char>('0' + value / 1000);
                value %= 1000;
                buf_[pos_++] = static_cast<char>('0' + value / 100);
                size_t rem = value % 100;
                buf_[pos_++] = digits[rem * 2];
                buf_[pos_++] = digits[rem * 2 + 1];
                return;
            }

            char temp[20];
            int numDigits = 0;
            size_t v = value;
            do
            {
                temp[numDigits++] = '0' + (v % 10);
                v /= 10;
            }
            while (v > 0);

            while (numDigits > 0)
            {
                append(temp[--numDigits]);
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

static inline constexpr bool needsEscaping(TokenType type)
{
    return type == TokenType::BlockComment or type == TokenType::UnterminatedBlockComment;
}

static inline void appendEscapedText(FastFileWriter &out, const char *text, size_t length, bool escapeNeeded)
{
    if (!escapeNeeded)
    {
        const char *cr = static_cast<const char*>(std::memchr(text, '\r', length));
        if (!cr)
        {
            out.append(text, length);
        }
        else
        {
            const char *it = text;
            const char *end = text + length;
            while (it < end)
            {
                cr = static_cast<const char*>(std::memchr(it, '\r', end - it));
                if (!cr)
                {
                    out.append(it, end - it);
                    break;
                }
                if (cr > it) out.append(it, cr - it);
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
                out.append(it, special - it);

            if (special >= end) break;

            char c = *special;
            switch (c)
            {
                case '\n': out.append("\\n", 2); break;
                case '\r': break;
                case '\t': out.append("\\t", 2); break;
                case '\\': out.append("\\\\", 2); break;
                case '"':  out.append("\\\"", 2); break;
            }
            it = special + 1;
        }
    }
}

static inline void writeToken(FastFileWriter &tokensOut, FastFileWriter &flaciOut, FastFileWriter &errorsOut, const Token *token, const std::string &filePath, size_t &currentLine, bool &firstInLineToken, bool &firstInLineFlaci)
{
    auto tokenStr = tokenTypeToStringView(token->type);
    bool escapeNeeded = needsEscaping(token->type);

    if (isErrorToken(token->type))
    {
        errorsOut.append(filePath.c_str(), filePath.size());
        errorsOut.append(':');
        errorsOut.appendInt(token->line);
        errorsOut.append(':');
        errorsOut.appendInt(token->column);
        errorsOut.append(": Lexical error: ", 17);

        const char *desc = getErrorDescription(token->type);
        errorsOut.append(desc, std::strlen(desc));
        errorsOut.append(": \"", 3);

        appendEscapedText(errorsOut, token->lexeme, token->length, escapeNeeded);

        errorsOut.append("\"\n", 2);
    }

    if (token->line != currentLine)
    {
        if (!firstInLineToken) tokensOut.append('\n');
        currentLine = token->line;
        firstInLineToken = true;
    }

    if (!firstInLineToken) tokensOut.append(' ');

    tokensOut.append('[');
    tokensOut.append(tokenStr.str, tokenStr.len);
    tokensOut.append(", ", 2);

    appendEscapedText(tokensOut, token->lexeme, token->length, escapeNeeded);

    tokensOut.append(", ", 2);
    tokensOut.appendInt(token->line);
    tokensOut.append(':');
    tokensOut.appendInt(token->column);
    tokensOut.append(']');
    firstInLineToken = false;

    if (!firstInLineFlaci)
        flaciOut.append(' ');
    else
        firstInLineFlaci = false;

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
        writeToken(tokensOut, flaciOut, errorsOut, token, filePathStr, currentLine, firstInLineToken, firstInLineFlaci);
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

/*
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

        inline void append(const char *p, size_t n)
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

        inline void append(char c)
        {
            if (__builtin_expect(pos_ >= BUF_SIZE, 0)) flush();
            buf_[pos_++] = c;
        }

        __attribute__((always_inline)) inline void append(char c1, char c2)
        {
            if (__builtin_expect(pos_ + 2 > BUF_SIZE, 0)) flush();
            buf_[pos_++] = c1;
            buf_[pos_++] = c2;
        }

        __attribute__((always_inline)) inline void appendInt(size_t value)
        {
            static constexpr char digits[200] = {
                '0','0','0','1','0','2','0','3','0','4','0','5','0','6','0','7','0','8','0','9',
                '1','0','1','1','1','2','1','3','1','4','1','5','1','6','1','7','1','8','1','9',
                '2','0','2','1','2','2','2','3','2','4','2','5','2','6','2','7','2','8','2','9',
                '3','0','3','1','3','2','3','3','3','4','3','5','3','6','3','7','3','8','3','9',
                '4','0','4','1','4','2','4','3','4','4','4','5','4','6','4','7','4','8','4','9',
                '5','0','5','1','5','2','5','3','5','4','5','5','5','6','5','7','5','8','5','9',
                '6','0','6','1','6','2','6','3','6','4','6','5','6','6','6','7','6','8','6','9',
                '7','0','7','1','7','2','7','3','7','4','7','5','7','6','7','7','7','8','7','9',
                '8','0','8','1','8','2','8','3','8','4','8','5','8','6','8','7','8','8','8','9',
                '9','0','9','1','9','2','9','3','9','4','9','5','9','6','9','7','9','8','9','9'
            };

            if (__builtin_expect(value < 100, 1))
            {
                if (value < 10)
                {
                    if (__builtin_expect(pos_ >= BUF_SIZE, 0)) flush();
                    buf_[pos_++] = static_cast<char>('0' + value);
                    return;
                }
                if (__builtin_expect(pos_ + 2 > BUF_SIZE, 0)) flush();
                buf_[pos_++] = digits[value * 2];
                buf_[pos_++] = digits[value * 2 + 1];
                return;
            }

            if (__builtin_expect(value < 10000, 1))
            {
                if (value < 1000)
                {
                    if (__builtin_expect(pos_ + 3 > BUF_SIZE, 0)) flush();
                    buf_[pos_++] = static_cast<char>('0' + value / 100);
                    size_t rem = value % 100;
                    buf_[pos_++] = digits[rem * 2];
                    buf_[pos_++] = digits[rem * 2 + 1];
                    return;
                }
                if (__builtin_expect(pos_ + 4 > BUF_SIZE, 0)) flush();
                buf_[pos_++] = static_cast<char>('0' + value / 1000);
                value %= 1000;
                buf_[pos_++] = static_cast<char>('0' + value / 100);
                size_t rem = value % 100;
                buf_[pos_++] = digits[rem * 2];
                buf_[pos_++] = digits[rem * 2 + 1];
                return;
            }

            if (value < 1000000)
            {
                if (value < 100000)
                {
                    if (__builtin_expect(pos_ + 5 > BUF_SIZE, 0)) flush();
                    buf_[pos_++] = static_cast<char>('0' + value / 10000);
                    value %= 10000;
                    buf_[pos_++] = static_cast<char>('0' + value / 1000);
                    value %= 1000;
                    buf_[pos_++] = static_cast<char>('0' + value / 100);
                    size_t rem = value % 100;
                    buf_[pos_++] = digits[rem * 2];
                    buf_[pos_++] = digits[rem * 2 + 1];
                    return;
                }
                if (__builtin_expect(pos_ + 6 > BUF_SIZE, 0)) flush();
                buf_[pos_++] = static_cast<char>('0' + value / 100000);
                value %= 100000;
                buf_[pos_++] = static_cast<char>('0' + value / 10000);
                value %= 10000;
                buf_[pos_++] = static_cast<char>('0' + value / 1000);
                value %= 1000;
                buf_[pos_++] = static_cast<char>('0' + value / 100);
                size_t rem = value % 100;
                buf_[pos_++] = digits[rem * 2];
                buf_[pos_++] = digits[rem * 2 + 1];
                return;
            }

            char temp[20];
            int numDigits = 0;
            size_t v = value;
            do
            {
                temp[numDigits++] = '0' + (v % 10);
                v /= 10;
            }
            while (v > 0);

            while (numDigits > 0)
            {
                append(temp[--numDigits]);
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

static inline constexpr bool needsEscaping(TokenType type)
{
    return type == TokenType::BlockComment or type == TokenType::UnterminatedBlockComment;
}

static inline void appendEscapedText(FastFileWriter &out, const char *text, size_t length, bool escapeNeeded)
{
    if (!escapeNeeded)
    {
        const char *cr = static_cast<const char*>(std::memchr(text, '\r', length));
        if (!cr)
        {
            out.append(text, length);
        }
        else
        {
            const char *it = text;
            const char *end = text + length;
            while (it < end)
            {
                cr = static_cast<const char*>(std::memchr(it, '\r', end - it));
                if (!cr)
                {
                    out.append(it, end - it);
                    break;
                }
                if (cr > it) out.append(it, cr - it);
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
                out.append(it, special - it);

            if (special >= end) break;

            char c = *special;
            switch (c)
            {
                case '\n': out.append("\\n", 2); break;
                case '\r': break;
                case '\t': out.append("\\t", 2); break;
                case '\\': out.append("\\\\", 2); break;
                case '"':  out.append("\\\"", 2); break;
            }
            it = special + 1;
        }
    }
}

static inline void writeToken(FastFileWriter &tokensOut, FastFileWriter &flaciOut, FastFileWriter &errorsOut, const Token *token, const std::string &filePath, size_t &currentLine, bool &firstInLineToken, bool &firstInLineFlaci)
{
    auto tokenStr = tokenTypeToStringView(token->type);
    bool escapeNeeded = needsEscaping(token->type);

    if (isErrorToken(token->type))
    {
        errorsOut.append(filePath.c_str(), filePath.size());
        errorsOut.append(':');
        errorsOut.appendInt(token->line);
        errorsOut.append(':');
        errorsOut.appendInt(token->column);
        errorsOut.append(": Lexical error: ", 17);

        const char *desc = getErrorDescription(token->type);
        errorsOut.append(desc, std::strlen(desc));
        errorsOut.append(": \"", 3);

        appendEscapedText(errorsOut, token->lexeme, token->length, escapeNeeded);

        errorsOut.append("\"\n", 2);
    }

    if (token->line != currentLine)
    {
        if (!firstInLineToken) tokensOut.append('\n');
        currentLine = token->line;
        firstInLineToken = true;
    }

    if (!firstInLineToken) tokensOut.append(' ');

    tokensOut.append('[');
    tokensOut.append(tokenStr.str, tokenStr.len);
    tokensOut.append(", ", 2);

    appendEscapedText(tokensOut, token->lexeme, token->length, escapeNeeded);

    tokensOut.append(", ", 2);
    tokensOut.appendInt(token->line);
    tokensOut.append(':');
    tokensOut.appendInt(token->column);
    tokensOut.append(']');
    firstInLineToken = false;

    if (!firstInLineFlaci)
        flaciOut.append(' ');
    else
        firstInLineFlaci = false;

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
        writeToken(tokensOut, flaciOut, errorsOut, token, filePathStr, currentLine, firstInLineToken, firstInLineFlaci);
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
*/
