#include "tesselate/Server/Analysis.hpp"

#include "tesselate/Frontend/Frontend.hpp"
#include "tesselate/Frontend/SourceMap.hpp"
#include "tesselate/Lexer/Lexer.hpp"
#include "tesselate/Lexer/Token.hpp"
#include "tesselate/Memory/Arena.hpp"
#include "tesselate/Parser/Parser.hpp"
#include "tesselate/Semantic/SemanticAnalyzer.hpp"
#include "tesselate/Semantic/SymbolTable.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace
{

using Kind = Declaration::Kind;

constexpr std::array keywords{
    std::string_view("class"),
    std::string_view("else"),
    std::string_view("fn"),
    std::string_view("if"),
    std::string_view("import"),
    std::string_view("let"),
    std::string_view("print"),
    std::string_view("pub"),
    std::string_view("read"),
    std::string_view("return"),
    std::string_view("while"),
};

constexpr std::array builtinTypes{std::string_view("float"), std::string_view("int")};

auto isComment(
    const Token* token
) -> bool
{
    return token->type == TokenType::InlineComment || token->type == TokenType::BlockComment ||
           token->type == TokenType::UnterminatedBlockComment;
}

auto isWord(
    const Token* token
) -> bool
{
    return !token->lexeme.empty() &&
           std::isalpha(static_cast<unsigned char>(token->lexeme.front())) != 0;
}

auto start(
    const Token* token
) -> Position
{
    return {.line = token->line, .column = token->column};
}

auto end(
    const Token* token
) -> Position
{
    const size_t newline = token->lexeme.rfind('\n');
    if (newline == std::string_view::npos)
    {
        return {.line = token->line, .column = token->column + token->lexeme.size()};
    }
    return {
        .line = token->line + static_cast<size_t>(std::ranges::count(token->lexeme, '\n')),
        .column = token->lexeme.size() - newline,
    };
}

auto baseType(
    std::string_view type
) -> std::string_view
{
    return type.substr(0, type.find('['));
}

auto dimensionsText(
    std::span<const int> dimensions
) -> std::string
{
    std::string text;
    for (const int dimension : dimensions)
    {
        text += dimension > 0 ? std::format("[{}]", dimension) : "[]";
    }
    return text;
}

auto parameterText(
    const ParameterEntry& parameter
) -> std::string
{
    return std::format(
        "{}: {}{}", parameter.name, parameter.type, dimensionsText(parameter.dimensions)
    );
}

auto returnText(
    std::string_view type
) -> std::string
{
    return type.empty() || type == "void" ? std::string() : std::format(" -> {}", type);
}

auto matching(
    std::span<const Token* const> code, size_t index, TokenType open, TokenType close
) -> std::optional<size_t>
{
    size_t depth = 0;
    for (size_t i = index + 1; i-- > 0;)
    {
        if (code[i]->type == close)
        {
            ++depth;
        }
        else if (code[i]->type == open && --depth == 0)
        {
            return i;
        }
    }
    return std::nullopt;
}

auto argumentCount(
    std::span<const Token* const> code, size_t open
) -> size_t
{
    if (open + 1 < code.size() && code[open + 1]->type == TokenType::ClosePar)
    {
        return 0;
    }
    size_t depth = 0;
    size_t count = 1;
    for (size_t i = open; i < code.size(); ++i)
    {
        const TokenType type = code[i]->type;
        if (type == TokenType::OpenPar || type == TokenType::OpenSqBr)
        {
            ++depth;
        }
        else if (type == TokenType::ClosePar || type == TokenType::CloseSqBr)
        {
            if (--depth == 0)
            {
                break;
            }
        }
        else if (type == TokenType::Comma && depth == 1)
        {
            ++count;
        }
        else if (type == TokenType::Semi || type == TokenType::OpenCubr)
        {
            break;
        }
    }
    return count;
}

auto distance(
    std::string_view a, std::string_view b
) -> size_t
{
    const size_t width = b.size() + 1;
    std::vector<size_t> cost((a.size() + 1) * width);
    const auto at = [&](size_t i, size_t j) -> size_t& { return cost[(i * width) + j]; };
    for (size_t i = 0; i <= a.size(); ++i)
    {
        at(i, 0) = i;
    }
    for (size_t j = 0; j <= b.size(); ++j)
    {
        at(0, j) = j;
    }
    for (size_t i = 1; i <= a.size(); ++i)
    {
        for (size_t j = 1; j <= b.size(); ++j)
        {
            const size_t change = a[i - 1] == b[j - 1] ? 0 : 1;
            at(i, j) = std::min({at(i - 1, j) + 1, at(i, j - 1) + 1, at(i - 1, j - 1) + change});
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1])
            {
                at(i, j) = std::min(at(i, j), at(i - 2, j - 2) + 1);
            }
        }
    }
    return at(a.size(), b.size());
}

auto quoted(
    std::string_view message, size_t nth
) -> std::string_view
{
    size_t from = 0;
    for (size_t i = 0;; ++i)
    {
        const size_t open = message.find('\'', from);
        const size_t close = open == std::string_view::npos ? open : message.find('\'', open + 1);
        if (close == std::string_view::npos)
        {
            return {};
        }
        if (i == nth)
        {
            return message.substr(open + 1, close - open - 1);
        }
        from = close + 1;
    }
}

