#ifndef TESSELATE_SERVER_TRANSPORT_HPP
#define TESSELATE_SERVER_TRANSPORT_HPP

#include <filesystem>
#include <iosfwd>
#include <llvm/Support/JSON.h>
#include <optional>
#include <string>
#include <string_view>

class Transport
{
public:

    Transport(std::istream& input, std::ostream& output);

    [[nodiscard]] auto read() -> std::optional<llvm::json::Value>;
    void write(const llvm::json::Value& message);

private:

    std::istream& input_;
    std::ostream& output_;
};

[[nodiscard]] auto uriToPath(std::string_view uri) -> std::filesystem::path;
[[nodiscard]] auto pathToUri(const std::filesystem::path& path) -> std::string;

#endif // TESSELATE_SERVER_TRANSPORT_HPP
