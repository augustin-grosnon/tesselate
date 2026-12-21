#ifndef TESSELATE_SERVER_SERVER_HPP
#define TESSELATE_SERVER_SERVER_HPP

#include "tesselate/Frontend/Frontend.hpp"
#include "tesselate/Server/Analysis.hpp"
#include "tesselate/Server/Transport.hpp"

#include <filesystem>
#include <functional>
#include <llvm/Support/JSON.h>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Server
{
public:

    explicit Server(Transport& transport);

    auto run() -> int;

private:

    struct Document
    {
        std::string uri;
        std::filesystem::path path;
        std::string text;
        std::unique_ptr<Analysis> analysis;
    };

    struct Hit
    {
        std::string uri;
        llvm::json::Value range;
        bool declaration = false;
    };

    Transport& transport_;
    std::map<std::filesystem::path, Document> documents_;
    std::vector<std::filesystem::path> roots_;
    bool advisory_ = true;
    bool snippets_ = false;
    bool shutdown_ = false;
    mutable std::vector<std::unique_ptr<Analysis>> workspace_;
    mutable std::unique_ptr<Analysis> scratch_;
    mutable bool indexed_ = false;

    using View = std::function<void(const Analysis&, const Declaration&)>;

    void handle(const llvm::json::Object& message);
    auto request(const std::string& method, const llvm::json::Object& params)
        -> std::optional<llvm::json::Value>;
    void notify(const std::string& method, const llvm::json::Object& params);

    void initialize(const llvm::json::Object& params);
    void configure(const llvm::json::Object* settings);
    void open(const std::filesystem::path& path, std::string uri, std::string text);
    void refresh(const std::filesystem::path& changed);
    void publish(const Document& document);

    [[nodiscard]] auto reader() const -> SourceReader;
    [[nodiscard]] auto document(const llvm::json::Object& params) -> const Document*;
    [[nodiscard]] auto analyze(const std::filesystem::path& path) const
        -> std::unique_ptr<Analysis>;
    [[nodiscard]] auto workspaceFiles() const -> std::vector<std::filesystem::path>;
    [[nodiscard]] auto occurrences(const Analysis& analysis, const Declaration& target) const
        -> std::vector<Hit>;
    [[nodiscard]] auto analyses() const -> std::vector<const Analysis*>;
    void views(const Analysis& analysis, const Declaration& target, const View& visit) const;
    void forget() const;
    [[nodiscard]] auto referenceCount(const Analysis& analysis, const Declaration& target) const
        -> size_t;
    [[nodiscard]] static auto item(const Analysis& analysis, const Declaration& target)
        -> llvm::json::Value;
    [[nodiscard]] auto fromItem(const llvm::json::Object& params) const
        -> std::optional<std::pair<const Analysis*, Declaration>>;
    [[nodiscard]] auto hierarchy(const std::string& method, const llvm::json::Object& params) const
        -> std::optional<llvm::json::Value>;
    [[nodiscard]] auto workspaceSymbols(const llvm::json::Object& params) const
        -> llvm::json::Value;
    [[nodiscard]] auto codeLenses(const Document& document) const -> llvm::json::Value;
    [[nodiscard]] static auto typeDefinition(const Document& document, Position at)
        -> llvm::json::Value;
    [[nodiscard]] auto implementations(const Document& document, Position at) const
        -> llvm::json::Value;
    [[nodiscard]] static auto prepareHierarchy(const Document& document, Position at, bool types)
        -> llvm::json::Value;
    [[nodiscard]] static auto inlayHints(const Document& document, const llvm::json::Object& params)
        -> llvm::json::Value;
    [[nodiscard]] static auto foldingRanges(const Document& document) -> llvm::json::Value;

    [[nodiscard]] static auto position(const llvm::json::Object& params) -> Position;
    [[nodiscard]] auto completion(const Document& document, Position at) const -> llvm::json::Value;
    [[nodiscard]] auto hover(const Document& document, Position at) const -> llvm::json::Value;
    [[nodiscard]] static auto definition(const Document& document, Position at)
        -> llvm::json::Value;
    [[nodiscard]] auto references(const Document& document, const llvm::json::Object& params) const
        -> llvm::json::Value;
    [[nodiscard]] auto rename(const Document& document, const llvm::json::Object& params) const
        -> llvm::json::Value;
    [[nodiscard]] static auto prepareRename(const Document& document, Position at)
        -> llvm::json::Value;
    [[nodiscard]] static auto highlights(const Document& document, Position at)
        -> llvm::json::Value;
    [[nodiscard]] static auto symbols(const Document& document) -> llvm::json::Value;
    [[nodiscard]] static auto signatures(const Document& document, Position at)
        -> llvm::json::Value;
    [[nodiscard]] static auto semanticTokens(const Document& document) -> llvm::json::Value;
    [[nodiscard]] static auto
    codeActions(const Document& document, const llvm::json::Object& params) -> llvm::json::Value;
};

#endif // TESSELATE_SERVER_SERVER_HPP