auto lineText(
    const SourceFile& file, size_t line
) -> std::string_view
{
    std::string_view text = file.text;
    for (size_t current = file.firstLine; current < line; ++current)
    {
        const size_t newline = text.find('\n');
        if (newline == std::string_view::npos)
        {
            return {};
        }
        text.remove_prefix(newline + 1);
    }
    return text.substr(0, text.find('\n'));
}

auto isModuleSegment(
    std::string_view segment
) -> bool
{
    return !segment.empty() && std::isalpha(static_cast<unsigned char>(segment.front())) != 0 &&
           std::ranges::all_of(segment, [](char c) -> bool {
               return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
           });
}

auto methodsNamed(
    const ClassEntry& cls, std::string_view name
) -> std::vector<const FunctionEntry*>
{
    std::vector<const FunctionEntry*> found;
    if (const auto it = cls.methods.find(name); it != cls.methods.end() && (*it).second != nullptr)
    {
        found.push_back((*it).second);
    }
    for (const FunctionEntry* method : cls.overloadedMethods)
    {
        if (method != nullptr && method->name == name)
        {
            found.push_back(method);
        }
    }
    return found;
}

auto declarationKind(
    SymbolKind kind
) -> Kind
{
    switch (kind)
    {
    case SymbolKind::Parameter:
        return Kind::Parameter;
    case SymbolKind::Property:
        return Kind::Property;
    default:
        return Kind::Variable;
    }
}

auto pick(
    std::span<const FunctionEntry* const> candidates, size_t count
) -> const FunctionEntry*
{
    if (candidates.empty())
    {
        return nullptr;
    }
    const auto exact = std::ranges::find(candidates, count, [](const FunctionEntry* f) -> size_t {
        return f->parameters.size();
    });
    return exact != candidates.end() ? *exact : candidates.front();
}

} // namespace

auto declarationName(
    Declaration::Kind kind
) -> std::string_view
{
    switch (kind)
    {
    case Kind::Variable:
        return "variable";
    case Kind::Parameter:
        return "parameter";
    case Kind::Property:
        return "property";
    case Kind::Function:
        return "function";
    case Kind::Method:
        return "method";
    case Kind::Class:
        return "class";
    case Kind::Module:
        return "module";
    }
    return "variable";
}

Analysis::Analysis(
    const fs::path& path, const SourceReader& read
)
    : arena_(std::make_unique<Arena>())
    , frontend_(std::make_unique<Frontend>(path, *arena_, path, Frontend::Analysis::Always, read))
{
    for (const LoadedFile& loaded : frontend_->loadedFiles())
    {
        SourceFile& file = files_.emplace_back();
        std::error_code ignored;
        file.location = loaded.location;
        file.canonical = fs::weakly_canonical(fs::absolute(loaded.location), ignored);
        file.text = loaded.text;
        file.firstLine = loaded.firstLine;
        Lexer lexer(loaded.text.c_str(), *arena_, loaded.firstLine);
        for (const Token* token = lexer.nextToken(); token->type != TokenType::EndOfFile;
             token = lexer.nextToken())
        {
            file.tokens.push_back(token);
            if (!isComment(token))
            {
                file.code.push_back(token);
            }
        }
    }
    index();
}

auto Analysis::frontend() const -> const Frontend&
{
    return *frontend_;
}

auto Analysis::root() const -> const SourceFile&
{
    static const SourceFile empty;
    return files_.empty() ? empty : files_.front();
}

auto Analysis::files() const -> const std::vector<SourceFile>&
{
    return files_;
}

auto Analysis::file(
    const fs::path& canonical
) const -> const SourceFile*
{
    const auto found = std::ranges::find(files_, canonical, &SourceFile::canonical);
    return found == files_.end() ? nullptr : &*found;
}

auto Analysis::fileOf(
    size_t line
) const -> const SourceFile&
{
    return files_.at(line / linesPerFile);
}

auto Analysis::table() const -> const SymbolTable*
{
    const SemanticAnalyzer* analyzer = frontend_->analyzer();
    return analyzer == nullptr ? nullptr : &analyzer->symbolTable();
}

void Analysis::declare(
    const Declaration& declaration
)
{
    if (declaration.position.line > 0)
    {
        declarations_.try_emplace(declaration.position, declaration);
    }
}

