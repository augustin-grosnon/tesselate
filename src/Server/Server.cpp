#include "tesselate/Server/Server.hpp"

#include "tesselate/Frontend/Frontend.hpp"
#include "tesselate/Frontend/SourceMap.hpp"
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
#include <map>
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

auto action(
    const auto& document, const Fix& fix, const json::Value* diagnostic, bool preferred
) -> json::Value
{
    const SourceFile& file = document.analysis->root();
    json::Array edits;
    for (const Edit& edit : fix.edits)
    {
        edits.push_back(
            json::Object{
                {
                    "range",
                    json::Object{
                        {"start", lspPosition(file, edit.start)},
                        {"end", lspPosition(file, edit.end)},
                    },
                },
                {"newText", edit.text},
            }
        );
    }
    json::Object result{
        {"title", fix.title},
        {"kind", fix.refactor ? "refactor.extract" : "quickfix"},
        {"edit", json::Object{{"changes", json::Object{{document.uri, std::move(edits)}}}}},
    };
    if (diagnostic != nullptr)
    {
        result["diagnostics"] = json::Array{*diagnostic};
        result["isPreferred"] = preferred;
    }
    return result;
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
                    {"workspaceSymbolProvider", true},
                    {"typeDefinitionProvider", true},
                    {"implementationProvider", true},
                    {"typeHierarchyProvider", true},
                    {"callHierarchyProvider", true},
                    {"inlayHintProvider", true},
                    {"foldingRangeProvider", true},
                    {"codeLensProvider", json::Object{{"resolveProvider", false}}},
                    {
                        "signatureHelpProvider",
                        json::Object{{"triggerCharacters", json::Array{"(", ","}}},
                    },
                    {
                        "codeActionProvider",
                        json::Object{
                            {"codeActionKinds", json::Array{"quickfix", "refactor.extract"}},
                        },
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
    if (method == "workspace/symbol")
    {
        return workspaceSymbols(params);
    }
    if (method.starts_with("typeHierarchy/") || method.starts_with("callHierarchy/"))
    {
        return hierarchy(method, params);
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
    if (name == "typeDefinition")
    {
        return typeDefinition(*current, position(params));
    }
    if (name == "implementation")
    {
        return implementations(*current, position(params));
    }
    if (name == "prepareTypeHierarchy" || name == "prepareCallHierarchy")
    {
        return prepareHierarchy(*current, position(params), name == "prepareTypeHierarchy");
    }
    if (name == "inlayHint")
    {
        return inlayHints(*current, params);
    }
    if (name == "foldingRange")
    {
        return foldingRanges(*current);
    }
    if (name == "codeLens")
    {
        return codeLenses(*current);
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
            forget();
            refresh(path);
        }
    }
    else if (method == "workspace/didChangeWatchedFiles")
    {
        forget();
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
    forget();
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
                    {
                        "tags",
                        diagnostic.message == "Unreachable code detected" ? json::Array{1}
                                                                          : json::Array{},
                    },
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
        if (!item.documentation.empty())
        {
            entry["documentation"] =
                json::Object{{"kind", "markdown"}, {"value", item.documentation}};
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
) const -> json::Value
{
    const std::optional<Declaration> target = document.analysis->declarationAt(at);
    if (!target)
    {
        return nullptr;
    }
    std::string text = document.analysis->hover(*target);
    if (target->kind != Kind::Module)
    {
        const size_t count = referenceCount(*document.analysis, *target);
        text += std::format("\n\n{} reference{}", count, count == 1 ? "" : "s");
    }
    return json::Object{
        {"contents", json::Object{{"kind", "markdown"}, {"value", std::move(text)}}},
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

auto Server::analyses() const -> std::vector<const Analysis*>
{
    if (!indexed_)
    {
        for (const fs::path& path : workspaceFiles())
        {
            if (!documents_.contains(canonicalPath(path)))
            {
                workspace_.push_back(analyze(path));
            }
        }
        indexed_ = true;
    }
    std::vector<const Analysis*> found;
    found.reserve(documents_.size() + workspace_.size());
    for (const auto& [path, current] : documents_)
    {
        found.push_back(current.analysis.get());
    }
    for (const std::unique_ptr<Analysis>& analysis : workspace_)
    {
        found.push_back(analysis.get());
    }
    return found;
}

void Server::forget() const
{
    workspace_.clear();
    indexed_ = false;
}

void Server::views(
    const Analysis& analysis, const Declaration& target, const View& visit
) const
{
    const SourceFile& home = analysis.fileOf(target.position.line);
    const size_t local = target.position.line - home.firstLine;
    visit(analysis, target);
    for (const Analysis* other : analyses())
    {
        if (other == &analysis)
        {
            continue;
        }
        const SourceFile* file = other->file(home.canonical);
        if (file == nullptr)
        {
            continue;
        }
        if (const std::optional<Declaration> same = other->declaredAt(
                {.line = file->firstLine + local, .column = target.position.column}
            ))
        {
            visit(*other, *same);
        }
    }
}

auto Server::occurrences(
    const Analysis& analysis, const Declaration& target
) const -> std::vector<Hit>
{
    std::set<std::tuple<std::string, size_t, size_t>> seen;
    std::vector<Hit> hits;
    views(analysis, target, [&](const Analysis& other, const Declaration& same) -> void {
        for (const Occurrence& occurrence : other.occurrences(same))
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
    });
    return hits;
}

auto Server::referenceCount(
    const Analysis& analysis, const Declaration& target
) const -> size_t
{
    return static_cast<size_t>(
        std::ranges::count(occurrences(analysis, target), false, &Hit::declaration)
    );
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
    const json::Array none;
    for (const json::Value& value : diagnostics != nullptr ? *diagnostics : none)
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
            actions.push_back(action(document, fix, &value, first));
            first = false;
        }
    }
    const json::Object* range = params.getObject("range");
    const json::Object* from = range != nullptr ? range->getObject("start") : nullptr;
    const json::Object* to = range != nullptr ? range->getObject("end") : nullptr;
    if (from != nullptr && to != nullptr)
    {
        const auto point = [](const json::Object& object) -> Position {
            return {
                .line = static_cast<size_t>(object.getInteger("line").value_or(0)) + 1,
                .column = static_cast<size_t>(object.getInteger("character").value_or(0)) + 1,
            };
        };
        for (const Fix& fix : document.analysis->refactors(point(*from), point(*to)))
        {
            actions.push_back(action(document, fix, nullptr, false));
        }
    }
    return actions;
}

auto Server::item(
    const Analysis& analysis, const Declaration& target
) -> json::Value
{
    const SourceFile& file = analysis.fileOf(target.position.line);
    const auto [first, last] = analysis.extent(target);
    const size_t end = lineLength(file.text, last - file.firstLine + 1) + 1;
    return json::Object{
        {"name", std::string(target.name)},
        {"kind", symbolKind(target.kind)},
        {"detail", Analysis::signature(target)},
        {"uri", pathToUri(file.location)},
        {
            "range",
            json::Object{
                {"start", lspPosition(file, {.line = first, .column = 1})},
                {"end", lspPosition(file, {.line = last, .column = end})},
            },
        },
        {"selectionRange", lspRange(file, target.position, target.length)},
        {
            "data",
            json::Object{
                {"uri", pathToUri(file.location)},
                {"line", static_cast<int64_t>(target.position.line - file.firstLine)},
                {"character", static_cast<int64_t>(target.position.column - 1)},
            },
        },
    };
}

auto Server::fromItem(
    const json::Object& params
) const -> std::optional<std::pair<const Analysis*, Declaration>>
{
    const json::Object* item = params.getObject("item");
    const json::Object* data = item != nullptr ? item->getObject("data") : nullptr;
    if (data == nullptr)
    {
        return std::nullopt;
    }
    const fs::path path = canonicalPath(uriToPath(data->getString("uri").value_or("")));
    const Position at{
        .line = static_cast<size_t>(data->getInteger("line").value_or(0)) + 1,
        .column = static_cast<size_t>(data->getInteger("character").value_or(0)) + 1,
    };
    const Analysis* owner = nullptr;
    for (const Analysis* analysis : analyses())
    {
        if (analysis->root().canonical == path)
        {
            owner = analysis;
            break;
        }
    }
    if (owner == nullptr)
    {
        scratch_ = analyze(path);
        owner = scratch_.get();
    }
    const std::optional<Declaration> target = owner->declaredAt(at);
    if (!target)
    {
        return std::nullopt;
    }
    return std::pair{owner, *target};
}

auto Server::prepareHierarchy(
    const Document& document, Position at, bool types
) -> json::Value
{
    const Analysis& analysis = *document.analysis;
    std::optional<Declaration> target = analysis.declarationAt(at);
    if (target && types)
    {
        target = analysis.typeDeclaration(*target);
    }
    if (!target || (!types && target->function == nullptr))
    {
        return nullptr;
    }
    return json::Array{item(analysis, *target)};
}

auto Server::hierarchy(
    const std::string& method, const json::Object& params
) const -> std::optional<json::Value>
{
    const auto found = fromItem(params);
    if (!found)
    {
        return json::Array{};
    }
    const auto& [analysis, target] = *found;
    json::Array result;
    std::set<std::pair<std::string, Position>> seen;
    const auto add = [&](const Analysis& owner, const Declaration& declaration) -> bool {
        return seen
            .emplace(
                pathToUri(owner.fileOf(declaration.position.line).location), declaration.position
            )
            .second;
    };
    if (method == "typeHierarchy/supertypes")
    {
        for (const Declaration& parent : analysis->supertypes(target))
        {
            result.push_back(item(*analysis, parent));
        }
        return result;
    }
    if (method == "typeHierarchy/subtypes")
    {
        views(*analysis, target, [&](const Analysis& other, const Declaration& same) -> void {
            for (const Declaration& child : other.subtypes(same))
            {
                if (add(other, child))
                {
                    result.push_back(item(other, child));
                }
            }
        });
        return result;
    }
    if (method == "callHierarchy/outgoingCalls")
    {
        std::map<Position, std::pair<Declaration, json::Array>> callees;
        for (const auto& [callee, token] : analysis->calls(target))
        {
            auto& entry = callees.try_emplace(callee.position, callee, json::Array{}).first->second;
            entry.second.push_back(lspRange(
                analysis->fileOf(token->line),
                {.line = token->line, .column = token->column},
                token->lexeme.size()
            ));
        }
        for (auto& [position, entry] : callees)
        {
            result.push_back(
                json::Object{
                    {"to", item(*analysis, entry.first)},
                    {"fromRanges", std::move(entry.second)},
                }
            );
        }
        return result;
    }
    if (method == "callHierarchy/incomingCalls")
    {
        std::map<std::pair<std::string, Position>, std::pair<json::Value, json::Array>> callers;
        std::set<std::tuple<std::string, size_t, size_t>> calls;
        views(*analysis, target, [&](const Analysis& other, const Declaration& same) -> void {
            for (const Occurrence& occurrence : other.occurrences(same))
            {
                const std::optional<Declaration> caller = other.enclosing(occurrence.token->line);
                const std::string uri = pathToUri(occurrence.file->location);
                if (!occurrence.call || occurrence.declaration || !caller ||
                    !calls
                         .emplace(
                             uri,
                             occurrence.token->line - occurrence.file->firstLine,
                             occurrence.token->column
                         )
                         .second)
                {
                    continue;
                }
                const std::pair key{
                    pathToUri(other.fileOf(caller->position.line).location), caller->position};
                auto& entry =
                    callers.try_emplace(key, item(other, *caller), json::Array{}).first->second;
                entry.second.push_back(lspRange(
                    *occurrence.file,
                    {.line = occurrence.token->line, .column = occurrence.token->column},
                    occurrence.token->lexeme.size()
                ));
            }
        });
        for (auto& [key, entry] : callers)
        {
            result.push_back(
                json::Object{
                    {"from", std::move(entry.first)},
                    {"fromRanges", std::move(entry.second)},
                }
            );
        }
        return result;
    }
    return std::nullopt;
}

auto Server::workspaceSymbols(
    const json::Object& params
) const -> json::Value
{
    std::string query = params.getString("query").value_or("").lower();
    const auto matches = [&](std::string_view name) -> bool {
        size_t at = 0;
        for (const char c : name)
        {
            if (at < query.size() && std::tolower(static_cast<unsigned char>(c)) == query[at])
            {
                ++at;
            }
        }
        return at == query.size();
    };
    json::Array found;
    std::set<std::pair<std::string, Position>> seen;
    constexpr size_t maximumSymbols = 500;
    for (const Analysis* analysis : analyses())
    {
        for (const auto& [position, declaration] : analysis->declarations())
        {
            if (isImportedLine(position.line) || declaration.kind == Kind::Variable ||
                declaration.kind == Kind::Parameter || !matches(declaration.name) ||
                found.size() >= maximumSymbols)
            {
                continue;
            }
            const SourceFile& file = analysis->root();
            if (!seen.emplace(pathToUri(file.location), position).second)
            {
                continue;
            }
            json::Object symbol{
                {"name", std::string(declaration.name)},
                {"kind", symbolKind(declaration.kind)},
                {"location", location(*analysis, declaration)},
            };
            if (declaration.owner != nullptr)
            {
                symbol["containerName"] = std::string(declaration.owner->name);
            }
            found.push_back(std::move(symbol));
        }
    }
    return found;
}

auto Server::codeLenses(
    const Document& document
) const -> json::Value
{
    const Analysis& analysis = *document.analysis;
    const SourceFile& file = analysis.root();
    json::Array lenses;
    const auto add = [&](this const auto& self, const Outline& entry) -> void {
        const std::optional<Declaration> target = analysis.declaredAt(entry.position);
        if (target && (target->kind != Kind::Function || target->name != "main"))
        {
            json::Array locations;
            for (Hit& hit : occurrences(analysis, *target))
            {
                if (!hit.declaration)
                {
                    locations.push_back(
                        json::Object{{"uri", hit.uri}, {"range", std::move(hit.range)}}
                    );
                }
            }
            const size_t count = locations.size();
            lenses.push_back(
                json::Object{
                    {"range", lspRange(file, entry.position, entry.length)},
                    {
                        "command",
                        json::Object{
                            {"title", std::format("{} reference{}", count, count == 1 ? "" : "s")},
                            {"command", "tesselate.showReferences"},
                            {
                                "arguments",
                                json::Array{
                                    document.uri,
                                    lspPosition(file, entry.position),
                                    std::move(locations),
                                },
                            },
                        },
                    },
                }
            );
        }
        for (const Outline& child : entry.children)
        {
            self(child);
        }
    };
    for (const Outline& entry : analysis.outline())
    {
        add(entry);
    }
    return lenses;
}

auto Server::typeDefinition(
    const Document& document, Position at
) -> json::Value
{
    const Analysis& analysis = *document.analysis;
    const std::optional<Declaration> target = analysis.declarationAt(at);
    const std::optional<Declaration> type =
        target ? analysis.typeDeclaration(*target) : std::nullopt;
    return type ? location(analysis, *type) : json::Value(nullptr);
}

auto Server::implementations(
    const Document& document, Position at
) const -> json::Value
{
    const std::optional<Declaration> target = document.analysis->declarationAt(at);
    json::Array found;
    if (!target)
    {
        return found;
    }
    std::set<std::pair<std::string, Position>> seen;
    views(*document.analysis, *target, [&](const Analysis& other, const Declaration& same) -> void {
        for (const Declaration& implementation : other.implementations(same))
        {
            json::Value place = location(other, implementation);
            const std::string uri = pathToUri(other.fileOf(implementation.position.line).location);
            const SourceFile& file = other.fileOf(implementation.position.line);
            if (seen.emplace(
                        uri,
                        Position{
                            .line = implementation.position.line - file.firstLine,
                            .column = implementation.position.column,
                        }
                )
                    .second)
            {
                found.push_back(std::move(place));
            }
        }
    });
    return found;
}

auto Server::inlayHints(
    const Document& document, const json::Object& params
) -> json::Value
{
    const json::Object* range = params.getObject("range");
    const json::Object* from = range != nullptr ? range->getObject("start") : nullptr;
    const json::Object* to = range != nullptr ? range->getObject("end") : nullptr;
    const auto line = [](const json::Object* object, int64_t fallback) -> size_t {
        return static_cast<size_t>(
                   object != nullptr ? object->getInteger("line").value_or(fallback) : fallback
               ) +
               1;
    };
    const SourceFile& file = document.analysis->root();
    json::Array found;
    for (const Hint& hint : document.analysis->hints(line(from, 0), line(to, INT32_MAX)))
    {
        found.push_back(
            json::Object{
                {"position", lspPosition(file, hint.position)},
                {"label", hint.label},
                {"kind", 2},
                {"paddingRight", true},
            }
        );
    }
    return found;
}

auto Server::foldingRanges(
    const Document& document
) -> json::Value
{
    json::Array found;
    for (const Fold& fold : document.analysis->folds())
    {
        const size_t last = fold.kind.empty() ? fold.last - 1 : fold.last;
        if (last <= fold.first)
        {
            continue;
        }
        json::Object range{
            {"startLine", static_cast<int64_t>(fold.first - 1)},
            {"endLine", static_cast<int64_t>(last - 1)},
        };
        if (!fold.kind.empty())
        {
            range["kind"] = std::string(fold.kind);
        }
        found.push_back(std::move(range));
    }
    return found;
}
