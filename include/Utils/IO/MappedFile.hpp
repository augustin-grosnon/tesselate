#ifndef COMPILER_UTILS_IO_MAPPEDFILE_HPP_
#define COMPILER_UTILS_IO_MAPPEDFILE_HPP_

#include <cstddef>
#include <expected>
#include <filesystem>
#include <system_error>
#include <type_traits>

class MappedFile
{
    public:
        MappedFile();
        MappedFile(char *data, size_t size);
        ~MappedFile();
        MappedFile(const MappedFile &)                     = delete;
        auto operator=(const MappedFile &) -> MappedFile & = delete;
        MappedFile(MappedFile &&other) noexcept;
        auto operator=(MappedFile &&other) noexcept -> MappedFile &;

        explicit operator bool() const;

        [[nodiscard]] auto getData() const -> char *;
        [[nodiscard]] auto getSize() const -> size_t;

        [[nodiscard]] static auto load(const std::filesystem::path &filePath) -> std::expected<MappedFile, std::error_code>;

    private:
        char  *data_;
        size_t size_;
};

static_assert(std::is_nothrow_move_constructible_v<MappedFile>, "MappedFile must be nothrow move-constructible");
static_assert(std::is_nothrow_move_assignable_v<MappedFile>, "MappedFile must be nothrow move-assignable");

#endif /* COMPILER_UTILS_IO_MAPPEDFILE_HPP_ */