void Analysis::index()
{
    const SymbolTable* symbols = table();
    if (symbols == nullptr)
    {
        return;
    }
    const auto callable =
        [](Kind kind, const FunctionEntry* f, const ClassEntry* owner) -> Declaration {
        return Declaration{
            .kind = kind,
            .name = f->name,
            .position = {.line = f->line, .column = f->column},
            .length = f->name.size(),
            .function = f,
            .owner = owner,
        };
    };
    for (const ClassEntry* cls : symbols->allClasses())
    {
        if (cls == nullptr)
        {
            continue;
        }
        declare({
            .kind = Kind::Class,
            .name = cls->name,
            .position = {.line = cls->line, .column = cls->column},
            .length = cls->name.size(),
            .type = cls,
        });
        for (const auto [name, property] : cls->members)
        {
            if (property != nullptr)
            {
                declare({
                    .kind = Kind::Property,
                    .name = property->name,
                    .position = {.line = property->line, .column = property->column},
                    .length = property->name.size(),
                    .symbol = property,
                    .owner = cls,
                });
            }
        }
        for (const auto [name, method] : cls->methods)
        {
            if (method != nullptr)
            {
                declare(callable(Kind::Method, method, cls));
            }
        }
        for (const FunctionEntry* method : cls->overloadedMethods)
        {
            if (method != nullptr)
            {
                declare(callable(Kind::Method, method, cls));
            }
        }
    }
    for (const FunctionEntry* function : symbols->allFunctions())
    {
        if (function != nullptr && !function->name.contains('.'))
        {
            declare(callable(Kind::Function, function, nullptr));
        }
    }
    for (const Scope* scope : symbols->allScopes())
    {
        if (scope == nullptr)
        {
            continue;
        }
        for (const auto [name, symbol] : scope->symbols)
        {
            if (symbol == nullptr)
            {
                continue;
            }
            const Kind kind = declarationKind(symbol->kind);
            declare({
                .kind = kind,
                .name = symbol->name,
                .position = {.line = symbol->line, .column = symbol->column},
                .length = symbol->name.size(),
                .symbol = symbol,
                .owner =
                    kind == Kind::Property ? symbols->lookupClass(symbol->classOwner) : nullptr,
            });
        }
    }
}

auto Analysis::declaredAt(
    Position position
) const -> std::optional<Declaration>
{
    const auto found = declarations_.find(position);
    return found == declarations_.end() ? std::nullopt : std::optional(found->second);
}

auto Analysis::tokenAt(
    const SourceFile& file, Position position
) -> std::optional<size_t>
{
    std::optional<size_t> found;
    for (const auto [index, token] : std::views::enumerate(file.code))
    {
        if (token->line == position.line && token->column <= position.column &&
            position.column <= end(token).column)
        {
            if (token->type == TokenType::Identifier)
            {
                return static_cast<size_t>(index);
            }
            found = static_cast<size_t>(index);
        }
    }
    return found;
}

auto Analysis::tokenLength(
    Position position
) const -> size_t
{
    const auto found = std::ranges::find_if(root().code, [&](const Token* token) -> bool {
        return start(token) == position;
    });
    return found == root().code.end() ? 0 : (*found)->lexeme.size();
}

auto Analysis::declarationAt(
    Position position
) const -> std::optional<Declaration>
{
    const std::optional<size_t> index = tokenAt(root(), position);
    return index ? resolve(root(), *index) : std::nullopt;
}

auto Analysis::contextClass(
    size_t line
) const -> const ClassEntry*
{
    const SymbolTable* symbols = table();
    if (symbols == nullptr)
    {
        return nullptr;
    }
    for (const Scope* scope = symbols->getScopeAtLine(line); scope != nullptr;
         scope = scope->parent)
    {
        if (scope->kind == ScopeKind::Class)
        {
            return symbols->lookupClass(scope->name);
        }
        if (scope->kind == ScopeKind::Function)
        {
            const size_t dot = scope->name.find('.');
            return dot == std::string_view::npos ? nullptr
                                                 : symbols->lookupClass(scope->name.substr(0, dot));
        }
    }
    return nullptr;
}

auto Analysis::member(
    const ClassEntry* cls, std::string_view name, bool call, size_t count
) const -> std::optional<Declaration>
{
    const SymbolTable* symbols = table();
    std::vector<const ClassEntry*> queue{cls};
    for (size_t i = 0; i < queue.size(); ++i)
    {
        const ClassEntry* current = queue[i];
        if (current == nullptr || std::ranges::contains(queue | std::views::take(i), current))
        {
            continue;
        }
        const std::vector<const FunctionEntry*> methods = methodsNamed(*current, name);
        const auto property = current->members.find(name);
        const bool hasProperty =
            property != current->members.end() && (*property).second != nullptr;
        if (!methods.empty() && (call || !hasProperty))
        {
            const FunctionEntry* method = pick(methods, count);
            return declaredAt({.line = method->line, .column = method->column});
        }
        if (hasProperty)
        {
            const SymbolEntry* entry = (*property).second;
            return declaredAt({.line = entry->line, .column = entry->column});
        }
        for (const std::string_view parent : current->inherits)
        {
            queue.push_back(symbols->lookupClass(parent));
        }
    }
    return std::nullopt;
}

