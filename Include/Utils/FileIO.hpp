#ifndef COMPILER_UTILS_FILEIO_HPP_
#define COMPILER_UTILS_FILEIO_HPP_

#include <cstddef>
#include <filesystem>
#include <memory>

// TODO(agrosnon): separate files

class MappedFile
{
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

    private:
        char *data_;
        size_t size_;
};

class FileWriter
{
    public:
        FileWriter();
        explicit FileWriter(const std::filesystem::path &path);
        ~FileWriter();
        FileWriter(const FileWriter&) = delete;
        auto operator=(const FileWriter&) -> FileWriter & = delete;
        FileWriter(FileWriter&&) = delete;
        auto operator=(FileWriter&&) -> FileWriter & = delete;

        explicit operator bool() const;
        void open(const std::filesystem::path &path);

        // TODO(agrosnon): add operators to make usage easier

        void append(const char *ptr, size_t n);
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

auto mmapSourceFile(const std::filesystem::path &filePath) -> MappedFile;

#endif /* COMPILER_UTILS_FILEIO_HPP_ */
