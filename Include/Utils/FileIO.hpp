#ifndef COMPILER_UTILS_FILEIO_HPP_
#define COMPILER_UTILS_FILEIO_HPP_

#include <filesystem>
#include <memory>
#include <cstddef>

class MappedFile
{
    private:
        char *data_;
        size_t size_;

    public:
        MappedFile();
        MappedFile(char *data, size_t size);
        ~MappedFile();

        MappedFile(const MappedFile&) = delete;
        auto operator=(const MappedFile&) -> MappedFile & = delete;

        MappedFile(MappedFile &&other) noexcept;
        auto operator=(MappedFile &&other) noexcept -> MappedFile &;

        explicit operator bool() const;

        [[nodiscard]] auto getData() const -> char * { return data_; }
        [[nodiscard]] auto getSize() const -> size_t { return size_; }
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

        void append(const char *ptr, size_t n);
        void append(char chr);
        void append(char chr1, char chr2);
        void appendInt(size_t value);
        void flush();
};

auto mmapSourceFile(const std::filesystem::path &filePath) -> MappedFile;

#endif /* COMPILER_UTILS_FILEIO_HPP_ */
