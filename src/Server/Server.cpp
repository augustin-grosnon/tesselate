#include "tesselate/Server/Server.hpp"

#include "tesselate/Frontend/Frontend.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Server/Analysis.hpp"
#include "tesselate/Server/Transport.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <llvm/ADT/StringRef.h>
#include <llvm/Support/JSON.h>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
namespace json = llvm::json;

namespace
{

using Kind = Declaration::Kind;

struct RequestError : std::runtime_error
{
    int code;

    RequestError(
        int errorCode, const std::string& message
    )
        : std::runtime_error(message)
        , code(errorCode)
    {
    }
};

constexpr int invalidParams = -32602;
constexpr int methodNotFound = -32601;
constexpr int internalError = -32603;

enum class TokenKind : uint8_t
{
    Namespace,
    Class,
    Function,
    Method,
    Parameter,
    Variable,
    Property,
    Keyword,
    Comment,
    Number,
    Operator,
    Type,
};

auto tokenKind(
    Kind kind
) -> TokenKind
{
    switch (kind)
    {
    case Kind::Module:
        return TokenKind::Namespace;
    case Kind::Class:
        return TokenKind::Class;
    case Kind::Function:
        return TokenKind::Function;
    case Kind::Method:
        return TokenKind::Method;
    case Kind::Parameter:
        return TokenKind::Parameter;
    case Kind::Variable:
        return TokenKind::Variable;
    case Kind::Property:
        return TokenKind::Property;
    }
    return TokenKind::Variable;
}

auto tokenKind(
    TokenType type
) -> std::optional<TokenKind>
{
    switch (type)
    {
    case TokenType::IntNum:
    case TokenType::FloatNum:
        return TokenKind::Number;
    case TokenType::InlineComment:
    case TokenType::BlockComment:
    case TokenType::UnterminatedBlockComment:
        return TokenKind::Comment;
    case TokenType::Int:
    case TokenType::Float:
        return TokenKind::Type;
    case TokenType::If:
    case TokenType::Else:
    case TokenType::While:
    case TokenType::Class:
    case TokenType::Pub:
    case TokenType::Fn:
    case TokenType::Let:
    case TokenType::Read:
    case TokenType::Print:
    case TokenType::Return:
    case TokenType::Import:
        return TokenKind::Keyword;
    case TokenType::Eq:
    case TokenType::NotEq:
    case TokenType::Lt:
    case TokenType::Gt:
    case TokenType::Leq:
    case TokenType::Geq:
    case TokenType::Plus:
    case TokenType::Minus:
    case TokenType::Mult:
    case TokenType::Div:
    case TokenType::Assign:
    case TokenType::AndAnd:
    case TokenType::OrOr:
    case TokenType::Bang:
    case TokenType::Arrow:
        return TokenKind::Operator;
    default:
        return std::nullopt;
    }
}

auto completionKind(
    const Completion& item
) -> int
{
    if (item.keyword)
    {
        return 14;
    }
    switch (item.kind)
    {
    case Kind::Variable:
    case Kind::Parameter:
        return 6;
    case Kind::Property:
        return 5;
    case Kind::Function:
        return 3;
    case Kind::Method:
        return 2;
    case Kind::Class:
        return 7;
    case Kind::Module:
        return 9;
    }
    return 1;
}

auto completionRank(
    const Completion& item
) -> char
{
    if (item.keyword)
    {
        return '4';
    }
    switch (item.kind)
    {
    case Kind::Variable:
    case Kind::Parameter:
        return '0';
    case Kind::Property:
        return '1';
    case Kind::Function:
    case Kind::Method:
        return '2';
    default:
        return '3';
    }
}

auto symbolKind(
    Kind kind
) -> int
{
    switch (kind)
    {
    case Kind::Class:
        return 5;
    case Kind::Method:
        return 6;
    case Kind::Property:
        return 8;
    case Kind::Function:
        return 12;
    default:
        return 13;
    }
}

auto highlightKind(
    const Occurrence& occurrence
) -> int
{
    if (occurrence.declaration)
    {
        return 1;
    }
    return occurrence.write ? 3 : 2;
}

auto lspPosition(
    const SourceFile& file, Position position
) -> json::Value
{
    return json::Object{
        {"line", static_cast<int64_t>(position.line - file.firstLine)},
        {"character", static_cast<int64_t>(position.column - 1)},
    };
}

auto lspRange(
    const SourceFile& file, Position start, size_t length
) -> json::Value
{
    return json::Object{
        {"start", lspPosition(file, start)},
        {"end", lspPosition(file, {.line = start.line, .column = start.column + length})},
    };
}

auto location(
    const Analysis& analysis, const Declaration& target
) -> json::Value
{
    const SourceFile& file = analysis.fileOf(target.position.line);
    return json::Object{
        {"uri", pathToUri(file.location)},
        {"range", lspRange(file, target.position, target.length)},
    };
}

auto readDisk(
    const fs::path& path
) -> std::optional<std::string>
{
    std::ifstream stream(path);
    if (!stream)
    {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

auto canonicalPath(
    const fs::path& path
) -> fs::path
{
    std::error_code ignored;
    return fs::weakly_canonical(fs::absolute(path), ignored);
}

auto isIdentifier(
    std::string_view name
) -> bool
{
    constexpr std::array reserved{
        "class",
        "else",
        "float",
        "fn",
        "if",
        "import",
        "int",
        "let",
        "print",
        "pub",
        "read",
        "return",
        "while",
    };
    return !name.empty() && std::isalpha(static_cast<unsigned char>(name.front())) != 0 &&
           std::ranges::all_of(
               name,
               [](char c) -> bool {
                   return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
               }
           ) &&
           !std::ranges::contains(reserved, name);
}

auto lineLength(
    std::string_view text, size_t line
) -> size_t
{
    for (size_t current = 1; current < line; ++current)
    {
        const size_t newline = text.find('\n');
        if (newline == std::string_view::npos)
        {
            return 0;
        }
        text.remove_prefix(newline + 1);
    }
    return text.substr(0, text.find('\n')).size();
}

} // namespace

Server::Server(
    Transport& transport
)
    : transport_(transport)
{
}

auto Server::run() -> int
{
    while (std::optional<json::Value> message = transport_.read())
    {
        const json::Object* object = message->getAsObject();
        if (object == nullptr)
        {
            continue;
        }
        if (object->getString("method") == "exit")
        {
            return shutdown_ ? 0 : 1;
        }
        handle(*object);
    }
    return shutdown_ ? 0 : 1;
}

void Server::handle(
    const json::Object& message
)
{
    const std::string method = message.getString("method").value_or("").str();
    static const json::Object none;
    const json::Object* params = message.getObject("params");
    const json::Value* id = message.get("id");
    if (id == nullptr)
    {
        try
        {
            notify(method, params != nullptr ? *params : none);
        }
        catch (const std::exception&)
        {
            return;
        }
        return;
    }
    json::Object response{{"jsonrpc", "2.0"}, {"id", *id}};
    try
    {
        std::optional<json::Value> result = request(method, params != nullptr ? *params : none);
        if (!result)
        {
            throw RequestError(methodNotFound, std::format("Unknown method '{}'", method));
        }
        response["result"] = std::move(*result);
    }
    catch (const RequestError& error)
    {
        response["error"] = json::Object{{"code", error.code}, {"message", error.what()}};
    }
    catch (const std::exception& error)
    {
        response["error"] = json::Object{{"code", internalError}, {"message", error.what()}};
    }
    transport_.write(std::move(response));
}

auto Server::request(
    const std::string& method, const json::Object& params
) -> std::optional<json::Value>
{
    if (method == "initialize")
    {
        initialize(params);
        return json::Object{
            {"serverInfo", json::Object{{"name", "tesselate-lsp"}}},
            {
                "capabilities",
                json::Object{
                    {
                        "textDocumentSync",
                        json::Object{{"openClose", true}, {"change", 1}, {"save", true}},
                    },
                    {"completionProvider", json::Object{{"triggerCharacters", json::Array{"."}}}},
                    {"hoverProvider", true},
                    {"definitionProvider", true},
                    {"referencesProvider", true},
                    {"renameProvider", json::Object{{"prepareProvider", true}}},
                    {"documentHighlightProvider", true},
                    {"documentSymbolProvider", true},
                    {
                        "signatureHelpProvider",
                        json::Object{{"triggerCharacters", json::Array{"(", ","}}},
                    },
                    {
                        "codeActionProvider",
                        json::Object{{"codeActionKinds", json::Array{"quickfix"}}},
                    },
                    {
                        "semanticTokensProvider",
                        json::Object{
                            {"full", true},
                            {
                                "legend",
                                json::Object{
                                    {
                                        "tokenTypes",
                                        json::Array{
                                            "namespace",
                                            "class",
                                            "function",
                                            "method",
                                            "parameter",
                                            "variable",
                                            "property",
                                            "keyword",
                                            "comment",
                                            "number",
                                            "operator",
                                            "type",
                                        },
                                    },
                                    {"tokenModifiers", json::Array{"declaration"}},
                                },
                            },
                        },
                    },
                },
            },
        };
    }
    if (method == "shutdown")
    {
        shutdown_ = true;
        return nullptr;
    }
    const Document* current = document(params);
    if (!method.starts_with("textDocument/"))
    {
        return std::nullopt;
    }
    if (current == nullptr || current->analysis->files().empty())
    {
        return nullptr;
    }
    const std::string_view name =
        std::string_view(method).substr(std::string_view("textDocument/").size());
    if (name == "completion")
    {
        return completion(*current, position(params));
    }
    if (name == "hover")
    {
        return hover(*current, position(params));
    }
    if (name == "definition")
    {
        return definition(*current, position(params));
    }
    if (name == "references")
    {
        return references(*current, params);
    }
    if (name == "rename")
    {
        return rename(*current, params);
    }
    if (name == "prepareRename")
    {
        return prepareRename(*current, position(params));
    }
    if (name == "documentHighlight")
    {
        return highlights(*current, position(params));
    }
    if (name == "documentSymbol")
    {
        return symbols(*current);
    }
    if (name == "signatureHelp")
    {
        return signatures(*current, position(params));
    }
    if (name == "semanticTokens/full")
    {
        return semanticTokens(*current);
    }
    if (name == "codeAction")
    {
        return codeActions(*current, params);
    }
    return std::nullopt;
}

void Server::notify(
    const std::string& method, const json::Object& params
)
{
    const json::Object* text = params.getObject("textDocument");
    const auto uri = [&]() -> std::string {
        return text != nullptr ? text->getString("uri").value_or("").str() : std::string();
    };
    if (method == "textDocument/didOpen" && text != nullptr)
    {
        open(uriToPath(uri()), uri(), text->getString("text").value_or("").str());
    }
    else if (method == "textDocument/didChange" && text != nullptr)
    {
        const json::Array* changes = params.getArray("contentChanges");
        if (changes != nullptr && !changes->empty())
        {
            const json::Object* last = changes->back().getAsObject();
            if (last != nullptr)
            {
                open(uriToPath(uri()), uri(), last->getString("text").value_or("").str());
            }
        }
    }
    else if (method == "textDocument/didClose" && text != nullptr)
    {
        const fs::path path = canonicalPath(uriToPath(uri()));
        if (const auto found = documents_.find(path); found != documents_.end())
        {
            transport_.write(
                json::Object{
                    {"jsonrpc", "2.0"},
                    {"method", "textDocument/publishDiagnostics"},
                    {
                        "params",
                        json::Object{{"uri", found->second.uri}, {"diagnostics", json::Array{}}},
                    },
                }
            );
            documents_.erase(found);
            refresh(path);
        }
    }
    else if (method == "workspace/didChangeWatchedFiles")
    {
        for (auto& [path, current] : documents_)
        {
            current.analysis = analyze(current.path);
            publish(current);
        }
    }
    else if (method == "workspace/didChangeConfiguration")
    {
        const json::Object* settings = params.getObject("settings");
        configure(settings != nullptr ? settings->getObject("tesselate") : nullptr);
        for (const auto& [path, current] : documents_)
        {
            publish(current);
        }
    }
}

void Server::initialize(
    const json::Object& params
)
{
    if (const json::Array* folders = params.getArray("workspaceFolders"))
    {
        for (const json::Value& folder : *folders)
        {
            if (const json::Object* object = folder.getAsObject())
            {
                roots_.push_back(uriToPath(object->getString("uri").value_or("")));
            }
        }
    }
    if (roots_.empty())
    {
        if (const std::optional<llvm::StringRef> root = params.getString("rootUri"))
        {
            roots_.push_back(uriToPath(*root));
        }
    }
    configure(params.getObject("initializationOptions"));
    const json::Object* capabilities = params.getObject("capabilities");
    const json::Object* textDocument =
        capabilities != nullptr ? capabilities->getObject("textDocument") : nullptr;
    const json::Object* completion =
        textDocument != nullptr ? textDocument->getObject("completion") : nullptr;
    const json::Object* item =
        completion != nullptr ? completion->getObject("completionItem") : nullptr;
    snippets_ = item != nullptr && item->getBoolean("snippetSupport").value_or(false);
}

void Server::configure(
    const json::Object* settings
)
{
    if (settings != nullptr)
    {
        advisory_ = settings->getBoolean("includeAdvisoryDiagnostics").value_or(advisory_);
    }
}

auto Server::reader() const -> SourceReader
{
    return [this](const fs::path& path) -> std::optional<std::string> {
        if (const auto found = documents_.find(canonicalPath(path)); found != documents_.end())
        {
            return found->second.text;
        }
        return readDisk(path);
    };
}

auto Server::analyze(
    const fs::path& path
) const -> std::unique_ptr<Analysis>
{
    return std::make_unique<Analysis>(path, reader());
}

void Server::open(
    const fs::path& path, std::string uri, std::string text
)
{
    const fs::path key = canonicalPath(path);
    Document& current = documents_[key];
    current.uri = std::move(uri);
    current.path = path;
    current.text = std::move(text);
    current.analysis = analyze(path);
    publish(current);
    refresh(key);
}

void Server::refresh(
    const fs::path& changed
)
{
    for (auto& [path, current] : documents_)
    {
        if (path != changed && current.analysis->file(changed) != nullptr)
        {
            current.analysis = analyze(current.path);
            publish(current);
        }
    }
}

void Server::publish(
    const Document& document
)
{
    const Analysis& analysis = *document.analysis;
    json::Array diagnostics;
    if (analysis.frontend().opened())
    {
        const std::vector<Diagnostic> found = analysis.frontend().diagnostics(
            {.warnings = true, .advisory = advisory_, .failedImports = true}
        );
        for (const Diagnostic& diagnostic : found)
        {
            const Position start{
                .line = std::max<size_t>(diagnostic.line, 1),
                .column = std::max<size_t>(diagnostic.column, 1),
            };
            size_t length = diagnostic.length;
            if (length == 0)
            {
                length = std::max<size_t>(analysis.tokenLength(start), 1);
            }
            diagnostics.push_back(
                json::Object{
                    {"range", lspRange(analysis.root(), start, length)},
                    {"severity", diagnostic.error ? 1 : 2},
                    {"source", "tesselate"},
                    {"message", diagnostic.message},
                }
            );
        }
    }
    transport_.write(
        json::Object{
            {"jsonrpc", "2.0"},
            {"method", "textDocument/publishDiagnostics"},
            {
                "params",
                json::Object{{"uri", document.uri}, {"diagnostics", std::move(diagnostics)}},
            },
        }
    );
}

auto Server::document(
    const json::Object& params
) -> const Document*
{
    const json::Object* text = params.getObject("textDocument");
    if (text == nullptr)
    {
        return nullptr;
    }
    const std::optional<llvm::StringRef> uri = text->getString("uri");
    if (!uri)
    {
        return nullptr;
    }
    const auto found = documents_.find(canonicalPath(uriToPath(*uri)));
    return found == documents_.end() ? nullptr : &found->second;
}

auto Server::position(
    const json::Object& params
) -> Position
{
    const json::Object* at = params.getObject("position");
    if (at == nullptr)
    {
        throw RequestError(invalidParams, "Missing position");
    }
    return {
        .line = static_cast<size_t>(at->getInteger("line").value_or(0)) + 1,
        .column = static_cast<size_t>(at->getInteger("character").value_or(0)) + 1,
    };
}

auto Server::completion(
    const Document& document, Position at
) const -> json::Value
{
    json::Array items;
    for (const Completion& item : document.analysis->complete(at))
    {
        json::Object entry{
            {"label", item.label},
            {"kind", completionKind(item)},
            {"sortText", std::format("{}{}", completionRank(item), item.label)},
        };
        if (!item.detail.empty())
        {
            entry["detail"] = item.detail;
        }
        if (item.kind == Kind::Function || item.kind == Kind::Method)
        {
            if (snippets_)
            {
                std::string snippet = item.label + "(";
                for (const auto [index, parameter] : std::views::enumerate(item.parameters))
                {
                    snippet +=
                        std::format("{}${{{}:{}}}", index > 0 ? ", " : "", index + 1, parameter);
                }
                entry["insertText"] = snippet + ")$0";
                entry["insertTextFormat"] = 2;
            }
            else
            {
                entry["insertText"] = item.label;
            }
        }
        if (const std::optional<Position> from = item.replaceFrom)
        {
            const SourceFile& file = document.analysis->root();
            json::Object range{{"start", lspPosition(file, *from)}, {"end", lspPosition(file, at)}};
            entry["textEdit"] = json::Object{{"range", std::move(range)}, {"newText", item.label}};
        }
        items.push_back(std::move(entry));
    }
    return json::Object{{"isIncomplete", false}, {"items", std::move(items)}};
}

auto Server::hover(
    const Document& document, Position at
) -> json::Value
{
    const std::optional<Declaration> target = document.analysis->declarationAt(at);
    if (!target)
    {
        return nullptr;
    }
    return json::Object{
        {
            "contents",
            json::Object{{"kind", "markdown"}, {"value", document.analysis->hover(*target)}},
        },
    };
}

auto Server::definition(
    const Document& document, Position at
) -> json::Value
{
    const Analysis& analysis = *document.analysis;
    const std::optional<Declaration> target = analysis.declarationAt(at);
    if (!target)
    {
        return nullptr;
    }
    if (target->kind != Kind::Module)
    {
        return location(analysis, *target);
    }
    const fs::path module = analysis.frontend().importLocation(*target->import);
    std::error_code ignored;
    if (!fs::is_regular_file(module, ignored))
    {
        return nullptr;
    }
    const json::Value start = json::Object{{"line", 0}, {"character", 0}};
    return json::Object{
        {"uri", pathToUri(module)},
        {"range", json::Object{{"start", start}, {"end", start}}},
    };
}

auto Server::workspaceFiles() const -> std::vector<fs::path>
{
    std::vector<fs::path> found;
    constexpr size_t maximumFiles = 2000;
    for (const fs::path& root : roots_)
    {
        std::error_code error;
        auto it = fs::recursive_directory_iterator(
            root, fs::directory_options::skip_permission_denied, error
        );
        for (; !error && it != fs::recursive_directory_iterator() && found.size() < maximumFiles;
             it.increment(error))
        {
            const std::string name = it->path().filename().string();
            if (it->is_directory(error))
            {
                if (name.starts_with('.') || name == "build" || name == "node_modules")
                {
                    it.disable_recursion_pending();
                }
                continue;
            }
            if (it->path().extension() == ".tsl")
            {
                found.push_back(it->path());
            }
        }
    }
    return found;
}

auto Server::occurrences(
    const Analysis& analysis, const Declaration& target
) const -> std::vector<Hit>
{
    const SourceFile& home = analysis.fileOf(target.position.line);
    const size_t local = target.position.line - home.firstLine;
    std::set<std::tuple<std::string, size_t, size_t>> seen;
    std::vector<Hit> hits;
    const auto collect = [&](const Analysis& other) -> void {
        const SourceFile* file = other.file(home.canonical);
        if (file == nullptr)
        {
            return;
        }
        const std::optional<Declaration> same =
            other.declaredAt({.line = file->firstLine + local, .column = target.position.column});
        if (!same)
        {
            return;
        }
        for (const Occurrence& occurrence : other.occurrences(*same))
        {
            const std::string uri = pathToUri(occurrence.file->location);
            const size_t line = occurrence.token->line - occurrence.file->firstLine;
            if (seen.emplace(uri, line, occurrence.token->column).second)
            {
                hits.push_back({
                    .uri = uri,
                    .range = lspRange(
                        *occurrence.file,
                        {.line = occurrence.token->line, .column = occurrence.token->column},
                        occurrence.token->lexeme.size()
                    ),
                    .declaration = occurrence.declaration,
                });
            }
        }
    };
    collect(analysis);
    for (const auto& [path, current] : documents_)
    {
        if (current.analysis.get() != &analysis)
        {
            collect(*current.analysis);
        }
    }
    for (const fs::path& path : workspaceFiles())
    {
        if (documents_.contains(canonicalPath(path)))
        {
            continue;
        }
        const std::optional<std::string> text = readDisk(path);
        if (text && text->contains(target.name))
        {
            collect(*analyze(path));
        }
    }
    return hits;
}

auto Server::references(
    const Document& document, const json::Object& params
) const -> json::Value
{
    const std::optional<Declaration> target = document.analysis->declarationAt(position(params));
    if (!target)
    {
        return nullptr;
    }
    const json::Object* context = params.getObject("context");
    const bool declaration =
        context != nullptr && context->getBoolean("includeDeclaration").value_or(false);
    json::Array found;
    for (Hit& hit : occurrences(*document.analysis, *target))
    {
        if (declaration || !hit.declaration)
        {
            found.push_back(json::Object{{"uri", hit.uri}, {"range", std::move(hit.range)}});
        }
    }
    return found;
}

auto Server::prepareRename(
    const Document& document, Position at
) -> json::Value
{
    const std::optional<Declaration> target = document.analysis->declarationAt(at);
    if (!target || target->kind == Kind::Module)
    {
        return nullptr;
    }
    const SourceFile& file = document.analysis->root();
    for (const Token* token : file.code)
    {
        if (token->line == at.line && token->column <= at.column &&
            at.column <= token->column + token->lexeme.size() &&
            token->type == TokenType::Identifier)
        {
            return json::Object{
                {
                    "range",
                    lspRange(
                        file, {.line = token->line, .column = token->column}, token->lexeme.size()
                    ),
                },
                {"placeholder", std::string(token->lexeme)},
            };
        }
    }
    return nullptr;
}

auto Server::rename(
    const Document& document, const json::Object& params
) const -> json::Value
{
    const std::string name = params.getString("newName").value_or("").str();
    if (!isIdentifier(name))
    {
        throw RequestError(invalidParams, std::format("'{}' is not a valid name", name));
    }
    const std::optional<Declaration> target = document.analysis->declarationAt(position(params));
    if (!target || target->kind == Kind::Module)
    {
        throw RequestError(invalidParams, "This element cannot be renamed");
    }
    json::Object changes;
    for (Hit& hit : occurrences(*document.analysis, *target))
    {
        json::Value* edits = changes.get(hit.uri);
        if (edits == nullptr)
        {
            changes[hit.uri] = json::Array{};
            edits = changes.get(hit.uri);
        }
        edits->getAsArray()->push_back(
            json::Object{{"range", std::move(hit.range)}, {"newText", name}}
        );
    }
    return json::Object{{"changes", std::move(changes)}};
}

auto Server::highlights(
    const Document& document, Position at
) -> json::Value
{
    const Analysis& analysis = *document.analysis;
    const std::optional<Declaration> target = analysis.declarationAt(at);
    json::Array found;
    if (!target)
    {
        return found;
    }
    for (const Occurrence& occurrence : analysis.occurrences(*target))
    {
        if (occurrence.file != &analysis.root())
        {
            continue;
        }
        found.push_back(
            json::Object{
                {
                    "range",
                    lspRange(
                        analysis.root(),
                        {.line = occurrence.token->line, .column = occurrence.token->column},
                        occurrence.token->lexeme.size()
                    ),
                },
                {"kind", highlightKind(occurrence)},
            }
        );
    }
    return found;
}

auto Server::symbols(
    const Document& document
) -> json::Value
{
    const SourceFile& file = document.analysis->root();
    const auto convert = [&](this const auto& self, const Outline& entry) -> json::Value {
        json::Array children;
        for (const Outline& child : entry.children)
        {
            children.push_back(self(child));
        }
        json::Object symbol{
            {"name", entry.name},
            {"kind", symbolKind(entry.kind)},
            {
                "range",
                json::Object{
                    {"start", lspPosition(file, {.line = entry.firstLine, .column = 1})},
                    {
                        "end",
                        lspPosition(
                            file,
                            {
                                .line = entry.lastLine,
                                .column = lineLength(file.text, entry.lastLine) + 1,
                            }
                        ),
                    },
                },
            },
            {"selectionRange", lspRange(file, entry.position, entry.length)},
            {"children", std::move(children)},
        };
        if (!entry.detail.empty())
        {
            symbol["detail"] = entry.detail;
        }
        return symbol;
    };
    json::Array found;
    for (const Outline& entry : document.analysis->outline())
    {
        found.push_back(convert(entry));
    }
    return found;
}

auto Server::signatures(
    const Document& document, Position at
) -> json::Value
{
    const std::optional<SignatureHelp> help = document.analysis->signatureHelp(at);
    if (!help)
    {
        return nullptr;
    }
    json::Array signatures;
    for (const Signature& signature : help->signatures)
    {
        json::Array parameters;
        for (const auto [from, to] : signature.parameters)
        {
            parameters.push_back(
                json::Object{
                    {"label", json::Array{static_cast<int64_t>(from), static_cast<int64_t>(to)}},
                }
            );
        }
        signatures.push_back(
            json::Object{{"label", signature.label}, {"parameters", std::move(parameters)}}
        );
    }
    return json::Object{
        {"signatures", std::move(signatures)},
        {"activeSignature", static_cast<int64_t>(help->active)},
        {"activeParameter", static_cast<int64_t>(help->parameter)},
    };
}

auto Server::semanticTokens(
    const Document& document
) -> json::Value
{
    const Analysis& analysis = *document.analysis;
    const SourceFile& file = analysis.root();
    json::Array data;
    size_t previousLine = 0;
    size_t previousColumn = 0;
    const auto push =
        [&](size_t line, size_t column, size_t length, TokenKind kind, bool declared) -> void {
        data.push_back(static_cast<int64_t>(line - previousLine));
        data.push_back(
            static_cast<int64_t>(line == previousLine ? column - previousColumn : column)
        );
        data.push_back(static_cast<int64_t>(length));
        data.push_back(static_cast<int64_t>(kind));
        data.push_back(declared ? 1 : 0);
        previousLine = line;
        previousColumn = column;
    };
    size_t index = 0;
    for (const Token* token : file.tokens)
    {
        const bool code = index < file.code.size() && file.code[index] == token;
        if (code)
        {
            ++index;
        }
        const size_t line = token->line - file.firstLine;
        const size_t column = token->column - 1;
        if (token->type == TokenType::Identifier)
        {
            if (const std::optional<Declaration> target = analysis.resolve(file, index - 1))
            {
                const bool declared = target->kind != Kind::Module &&
                                      target->position.line == token->line &&
                                      target->position.column == token->column;
                push(line, column, token->lexeme.size(), tokenKind(target->kind), declared);
            }
            continue;
        }
        const std::optional<TokenKind> kind = tokenKind(token->type);
        if (!kind)
        {
            continue;
        }
        if (*kind != TokenKind::Comment || !token->lexeme.contains('\n'))
        {
            push(line, column, token->lexeme.size(), *kind, false);
            continue;
        }
        size_t offset = 0;
        for (const auto part : std::views::split(token->lexeme, '\n'))
        {
            const auto length = static_cast<size_t>(std::ranges::distance(part));
            if (length > 0)
            {
                push(line + offset, offset == 0 ? column : 0, length, *kind, false);
            }
            ++offset;
        }
    }
    return json::Object{{"data", std::move(data)}};
}

auto Server::codeActions(
    const Document& document, const json::Object& params
) -> json::Value
{
    json::Array actions;
    const json::Object* context = params.getObject("context");
    const json::Array* diagnostics =
        context != nullptr ? context->getArray("diagnostics") : nullptr;
    if (diagnostics == nullptr)
    {
        return actions;
    }
    const SourceFile& file = document.analysis->root();
    for (const json::Value& value : *diagnostics)
    {
        const json::Object* diagnostic = value.getAsObject();
        const json::Object* range =
            diagnostic != nullptr ? diagnostic->getObject("range") : nullptr;
        const json::Object* start = range != nullptr ? range->getObject("start") : nullptr;
        if (start == nullptr)
        {
            continue;
        }
        const Position at{
            .line = static_cast<size_t>(start->getInteger("line").value_or(0)) + 1,
            .column = static_cast<size_t>(start->getInteger("character").value_or(0)) + 1,
        };
        const std::string message = diagnostic->getString("message").value_or("").str();
        bool first = true;
        for (const Fix& fix : document.analysis->fixes(at, message))
        {
            json::Object edit{
                {
                    "range",
                    json::Object{
                        {"start", lspPosition(file, fix.start)},
                        {"end", lspPosition(file, fix.end)},
                    },
                },
                {"newText", fix.text},
            };
            actions.push_back(
                json::Object{
                    {"title", fix.title},
                    {"kind", "quickfix"},
                    {"diagnostics", json::Array{value}},
                    {"isPreferred", first},
                    {
                        "edit",
                        json::Object{
                            {"changes", json::Object{{document.uri, json::Array{std::move(edit)}}}},
                        },
                    },
                }
            );
            first = false;
        }
    }
    return actions;
}