auto Analysis::unqualified(
    std::string_view name, size_t line, bool call, size_t count, bool typePosition
) const -> std::optional<Declaration>
{
    const SymbolTable* symbols = table();
    if (symbols == nullptr)
    {
        return std::nullopt;
    }
    const ClassEntry* cls = symbols->lookupClass(name);
    if (typePosition && cls != nullptr)
    {
        return declaredAt({.line = cls->line, .column = cls->column});
    }
    const ClassEntry* context = contextClass(line);
    std::vector<const FunctionEntry*> functions;
    symbols->collectFunctionsByName(name, functions);
    if (call)
    {
        if (context != nullptr)
        {
            if (auto method = member(context, name, true, count);
                method && method->kind == Kind::Method)
            {
                return method;
            }
        }
        if (const FunctionEntry* function = pick(functions, count); function != nullptr)
        {
            return declaredAt({.line = function->line, .column = function->column});
        }
    }
    if (const SymbolEntry* symbol = symbols->lookupSymbol(name, line); symbol != nullptr)
    {
        return declaredAt({.line = symbol->line, .column = symbol->column});
    }
    if (cls != nullptr)
    {
        return declaredAt({.line = cls->line, .column = cls->column});
    }
    if (const FunctionEntry* function = pick(functions, count); function != nullptr)
    {
        return declaredAt({.line = function->line, .column = function->column});
    }
    return context != nullptr ? member(context, name, call, count) : std::nullopt;
}

auto Analysis::moduleAt(
    const SourceFile& file, size_t index
) const -> std::optional<Declaration>
{
    if (&file != &root())
    {
        return std::nullopt;
    }
    size_t first = index;
    while (first > 0 && (file.code[first - 1]->type == TokenType::Identifier ||
                         file.code[first - 1]->type == TokenType::Dot))
    {
        --first;
    }
    if (first == 0 || file.code[first - 1]->type != TokenType::Import)
    {
        return std::nullopt;
    }
    for (const Import& import : frontend_->rootParser().imports())
    {
        if (import.name != nullptr && start(import.name) == start(file.code[first]))
        {
            return Declaration{
                .kind = Kind::Module,
                .name = import.module,
                .position = start(import.name),
                .length = import.module.size(),
                .import = &import,
            };
        }
    }
    return std::nullopt;
}

auto Analysis::typeOf(
    const Declaration& declaration
) const -> const ClassEntry*
{
    const SymbolTable* symbols = table();
    if (declaration.symbol != nullptr)
    {
        return symbols->lookupClass(baseType(declaration.symbol->type));
    }
    if (declaration.function != nullptr)
    {
        return symbols->lookupClass(baseType(declaration.function->returnType));
    }
    return nullptr;
}

auto Analysis::receiver(
    const SourceFile& file, size_t dot
) const -> const ClassEntry*
{
    const std::span<const Token* const> code = file.code;
    std::vector<Segment> chain;
    size_t at = dot;
    while (true)
    {
        if (at == 0)
        {
            return nullptr;
        }
        size_t k = at - 1;
        while (code[k]->type == TokenType::CloseSqBr)
        {
            const std::optional<size_t> open =
                matching(code, k, TokenType::OpenSqBr, TokenType::CloseSqBr);
            if (!open || *open == 0)
            {
                return nullptr;
            }
            k = *open - 1;
        }
        bool call = false;
        if (code[k]->type == TokenType::ClosePar)
        {
            const std::optional<size_t> open =
                matching(code, k, TokenType::OpenPar, TokenType::ClosePar);
            if (!open || *open == 0)
            {
                return nullptr;
            }
            k = *open - 1;
            call = true;
        }
        if (code[k]->type != TokenType::Identifier)
        {
            return nullptr;
        }
        chain.push_back({.name = code[k]->lexeme, .index = k, .call = call});
        if (k == 0 || code[k - 1]->type != TokenType::Dot)
        {
            break;
        }
        at = k - 1;
    }
    std::ranges::reverse(chain);
    const ClassEntry* cls = nullptr;
    for (const auto [position, segment] : std::views::enumerate(chain))
    {
        const size_t count = segment.call ? argumentCount(code, segment.index + 1) : 0;
        const std::optional<Declaration> found =
            position == 0
                ? unqualified(segment.name, code[segment.index]->line, segment.call, count, false)
                : member(cls, segment.name, segment.call, count);
        cls = found ? typeOf(*found) : nullptr;
        if (cls == nullptr)
        {
            return nullptr;
        }
    }
    return cls;
}

auto Analysis::resolve(
    const SourceFile& file, size_t index
) const -> std::optional<Declaration>
{
    const Token* token = file.code[index];
    if (token->type != TokenType::Identifier || table() == nullptr)
    {
        return std::nullopt;
    }
    if (auto declared = declaredAt(start(token)))
    {
        return declared;
    }
    if (auto module = moduleAt(file, index))
    {
        return module;
    }
    const bool call =
        index + 1 < file.code.size() && file.code[index + 1]->type == TokenType::OpenPar;
    const size_t count = call ? argumentCount(file.code, index + 1) : 0;
    const TokenType previous = index > 0 ? file.code[index - 1]->type : TokenType::Unknown;
    if (previous == TokenType::Dot)
    {
        const ClassEntry* cls = receiver(file, index - 1);
        return cls == nullptr ? std::nullopt : member(cls, token->lexeme, call, count);
    }
    const bool typePosition = previous == TokenType::Colon || previous == TokenType::Arrow;
    return unqualified(token->lexeme, token->line, call, count, typePosition);
}

