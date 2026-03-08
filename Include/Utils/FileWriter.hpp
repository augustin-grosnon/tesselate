#ifndef COMPILER_UTILS_FILEWRITER_HPP_
#define COMPILER_UTILS_FILEWRITER_HPP_

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string_view>

class FileWriter
{
    public:
        FileWriter();
        explicit FileWriter(const std::filesystem::path &path);
        ~FileWriter();
        FileWriter(const FileWriter &) = delete;
        auto operator=(const FileWriter &) -> FileWriter & = delete;
        FileWriter(FileWriter &&) = delete;
        auto operator=(FileWriter &&) -> FileWriter & = delete;

        explicit operator bool() const;
        void open(const std::filesystem::path &path);

        // TODO: add operators to make usage easier

        void append(const char *ptr, size_t n);
        void append(std::string_view sv);
        void append(char chr);
        void append(char chr1, char chr2);
        void appendInt(size_t value);
        void flush();

    private:
        int fd_;
        static constexpr size_t BUF_SIZE = 1 << 20;
        std::unique_ptr<char[]> buf_;
        size_t pos_;
};

#endif /* COMPILER_UTILS_FILEWRITER_HPP_ */
