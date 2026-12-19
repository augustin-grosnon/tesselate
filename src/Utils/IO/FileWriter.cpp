#include "Utils/IO/FileWriter.hpp"

#include <array>
#include <cassert>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <memory>
#include <string_view>
#include <unistd.h>

FileWriter::FileWriter()
    : fd_(-1)
    , pos_(0)
{
}

FileWriter::FileWriter(
    const std::filesystem::path& path
)
    : fd_(::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644))
    , pos_(0)
{
    if (fd_ >= 0)
    {
        buf_ = std::make_unique<char[]>(BUF_SIZE);
    }
}

void FileWriter::open(
    const std::filesystem::path& path
)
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
    assert(
        (fd_ < 0 || buf_ != nullptr) && "FileWriter must allocate its buffer when opening succeeds"
    );
}

auto FileWriter::operator<<(
    std::string_view sv
) -> FileWriter&
{
    append(sv);
    return *this;
}

auto FileWriter::operator<<(
    char c
) -> FileWriter&
{
    append(c);
    return *this;
}

auto FileWriter::operator<<(
    size_t n
) -> FileWriter&
{
    appendInt(n);
    return *this;
}

auto FileWriter::operator<<(
    int n
) -> FileWriter&
{
    assert(
        n >= 0 && "FileWriter integer output only supports non-negative values"
    ); // * should pass unsigned int then, or remove this method
    appendInt(static_cast<size_t>(n));
    return *this;
}

auto FileWriter::operator<<(
    const char* s
) -> FileWriter&
{
    assert(s != nullptr && "FileWriter string output requires a non-null C string");
    append(std::string_view{s});
    return *this;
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

FileWriter::operator bool() const
{
    return fd_ >= 0;
}

void FileWriter::append(
    const char* ptr, size_t n
)
{
    assert(
        (ptr != nullptr || n == 0) &&
        "FileWriter append requires non-null data unless the length is zero"
    );
    assert(fd_ >= 0 && "FileWriter append requires an open file descriptor");
    assert(buf_ != nullptr && "FileWriter append requires an allocated buffer");
    assert(pos_ <= BUF_SIZE && "FileWriter buffer position must stay within the buffer bounds");

    if (n == 0)
    {
        return;
    } // ! that's necessary because we sometimes pass empty strings, but that should supposedly not
      // happen

    if (n >= BUF_SIZE / 2) [[unlikely]]
    {
        flush();
        ::write(fd_, ptr, n);
        return;
    }

    if (pos_ + n > BUF_SIZE) [[unlikely]]
    {
        flush();
    }
    std::memcpy(buf_.get() + pos_, ptr, n);
    pos_ += n;
}

void FileWriter::append(
    std::string_view sv
)
{
    append(sv.data(), sv.size());
}

void FileWriter::append(
    char chr
)
{
    assert(fd_ >= 0 && "FileWriter append requires an open file descriptor");
    assert(buf_ != nullptr && "FileWriter append requires an allocated buffer");
    assert(pos_ <= BUF_SIZE && "FileWriter buffer position must stay within the buffer bounds");
    if (pos_ >= BUF_SIZE) [[unlikely]]
    {
        flush();
    }
    buf_[pos_++] = chr;
}

void FileWriter::append(
    char chr1, char chr2
)
{
    assert(fd_ >= 0 && "FileWriter append requires an open file descriptor");
    assert(buf_ != nullptr && "FileWriter append requires an allocated buffer");
    assert(pos_ <= BUF_SIZE && "FileWriter buffer position must stay within the buffer bounds");
    if (pos_ + 2 > BUF_SIZE)
    {
        flush();
    }
    buf_[pos_++] = chr1;
    buf_[pos_++] = chr2;
}

void FileWriter::appendInt(
    size_t value
)
{
    static constexpr std::array<char, 200> digits{
        '0', '0', '0', '1', '0', '2', '0', '3', '0', '4', '0', '5', '0', '6', '0', '7', '0',
        '8', '0', '9', '1', '0', '1', '1', '1', '2', '1', '3', '1', '4', '1', '5', '1', '6',
        '1', '7', '1', '8', '1', '9', '2', '0', '2', '1', '2', '2', '2', '3', '2', '4', '2',
        '5', '2', '6', '2', '7', '2', '8', '2', '9', '3', '0', '3', '1', '3', '2', '3', '3',
        '3', '4', '3', '5', '3', '6', '3', '7', '3', '8', '3', '9', '4', '0', '4', '1', '4',
        '2', '4', '3', '4', '4', '4', '5', '4', '6', '4', '7', '4', '8', '4', '9', '5', '0',
        '5', '1', '5', '2', '5', '3', '5', '4', '5', '5', '5', '6', '5', '7', '5', '8', '5',
        '9', '6', '0', '6', '1', '6', '2', '6', '3', '6', '4', '6', '5', '6', '6', '6', '7',
        '6', '8', '6', '9', '7', '0', '7', '1', '7', '2', '7', '3', '7', '4', '7', '5', '7',
        '6', '7', '7', '7', '8', '7', '9', '8', '0', '8', '1', '8', '2', '8', '3', '8', '4',
        '8', '5', '8', '6', '8', '7', '8', '8', '8', '9', '9', '0', '9', '1', '9', '2', '9',
        '3', '9', '4', '9', '5', '9', '6', '9', '7', '9', '8', '9', '9'};

    assert(fd_ >= 0 && "FileWriter appendInt requires an open file descriptor");
    assert(buf_ != nullptr && "FileWriter appendInt requires an allocated buffer");
    assert(pos_ <= BUF_SIZE && "FileWriter buffer position must stay within the buffer bounds");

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
            const size_t rem = value % 100;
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
        const size_t rem = value % 100;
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
            const size_t rem = value % 100;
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
        const size_t rem = value % 100;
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
    } while (v > 0);

    while (numDigits > 0)
    {
        append(temp[--numDigits]);
    }
}

void FileWriter::flush()
{
    assert(pos_ <= BUF_SIZE && "FileWriter buffer position must stay within the buffer bounds");
    assert(
        (pos_ == 0 || buf_ != nullptr) &&
        "FileWriter must have a buffer before flushing buffered data"
    );
    if (pos_ > 0 && fd_ >= 0)
    {
        ::write(fd_, buf_.get(), pos_);
        pos_ = 0;
    }
}
