#include "tesselate/Utils/IO/MappedFile.hpp"

#include <cassert>
#include <cerrno>
#include <cstring>
#include <expected>
#include <fcntl.h>
#include <filesystem>
#include <sys/mman.h>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>

MappedFile::MappedFile()
    : data_(nullptr)
    , size_(0)
{
}

MappedFile::MappedFile(
    char* data, size_t size
)
    : data_(data)
    , size_(size)
{
}

MappedFile::~MappedFile()
{
    assert(
        ((data_ != nullptr) || size_ == 0) &&
        "MappedFile must not track a non-zero size without mapped data"
    );
    if ((data_ != nullptr) && data_ != MAP_FAILED)
    {
        munmap(data_, size_ + 1);
    }
}

MappedFile::MappedFile(
    MappedFile&& other
) noexcept
    : data_(other.data_)
    , size_(other.size_)
{
    other.data_ = nullptr;
    other.size_ = 0;
}

auto MappedFile::operator=(
    MappedFile&& other
) noexcept -> MappedFile&
{
    if (this != &other)
    {
        assert(
            ((other.data_ != nullptr) || other.size_ == 0) &&
            "MappedFile move source must not track a non-zero size without mapped data"
        );
        if ((data_ != nullptr) && data_ != MAP_FAILED)
        {
            munmap(data_, size_ + 1);
        }
        data_ = other.data_;
        size_ = other.size_;
        other.data_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

MappedFile::operator bool() const
{
    return (data_ != nullptr) && data_ != MAP_FAILED;
}

auto MappedFile::getData() const -> char*
{
    return data_;
}

auto MappedFile::getSize() const -> size_t
{
    return size_;
}

auto MappedFile::load(
    const std::filesystem::path& filePath
) -> std::expected<MappedFile, std::error_code>
{
    const int fd = open(filePath.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
    {
        return std::unexpected(std::error_code(errno, std::generic_category()));
    }

    struct stat st{};
    if (fstat(fd, &st) < 0)
    {
        close(fd);
        return std::unexpected(std::error_code(errno, std::generic_category()));
    }

    assert(st.st_size >= 0 && "MappedFile requires fstat to report a non-negative file size");
    auto size = static_cast<size_t>(st.st_size);
    if (size == 0)
    {
        close(fd);
        return std::unexpected(std::make_error_code(std::errc::invalid_argument));
    }

    char* addr =
        static_cast<char*>(mmap(nullptr, size + 1, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0));
    close(fd);

    if (addr == MAP_FAILED)
    {
        return std::unexpected(std::error_code(errno, std::generic_category()));
    }

    addr[size] = '\0';

    return MappedFile{addr, size};
}
