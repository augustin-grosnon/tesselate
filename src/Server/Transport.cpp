#include "tesselate/Server/Transport.hpp"

#include <cctype>
#include <charconv>
#include <cstddef>
#include <filesystem>
#include <format>
#include <ios>
#include <istream>
#include <llvm/Support/Error.h>
#include <llvm/Support/JSON.h>
#include <llvm/Support/raw_ostream.h>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

Transport::Transport(
    std::istream& input, std::ostream& output
)
    : input_(input)
    , output_(output)
{
}

auto Transport::read() -> std::optional<llvm::json::Value>
{
    while (true)
    {
        std::optional<size_t> length;
        std::string header;
        while (std::getline(input_, header))
        {
            if (header.ends_with('\r'))
            {
                header.pop_back();
            }
            if (header.empty())
            {
                break;
            }
            constexpr std::string_view key = "Content-Length:";
            if (header.starts_with(key))
            {
                std::string_view value = std::string_view(header).substr(key.size());
                while (value.starts_with(' '))
                {
                    value.remove_prefix(1);
                }
                size_t parsed = 0;
                if (std::from_chars(value.data(), value.data() + value.size(), parsed).ec ==
                    std::errc{})
                {
                    length = parsed;
                }
            }
        }
        if (!input_)
        {
            return std::nullopt;
        }
        if (!length)
        {
            continue;
        }
        std::string body(*length, '\0');
        input_.read(body.data(), static_cast<std::streamsize>(body.size()));
        if (!input_)
        {
            return std::nullopt;
        }
        llvm::Expected<llvm::json::Value> parsed = llvm::json::parse(body);
        if (parsed)
        {
            return std::move(*parsed);
        }
        llvm::consumeError(parsed.takeError());
    }
}

void Transport::write(
    const llvm::json::Value& message
)
{
    std::string body;
    llvm::raw_string_ostream stream(body);
    stream << message;
    output_ << std::format("Content-Length: {}\r\n\r\n", body.size()) << body << std::flush;
}

auto uriToPath(
    std::string_view uri
) -> fs::path
{
    constexpr std::string_view scheme = "file://";
    if (uri.starts_with(scheme))
    {
        uri.remove_prefix(scheme.size());
    }
    std::string decoded;
    for (size_t i = 0; i < uri.size(); ++i)
    {
        unsigned value = 0;
        if (uri[i] == '%' && i + 2 < uri.size() &&
            std::from_chars(uri.data() + i + 1, uri.data() + i + 3, value, 16).ec == std::errc{})
        {
            decoded += static_cast<char>(value);
            i += 2;
            continue;
        }
        decoded += uri[i];
    }
    return fs::path(decoded).lexically_normal();
}

auto pathToUri(
    const fs::path& path
) -> std::string
{
    std::string uri = "file://";
    for (const char c : fs::absolute(path).lexically_normal().generic_string())
    {
        const auto byte = static_cast<unsigned char>(c);
        if (std::isalnum(byte) != 0 || std::string_view("-._~/").contains(c))
        {
            uri += c;
            continue;
        }
        uri += std::format("%{:02X}", byte);
    }
    return uri;
}
