#ifndef COMPILER_UTILS_FILEIO_HPP_
#define COMPILER_UTILS_FILEIO_HPP_

#include <filesystem>
#include <memory>
#include <cstddef>

class MappedFile
{
    private:
        char *data;
        size_t size;

    public:
        MappedFile();
        MappedFile(char *d, size_t s);
        ~MappedFile();

        MappedFile(const MappedFile&) = delete;
        MappedFile &operator=(const MappedFile&) = delete;

        MappedFile(MappedFile &&other) noexcept;
        MappedFile &operator=(MappedFile &&other) noexcept;

        explicit operator bool() const;

        char *getData() const { return data; }
        size_t getSize() const { return size; }
};

class FileWriter
{
    private:
        int fd_;
        static constexpr size_t BUF_SIZE = 1 << 20;
        std::unique_ptr<char[]> buf_;
        size_t pos_;

    public:
        FileWriter(const std::filesystem::path &path);
        ~FileWriter();

        explicit operator bool() const;

        void append(const char *p, size_t n);
        void append(char c);
        void append(char c1, char c2);
        void appendInt(size_t value);
        void flush();
};

MappedFile mmapSourceFile(const std::filesystem::path &filePath);

#endif /* COMPILER_UTILS_FILEIO_HPP_ */