auto Analysis::occurrences(
    const Declaration& target
) const -> std::vector<Occurrence>
{
    std::vector<Occurrence> found;
    if (target.kind == Kind::Module)
    {
        return found;
    }
    for (const SourceFile& file : files_)
    {
        for (const auto [index, token] : std::views::enumerate(file.code))
        {
            if (token->type != TokenType::Identifier || token->lexeme != target.name)
            {
                continue;
            }
            const std::optional<Declaration> resolved = resolve(file, static_cast<size_t>(index));
            if (!resolved || resolved->kind == Kind::Module ||
                resolved->position != target.position)
            {
                continue;
            }
            const auto next = static_cast<size_t>(index) + 1;
            found.push_back({
                .file = &file,
                .token = token,
                .declaration = start(token) == target.position,
                .write = next < file.code.size() && file.code[next]->type == TokenType::Assign,
            });
        }
    }
    return found;
}

auto Analysis::signature(
    const Declaration& target
) -> std::string
{
    const auto parameters = [&]() -> std::string {
        return target.function->parameters | std::views::transform(parameterText) |
               std::views::join_with(std::string_view(", ")) | std::ranges::to<std::string>();
    };
    const auto pub = [](Visibility visibility) -> std::string_view {
        return visibility == Visibility::Public ? "pub " : "";
    };
    switch (target.kind)
    {
    case Kind::Variable:
        return std::format(
            "let {}: {}{}",
            target.name,
            target.symbol->type,
            dimensionsText(target.symbol->dimensions)
        );
    case Kind::Parameter:
        return std::format(
            "{}: {}{}", target.name, target.symbol->type, dimensionsText(target.symbol->dimensions)
        );
    case Kind::Property:
        return std::format(
            "{}{}{}: {}{}",
            pub(target.symbol->visibility),
            target.owner != nullptr ? std::format("{}.", target.owner->name) : std::string(),
            target.name,
            target.symbol->type,
            dimensionsText(target.symbol->dimensions)
        );
    case Kind::Function:
        return std::format(
            "fn {}({}){}", target.name, parameters(), returnText(target.function->returnType)
        );
    case Kind::Method:
        return std::format(
            "{}fn {}.{}({}){}",
            pub(target.function->visibility),
            target.owner != nullptr ? target.owner->name : std::string_view(),
            target.name,
            parameters(),
            returnText(target.function->returnType)
        );
    case Kind::Class:
        return target.type->inherits.empty()
                   ? std::format("class {}", target.name)
                   : std::format(
                         "class {} : {}",
                         target.name,
                         target.type->inherits | std::views::join_with(std::string_view(", ")) |
                             std::ranges::to<std::string>()
                     );
    case Kind::Module:
        return std::format("import {}", target.name);
    }
    return std::string(target.name);
}

auto Analysis::hover(
    const Declaration& target
) const -> std::string
{
    std::string text = std::format("```tesselate\n{}\n```", signature(target));
    if (target.kind == Kind::Module)
    {
        const fs::path location = frontend_->importLocation(*target.import);
        std::error_code ignored;
        if (fs::is_regular_file(location, ignored))
        {
            text += std::format(
                "\n\n`{}`",
                location.lexically_relative(root().location.parent_path()).generic_string()
            );
        }
        return text;
    }
    const SourceFile& file = fileOf(target.position.line);
    const auto first = std::ranges::find_if(file.tokens, [&](const Token* token) -> bool {
        return token->line >= target.position.line;
    });
    std::vector<std::string_view> comment;
    size_t line = target.position.line;
    for (auto it = first; it != file.tokens.begin();)
    {
        --it;
        const bool alone = it == file.tokens.begin() || (*std::prev(it))->line < (*it)->line;
        if ((*it)->type != TokenType::InlineComment || (*it)->line + 1 != line || !alone)
        {
            break;
        }
        std::string_view body = (*it)->lexeme.substr(2);
        if (body.starts_with(' '))
        {
            body.remove_prefix(1);
        }
        comment.push_back(body);
        line = (*it)->line;
    }
    if (!comment.empty())
    {
        text += "\n\n";
        text += comment | std::views::reverse | std::views::join_with('\n') |
                std::ranges::to<std::string>();
    }
    if (&file != &root())
    {
        text += std::format(
            "\n\nFrom `{}`",
            file.location.lexically_relative(root().location.parent_path()).generic_string()
        );
    }
    return text;
}

auto Analysis::members(
    const ClassEntry* cls, const ClassEntry* context
) const -> std::vector<Declaration>
{
    const SymbolTable* symbols = table();
    std::vector<Declaration> found;
    std::set<std::string_view> seen;
    std::vector<const ClassEntry*> queue{cls};
    const auto add =
        [&](const ClassEntry* owner, std::string_view name, Position position) -> void {
        const std::optional<Declaration> declaration = declaredAt(position);
        if (!declaration || !seen.insert(name).second)
        {
            return;
        }
        const Visibility visibility = declaration->symbol != nullptr
                                          ? declaration->symbol->visibility
                                          : declaration->function->visibility;
        if (visibility == Visibility::Public || owner == context)
        {
            found.push_back(*declaration);
        }
    };
    for (size_t i = 0; i < queue.size(); ++i)
    {
        const ClassEntry* current = queue[i];
        if (current == nullptr || std::ranges::contains(queue | std::views::take(i), current))
        {
            continue;
        }
        for (const auto [name, property] : current->members)
        {
            if (property != nullptr)
            {
                add(current, name, {.line = property->line, .column = property->column});
            }
        }
        for (const auto [name, method] : current->methods)
        {
            if (method != nullptr)
            {
                add(current, name, {.line = method->line, .column = method->column});
            }
        }
        for (const std::string_view parent : current->inherits)
        {
            queue.push_back(symbols->lookupClass(parent));
        }
    }
    return found;
}

