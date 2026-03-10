#ifndef COMPILER_UTILS_IO_MAPPEDFILE_HPP_
#define COMPILER_UTILS_IO_MAPPEDFILE_HPP_

#include <cstddef>
#include <expected>
#include <filesystem>
#include <system_error>

class MappedFile
{
    public:
        MappedFile();
        MappedFile(char *data, size_t size);
        ~MappedFile();
        MappedFile(const MappedFile &) = delete;
        auto operator=(const MappedFile &) -> MappedFile & = delete;
        MappedFile(MappedFile &&other) noexcept;
        auto operator=(MappedFile &&other) noexcept -> MappedFile &;

        explicit operator bool() const;

        // TODO: move all impl to .cpp
        [[nodiscard]] auto getData() const -> char * { return data_; }
        [[nodiscard]] auto getSize() const -> size_t { return size_; }

    private:
        char  *data_;
        size_t size_;
};

[[nodiscard]] auto mmapSourceFile(const std::filesystem::path &filePath) -> std::expected<MappedFile, std::error_code>; // TODO: move into MappedFile class as static method

#endif /* COMPILER_UTILS_IO_MAPPEDFILE_HPP_ */
