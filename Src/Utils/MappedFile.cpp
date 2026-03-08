#include "MappedFile.hpp"
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

MappedFile::MappedFile() : data_(nullptr), size_(0) {}

MappedFile::MappedFile(char *data, size_t size) : data_(data), size_(size) {}

MappedFile::~MappedFile()
{
    if ((data_ != nullptr) && data_ != MAP_FAILED)
    {
        munmap(data_, size_ + 1);
    }
}

MappedFile::MappedFile(MappedFile &&other) noexcept : data_(other.data_), size_(other.size_)
{
    other.data_ = nullptr;
    other.size_ = 0;
}

auto MappedFile::operator=(MappedFile &&other) noexcept -> MappedFile &
{
    if (this != &other)
    {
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

MappedFile::operator bool() const { return (data_ != nullptr) && data_ != MAP_FAILED; }

auto mmapSourceFile(const std::filesystem::path &filePath) -> MappedFile
{
    int fd = open(filePath.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
    {
        return {};
    }

    struct stat st{};
    if (fstat(fd, &st) < 0)
    {
        close(fd);
        return {};
    }

    auto size = static_cast<size_t>(st.st_size);
    if (size == 0)
    {
        close(fd);
        return {};
    }

    char *addr = static_cast<char*>(mmap(nullptr, size + 1, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0));
    close(fd);

    if (addr == MAP_FAILED)
    {
        return {};
    }

    addr[size] = '\0';

    return {addr, size};
}