auto Analysis::visibleNames(
    size_t line
) const -> std::vector<Declaration>
{
    const SymbolTable* symbols = table();
    std::vector<Declaration> found;
    if (symbols == nullptr)
    {
        return found;
    }
    std::set<std::string_view> seen;
    const auto add = [&](std::string_view name, Position position) -> void {
        if (!seen.contains(name))
        {
            if (auto declaration = declaredAt(position))
            {
                seen.insert(name);
                found.push_back(*declaration);
            }
        }
    };
    for (const Scope* scope = symbols->getScopeAtLine(line); scope != nullptr;
         scope = scope->parent)
    {
        for (const auto [name, symbol] : scope->symbols)
        {
            if (symbol != nullptr && (symbol->kind != SymbolKind::Variable || symbol->line <= line))
            {
                add(name, {.line = symbol->line, .column = symbol->column});
            }
        }
    }
    if (const ClassEntry* context = contextClass(line))
    {
        for (const Declaration& declaration : members(context, context))
        {
            add(declaration.name, declaration.position);
        }
    }
    for (const FunctionEntry* function : symbols->allFunctions())
    {
        if (function != nullptr && !function->name.contains('.'))
        {
            add(function->name, {.line = function->line, .column = function->column});
        }
    }
    for (const ClassEntry* cls : symbols->allClasses())
    {
        if (cls != nullptr)
        {
            add(cls->name, {.line = cls->line, .column = cls->column});
        }
    }
    return found;
}

auto Analysis::modules() const -> std::vector<std::string>
{
    std::vector<std::string> found;
    const fs::path directory =
        root().location.parent_path().empty() ? fs::path(".") : root().location.parent_path();
    std::error_code error;
    auto it = fs::recursive_directory_iterator(
        directory, fs::directory_options::skip_permission_denied, error
    );
    constexpr size_t maximumDepth = 6;
    constexpr size_t maximumModules = 500;
    for (; !error && it != fs::recursive_directory_iterator(); it.increment(error))
    {
        const fs::path& path = it->path();
        const std::string name = path.filename().string();
        if (it->is_directory(error))
        {
            if (name.starts_with('.') || name == "build" || name == "node_modules" ||
                std::cmp_greater_equal(it.depth(), maximumDepth))
            {
                it.disable_recursion_pending();
            }
            continue;
        }
        std::error_code ignored;
        if (path.extension() != ".tsl" ||
            fs::weakly_canonical(fs::absolute(path), ignored) == root().canonical)
        {
            continue;
        }
        std::vector<std::string> segments;
        for (const fs::path& part : path.lexically_relative(directory).replace_extension())
        {
            segments.push_back(part.string());
        }
        if (std::ranges::all_of(segments, isModuleSegment))
        {
            found.push_back(segments | std::views::join_with('.') | std::ranges::to<std::string>());
        }
        if (found.size() >= maximumModules)
        {
            break;
        }
    }
    std::ranges::sort(found);
    return found;
}

