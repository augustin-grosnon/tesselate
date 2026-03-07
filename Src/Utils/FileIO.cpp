#include "FileIO.hpp"
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <memory>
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

FileWriter::FileWriter()
    : fd_(-1), pos_(0)
{
}

FileWriter::FileWriter(const std::filesystem::path &path)
    : fd_(::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644)), pos_(0)
{
    if (fd_ >= 0)
    {
        buf_ = std::make_unique<char[]>(BUF_SIZE);
    }
}

void FileWriter::open(const std::filesystem::path &path)
{
    if (fd_ >= 0)
    {
        flush();
        ::close(fd_);
        fd_ = -1;
    }
    fd_ = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd_ >= 0 && !buf_)
    {
        buf_ = std::make_unique<char[]>(BUF_SIZE);
    }
}

FileWriter::~FileWriter()
{
    flush();
    if (fd_ >= 0)
    {
        close(fd_);
        fd_ = -1;
    }
}

FileWriter::operator bool() const { return fd_ >= 0; }

void FileWriter::append(const char *ptr, size_t n)
{
    if (n >= BUF_SIZE / 2)
    {
        flush();
        ::write(fd_, ptr, n);
        return;
    }

    if (pos_ + n > BUF_SIZE)
    {
        flush();
    }
    std::memcpy(buf_.get() + pos_, ptr, n);
    pos_ += n;
}

void FileWriter::append(char chr)
{
    if (pos_ >= BUF_SIZE)
    {
        flush();
    }
    buf_[pos_++] = chr;
}

void FileWriter::append(char chr1, char chr2)
{
    if (pos_ + 2 > BUF_SIZE)
    {
        flush();
    }
    buf_[pos_++] = chr1;
    buf_[pos_++] = chr2;
}

void FileWriter::appendInt(size_t value)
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
            if (pos_ >= BUF_SIZE)
            {
                flush();
            }
            buf_[pos_++] = static_cast<char>('0' + value);
            return;
        }
        if (pos_ + 2 > BUF_SIZE)
        {
            flush();
        }
        buf_[pos_++] = digits[value * 2];
        buf_[pos_++] = digits[(value * 2) + 1];
        return;
    }

    if (value < 10000)
    {
        if (value < 1000)
        {
            if (pos_ + 3 > BUF_SIZE)
            {
                flush();
            }
            buf_[pos_++] = static_cast<char>('0' + (value / 100));
            size_t rem = value % 100;
            buf_[pos_++] = digits[rem * 2];
            buf_[pos_++] = digits[(rem * 2) + 1];
            return;
        }
        if (pos_ + 4 > BUF_SIZE)
        {
            flush();
        }
        buf_[pos_++] = static_cast<char>('0' + (value / 1000));
        value %= 1000;
        buf_[pos_++] = static_cast<char>('0' + (value / 100));
        size_t rem = value % 100;
        buf_[pos_++] = digits[rem * 2];
        buf_[pos_++] = digits[(rem * 2) + 1];
        return;
    }

    if (value < 1000000)
    {
        if (value < 100000)
        {
            if (pos_ + 5 > BUF_SIZE)
            {
                flush();
            }
            buf_[pos_++] = static_cast<char>('0' + (value / 10000));
            value %= 10000;
            buf_[pos_++] = static_cast<char>('0' + (value / 1000));
            value %= 1000;
            buf_[pos_++] = static_cast<char>('0' + (value / 100));
            size_t rem = value % 100;
            buf_[pos_++] = digits[rem * 2];
            buf_[pos_++] = digits[(rem * 2) + 1];
            return;
        }
        if (pos_ + 6 > BUF_SIZE)
        {
            flush();
        }
        buf_[pos_++] = static_cast<char>('0' + (value / 100000));
        value %= 100000;
        buf_[pos_++] = static_cast<char>('0' + (value / 10000));
        value %= 10000;
        buf_[pos_++] = static_cast<char>('0' + (value / 1000));
        value %= 1000;
        buf_[pos_++] = static_cast<char>('0' + (value / 100));
        size_t rem = value % 100;
        buf_[pos_++] = digits[rem * 2];
        buf_[pos_++] = digits[(rem * 2) + 1];
        return;
    }

    char temp[20];
    int numDigits = 0;
    size_t v = value;
    do
    {
        temp[numDigits++] = static_cast<char>('0' + (v % 10));
        v /= 10;
    }
    while (v > 0);

    while (numDigits > 0)
    {
        append(temp[--numDigits]);
    }
}

void FileWriter::flush()
{
    if (pos_ > 0 && fd_ >= 0)
    {
        ::write(fd_, buf_.get(), pos_);
        pos_ = 0;
    }
}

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