auto Analysis::complete(
    Position position
) const -> std::vector<Completion>
{
    const SourceFile& file = root();
    for (const Token* token : file.tokens)
    {
        if (isComment(token) && start(token) < position &&
            (position < end(token) ||
             (token->type == TokenType::InlineComment && token->line == position.line)))
        {
            return {};
        }
    }
    const std::span<const Token* const> code = file.code;
    size_t before = 0;
    while (before < code.size() && start(code[before]) < position)
    {
        ++before;
    }
    std::optional<Position> partial;
    if (before > 0 && isWord(code[before - 1]) && end(code[before - 1]) >= position)
    {
        partial = start(code[before - 1]);
        --before;
    }
    const std::optional<size_t> context = before > 0 ? std::optional(before - 1) : std::nullopt;
    const TokenType type = context ? code[*context]->type : TokenType::Unknown;
    const auto fromDeclaration = [](const Declaration& declaration) -> Completion {
        Completion item;
        item.label = std::string(declaration.name);
        item.detail = signature(declaration);
        item.kind = declaration.kind;
        if (declaration.function != nullptr)
        {
            for (const ParameterEntry& parameter : declaration.function->parameters)
            {
                item.parameters.push_back(parameter.name);
            }
        }
        return item;
    };
    const auto keyword = [](std::string_view word) -> Completion {
        Completion item;
        item.label = std::string(word);
        item.keyword = true;
        return item;
    };

    size_t importStart = context.value_or(0);
    while (importStart > 0 && (code[importStart]->type == TokenType::Dot ||
                               code[importStart]->type == TokenType::Identifier))
    {
        --importStart;
    }
    if (context && code[importStart]->type == TokenType::Import &&
        (type == TokenType::Import || type == TokenType::Dot))
    {
        const Position from = importStart + 1 < code.size() && importStart + 1 <= *context
                                  ? start(code[importStart + 1])
                                  : partial.value_or(position);
        std::vector<Completion> found;
        for (std::string& module : modules())
        {
            Completion item;
            item.label = std::move(module);
            item.kind = Kind::Module;
            item.replaceFrom = from;
            found.push_back(std::move(item));
        }
        return found;
    }

    std::vector<Completion> found;
    const SymbolTable* symbols = table();
    switch (type)
    {
    case TokenType::Dot:
        if (const ClassEntry* cls = context ? receiver(file, *context) : nullptr)
        {
            for (const Declaration& declaration : members(cls, contextClass(position.line)))
            {
                found.push_back(fromDeclaration(declaration));
            }
        }
        return found;
    case TokenType::Let:
    case TokenType::Fn:
    case TokenType::Class:
    case TokenType::Int:
    case TokenType::Float:
    case TokenType::Identifier:
    case TokenType::ClosePar:
    case TokenType::CloseSqBr:
    case TokenType::IntNum:
    case TokenType::FloatNum:
        return found;
    case TokenType::Pub:
        found.push_back(keyword("fn"));
        return found;
    case TokenType::Colon:
    case TokenType::Arrow:
        for (const std::string_view builtin : builtinTypes)
        {
            found.push_back(keyword(builtin));
        }
        if (symbols != nullptr)
        {
            for (const ClassEntry* cls : symbols->allClasses())
            {
                if (cls != nullptr)
                {
                    if (const auto declaration =
                            declaredAt({.line = cls->line, .column = cls->column}))
                    {
                        found.push_back(fromDeclaration(*declaration));
                    }
                }
            }
        }
        return found;
    default:
        break;
    }
    for (const Declaration& declaration : visibleNames(position.line))
    {
        found.push_back(fromDeclaration(declaration));
    }
    for (const std::string_view word : keywords)
    {
        found.push_back(keyword(word));
    }
    for (const std::string_view builtin : builtinTypes)
    {
        found.push_back(keyword(builtin));
    }
    return found;
}

auto Analysis::overloads(
    const Declaration& target
) const -> std::vector<Declaration>
{
    std::vector<const FunctionEntry*> functions;
    if (target.kind == Kind::Function)
    {
        table()->collectFunctionsByName(target.name, functions);
    }
    else if (target.kind == Kind::Method && target.owner != nullptr)
    {
        functions = methodsNamed(*target.owner, target.name);
    }
    std::vector<Declaration> found;
    for (const FunctionEntry* function : functions)
    {
        if (auto declaration = declaredAt({.line = function->line, .column = function->column}))
        {
            found.push_back(*declaration);
        }
    }
    return found;
}

auto Analysis::signatureHelp(
    Position position
) const -> std::optional<SignatureHelp>
{
    const std::span<const Token* const> code = root().code;
    size_t before = 0;
    while (before < code.size() && start(code[before]) < position)
    {
        ++before;
    }
    size_t depth = 0;
    size_t commas = 0;
    std::optional<size_t> open;
    for (size_t j = before; j-- > 0 && !open;)
    {
        switch (code[j]->type)
        {
        case TokenType::ClosePar:
        case TokenType::CloseSqBr:
            ++depth;
            break;
        case TokenType::OpenSqBr:
            if (depth == 0)
            {
                return std::nullopt;
            }
            --depth;
            break;
        case TokenType::OpenPar:
            if (depth == 0)
            {
                open = j;
            }
            else
            {
                --depth;
            }
            break;
        case TokenType::Comma:
            commas += depth == 0 ? 1 : 0;
            break;
        case TokenType::Semi:
        case TokenType::OpenCubr:
        case TokenType::CloseCubr:
            if (depth == 0)
            {
                return std::nullopt;
            }
            break;
        default:
            break;
        }
    }
    if (!open || *open == 0 || code[*open - 1]->type != TokenType::Identifier ||
        (*open >= 2 && code[*open - 2]->type == TokenType::Fn))
    {
        return std::nullopt;
    }
    const std::optional<Declaration> target = resolve(root(), *open - 1);
    if (!target || target->function == nullptr)
    {
        return std::nullopt;
    }
    SignatureHelp help;
    help.parameter = commas;
    for (const Declaration& candidate : overloads(*target))
    {
        Signature signature;
        signature.label = std::format("{}(", candidate.name);
        for (const auto [index, parameter] : std::views::enumerate(candidate.function->parameters))
        {
            if (index > 0)
            {
                signature.label += ", ";
            }
            const std::string text = parameterText(parameter);
            signature.parameters.emplace_back(
                signature.label.size(), signature.label.size() + text.size()
            );
            signature.label += text;
        }
        signature.label += ')';
        signature.label += returnText(candidate.function->returnType);
        if (candidate.position == target->position)
        {
            help.active = help.signatures.size();
        }
        help.signatures.push_back(std::move(signature));
    }
    if (help.signatures.empty())
    {
        return std::nullopt;
    }
    if (help.signatures[help.active].parameters.size() <= commas)
    {
        const auto wider =
            std::ranges::find_if(help.signatures, [&](const Signature& signature) -> bool {
                return signature.parameters.size() > commas;
            });
        if (wider != help.signatures.end())
        {
            help.active = static_cast<size_t>(std::distance(help.signatures.begin(), wider));
        }
    }
    return help;
}

auto Analysis::outline() const -> std::vector<Outline>
{
    const SymbolTable* symbols = table();
    std::vector<Outline> found;
    if (symbols == nullptr)
    {
        return found;
    }
    const auto lines = [&](std::string_view name, size_t line) -> std::pair<size_t, size_t> {
        for (const Scope* scope : symbols->allScopes())
        {
            if (scope != nullptr && scope->startLine == line && scope->name == name)
            {
                return {line, std::max(line, scope->endLine)};
            }
        }
        return {line, line};
    };
    const auto entry = [&](const Declaration& declaration, std::string_view scope) -> Outline {
        const auto [first, last] = lines(scope, declaration.position.line);
        std::string detail;
        if (declaration.symbol != nullptr)
        {
            detail = std::format(
                "{}{}", declaration.symbol->type, dimensionsText(declaration.symbol->dimensions)
            );
        }
        else if (declaration.function != nullptr)
        {
            detail = std::format(
                "({}){}",
                declaration.function->parameters | std::views::transform(parameterText) |
                    std::views::join_with(std::string_view(", ")) | std::ranges::to<std::string>(),
                returnText(declaration.function->returnType)
            );
        }
        return {
            .name = std::string(declaration.name),
            .detail = std::move(detail),
            .kind = declaration.kind,
            .firstLine = first,
            .lastLine = last,
            .position = declaration.position,
            .length = declaration.length,
            .children = {},
        };
    };
    for (const auto& [position, declaration] : declarations_)
    {
        if (isImportedLine(position.line))
        {
            break;
        }
        if (declaration.kind == Kind::Function)
        {
            found.push_back(entry(declaration, declaration.name));
        }
        if (declaration.kind != Kind::Class)
        {
            continue;
        }
        Outline cls = entry(declaration, declaration.name);
        for (const auto& [_, child] : declarations_)
        {
            if (child.owner != declaration.type ||
                (child.symbol == nullptr && child.function == nullptr))
            {
                continue;
            }
            if (child.kind == Kind::Method)
            {
                cls.children.push_back(
                    entry(child, std::format("{}.{}", declaration.name, child.name))
                );
            }
            else if (
                child.kind == Kind::Property && child.position.line >= cls.firstLine &&
                child.position.line <= cls.lastLine)
            {
                cls.children.push_back(entry(child, {}));
            }
        }
        found.push_back(std::move(cls));
    }
    return found;
}

auto Analysis::fixes(
    Position position, std::string_view message
) const -> std::vector<Fix>
{
    const SymbolTable* symbols = table();
    std::vector<Fix> found;
    if (symbols == nullptr)
    {
        return found;
    }
    std::string_view name = quoted(message, 0);
    std::vector<std::string_view> candidates;
    if (message.starts_with("Undeclared variable") || message.starts_with("Undeclared function"))
    {
        const bool call = message.starts_with("Undeclared function");
        for (const Declaration& declaration : visibleNames(position.line))
        {
            if ((declaration.function != nullptr) == call && declaration.kind != Kind::Class)
            {
                candidates.push_back(declaration.name);
            }
        }
    }
    else if (message.starts_with("Undeclared class"))
    {
        for (const ClassEntry* cls : symbols->allClasses())
        {
            if (cls != nullptr)
            {
                candidates.push_back(cls->name);
            }
        }
    }
    else if (message.contains("has no member"))
    {
        const ClassEntry* cls = symbols->lookupClass(name);
        name = quoted(message, 1);
        for (const Declaration& declaration : members(cls, contextClass(position.line)))
        {
            candidates.push_back(declaration.name);
        }
    }
    if (name.empty())
    {
        return found;
    }
    const size_t limit = std::max<size_t>(1, name.size() / 3);
    std::ranges::sort(candidates, {}, [&](std::string_view candidate) -> size_t {
        return distance(name, candidate);
    });
    for (const std::string_view candidate : candidates)
    {
        if (candidate != name && distance(name, candidate) <= limit && found.size() < 3)
        {
            found.push_back({
                .title = std::format("Change to '{}'", candidate),
                .text = std::string(candidate),
                .start = position,
                .end = {.line = position.line, .column = position.column + name.size()},
            });
        }
    }
    if (message.starts_with("Undeclared variable"))
    {
        for (const Scope* scope = symbols->getScopeAtLine(position.line); scope != nullptr;
             scope = scope->parent)
        {
            if (scope->kind != ScopeKind::Function)
            {
                continue;
            }
            const std::string_view header = lineText(root(), scope->startLine);
            if (header.contains('{'))
            {
                const std::string_view indent = header.substr(0, header.find_first_not_of(" \t"));
                const Position at{.line = scope->startLine + 1, .column = 1};
                found.push_back({
                    .title = std::format("Declare '{}' as int", name),
                    .text = std::format("{}    let {}: int;\n", indent, name),
                    .start = at,
                    .end = at,
                });
            }
            break;
        }
    }
    return found;
}
