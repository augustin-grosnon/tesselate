#include "Codegen/CodeGenerator.hpp"
#include "AST/ASTFilters.hpp"
#include "AST/ASTNode.hpp"
#include "Codegen/BuiltinEmitter.hpp"
#include "Codegen/CodeGenVisitor.hpp"
#include "Codegen/CodegenError.hpp"
#include "Codegen/CodegenExprText.hpp"
#include "Semantic/SymbolTable.hpp"
#include "Utils/IO/FileWriter.hpp"
#include "Utils/Str/Str.hpp"
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

auto CodeGenerator::splitOperands(std::string_view sv) -> std::vector<std::string>
{
    std::vector<std::string> out;
    const auto rawParts = utils::str::splitBy(sv, ',');
    out.reserve(rawParts.size());

    for (const auto part : rawParts)
    {
        out.emplace_back(utils::str::trim(part));
    }

    if (out.size() == 1 && out[0].empty())
    {
        out.clear();
    }

    return out;
}

auto CodeGenerator::firstConcreteSourceLine(ASTNode &node) -> size_t
{
    if (node.getLine() > 0)
    {
        return node.getLine();
    }

    std::vector<ASTNode *> stack;
    stack.push_back(&node);

    while (!stack.empty())
    {
        ASTNode *current = stack.back();
        stack.pop_back();
        if (current == nullptr)
        {
            continue;
        }

        if (current->getLine() > 0)
        {
            return current->getLine();
        }

        const auto &children = current->getChildren();
        for (auto it = children.rbegin(); it != children.rend(); ++it)
        {
            stack.push_back(*it);
        }
    }

    return 0;
}

auto CodeGenerator::normalizeMoonTextLine(std::string_view raw) -> std::string
{
    auto minPad = [](size_t width, size_t used) -> size_t
    {
        return (used < width) ? (width - used) : 1U;
    };

    std::string trimmed = std::string(utils::str::trim(raw));
    if (trimmed.empty())
    {
        return "";
    }

    if (trimmed[0] == '%')
    {
        return trimmed;
    }

    const bool hasLeadingSpace = !raw.empty() && std::isspace(static_cast<unsigned char>(raw.front())) != 0;
    std::string_view cursor = trimmed;

    std::string label;
    if (!hasLeadingSpace)
    {
        const size_t firstSpace = cursor.find_first_of(" \t");
        if (firstSpace == std::string_view::npos)
        {
            return std::string(cursor);
        }

        label = std::string(cursor.substr(0, firstSpace));
        cursor = cursor.substr(firstSpace + 1);
        while (!cursor.empty() && std::isspace(static_cast<unsigned char>(cursor.front())) != 0)
        {
            cursor.remove_prefix(1);
        }
    }

    if (cursor.empty())
    {
        return label;
    }

    const size_t opEnd = cursor.find_first_of(" \t");
    const std::string opcode = (opEnd == std::string_view::npos) ? std::string(cursor) : std::string(cursor.substr(0, opEnd));
    std::string operandsRaw;
    if (opEnd != std::string_view::npos)
    {
        operandsRaw = std::string(utils::str::trim(cursor.substr(opEnd + 1)));
    }

    const std::vector<std::string> operands = CodeGenerator::splitOperands(operandsRaw);

    std::vector<std::string> renderedOperands;
    renderedOperands.reserve(operands.size());
    for (size_t i = 0; i < operands.size(); ++i)
    {
        std::string current = operands[i];
        if (i + 1 < operands.size())
        {
            current += ',';
        }
        renderedOperands.push_back(std::move(current));
    }

    std::string out;
    if (!label.empty())
    {
        out += label;
        out.append(minPad(14U, label.size()), ' ');
    }
    else if (hasLeadingSpace)
    {
        out.append(10U, ' ');
    }

    out += opcode;
    if (!renderedOperands.empty())
    {
        out.append(minPad(8U, opcode.size()), ' ');
        out += renderedOperands[0];

        if (renderedOperands.size() > 1)
        {
            out.append(minPad(18U, renderedOperands[0].size()), ' ');
            out += renderedOperands[1];

            for (size_t i = 2; i < renderedOperands.size(); ++i)
            {
                out.append(minPad(18U, renderedOperands[i - 1].size()), ' ');
                out += renderedOperands[i];
            }
        }
    }

    return out;
}

auto CodeGenerator::normalizeMoonDataLine(std::string_view raw) -> std::string
{
    auto minPad = [](size_t width, size_t used) -> size_t
    {
        return (used < width) ? (width - used) : 1U;
    };

    std::string trimmed = std::string(utils::str::trim(raw));
    if (trimmed.empty())
    {
        return "";
    }

    if (trimmed == "align")
    {
        return "align";
    }

    const size_t firstSpace = trimmed.find_first_of(" \t");
    if (firstSpace == std::string::npos)
    {
        return trimmed;
    }

    std::string label = trimmed.substr(0, firstSpace);
    std::string_view rest = std::string_view(trimmed).substr(firstSpace + 1);
    while (!rest.empty() && std::isspace(static_cast<unsigned char>(rest.front())) != 0)
    {
        rest.remove_prefix(1);
    }

    if (rest.empty())
    {
        return label;
    }

    const size_t directiveEnd = rest.find_first_of(" \t");
    const std::string directive = (directiveEnd == std::string_view::npos) ? std::string(rest) : std::string(rest.substr(0, directiveEnd));
    const std::string operand = (directiveEnd == std::string_view::npos)   ? "" : std::string(utils::str::trim(rest.substr(directiveEnd + 1)));

    std::string out = label;
    out.append(minPad(24U, label.size()), ' ');
    out += directive;

    if (!operand.empty())
    {
        out.append(minPad(8U, directive.size()), ' ');
        out += operand;
    }

    return out;
}

auto CodeGenerator::dataDirectiveOf(std::string_view line) -> std::string
{
    const std::string trimmed = std::string(utils::str::trim(line));
    const size_t firstSpace = trimmed.find_first_of(" \t");
    if (firstSpace == std::string::npos)
    {
        return "";
    }

    std::string_view rest = std::string_view(trimmed).substr(firstSpace + 1);
    while (!rest.empty() && std::isspace(static_cast<unsigned char>(rest.front())) != 0)
    {
        rest.remove_prefix(1);
    }

    const size_t secondSpace = rest.find_first_of(" \t");
    if (secondSpace == std::string_view::npos)
    {
        return std::string(rest);
    }

    return std::string(rest.substr(0, secondSpace));
}

auto CodeGenerator::isSimpleExprNode(ASTNode &node) -> bool
{
    return node.getType() == ASTNodeType::Id ||
           node.getType() == ASTNodeType::IntLit ||
           node.getType() == ASTNodeType::FloatLit;
}

CodeGenerator::CodeGenerator(ASTNode *root, const SymbolTable &symbolTable, bool emitMoonComments,
                             const std::unordered_map<size_t, std::string> &sourceComments)
    : root_(root)
    , symbolTable_(symbolTable)
    , emitMoonComments_(emitMoonComments)
    , sourceComments_(sourceComments)
{
}

auto CodeGenerator::writeToFile(const std::filesystem::path &path) -> bool
{
    if (root_ == nullptr)
    {
        return false;
    }

    text_.clear();
    data_.clear();
    dataLabels_.clear();
    functionStack_.clear();
    classIds_.clear();
    memberOffsetCache_.clear();
    tempCounter_ = 0;
    labelCounter_ = 0;
    pendingDataWordAlign_ = false;
    lastEmittedSourceCommentLine_ = 0;
    builtinEmitter_.reset();

    generateProgram();

    if (!estimateMoonLoadBytes().has_value())
    {
        errorCollector_.add(CodegenErrorKind::SegmentationMemoryExceeded,
                            "generated Moon output exceeds the simulator's 4000-word memory limit");
    }

    FileWriter out(path);
    if (!out)
    {
        return false;
    }

    for (const auto &line : text_)
    {
        out << line << '\n';
    }

    out << '\n';

    for (const auto &line : data_)
    {
        out << line << '\n';
    }

    return true;
}

auto CodeGenerator::estimateMoonLoadBytes() const -> std::optional<size_t>
{
    constexpr auto moonMemoryBytes = static_cast<const size_t>(4000U * 4U);

    auto trimView = [](std::string_view sv) -> std::string_view
    {
        return utils::str::trim(sv);
    };

    auto parseSize = [&](std::string_view sv) -> std::optional<size_t>
    {
        const std::string trimmed = std::string(trimView(sv));
        if (trimmed.empty())
        {
            return std::nullopt;
        }

        char *end = nullptr;
        const uint64_t value = std::strtoull(trimmed.c_str(), &end, 10);
        if (end == trimmed.c_str() || *end != '\0')
        {
            return std::nullopt;
        }

        return static_cast<size_t>(value);
    };

    auto countDbBytes = [&](std::string_view operandText) -> std::optional<size_t>
    {
        size_t total = 0;
        for (const std::string &operand : splitOperands(operandText))
        {
            if (operand.empty())
            {
                continue;
            }

            if (operand.size() >= 2 && operand.front() == '"' && operand.back() == '"')
            {
                total += operand.size() - 2;
            }
            else
            {
                total += 1;
            }
        }
        return total;
    };

    auto isTextOpcode = [](std::string_view token) -> bool
    {
        static const std::unordered_set<std::string_view> opcodes{
            "entry", "align", "org", "dw", "db", "res",
            "lw", "lb", "sw", "sb", "add", "sub",
            "mul", "div", "mod", "and", "or", "not",
            "ceq", "cne", "clt", "cle", "cgt", "cge",
            "addi", "subi", "muli", "divi", "modi", "andi",
            "ori", "ceqi", "cnei", "clti", "clei", "cgti",
            "cgei", "sl", "sr", "gtc", "ptc", "bz",
            "bnz", "j", "jr", "jl", "jlr", "nop", "hlt"
        };
        return opcodes.contains(token);
    };

    auto isNoArgTextOpcode = [](std::string_view token) -> bool
    {
        return token == "entry" || token == "align" || token == "org" || token == "dw" || token == "db" || token == "res";
    };

    auto applyDirective = [&](std::string_view directive, std::string_view operandText, size_t &/*addr*/) -> std::optional<size_t>
    {
        if (directive == "entry" || directive == "align")
        {
            return 0U;
        }

        if (directive == "org")
        {
            return parseSize(operandText);
        }

        if (directive == "dw")
        {
            return splitOperands(operandText).size() * 4U;
        }

        if (directive == "db")
        {
            return countDbBytes(operandText);
        }

        if (directive == "res")
        {
            return parseSize(operandText);
        }

        return 4U;
    };

    auto advance = [&](size_t &addr, size_t delta) -> bool
    {
        if (delta > moonMemoryBytes - addr)
        {
            return false;
        }
        addr += delta;
        return true;
    };

    auto processLine = [&](std::string_view rawLine, bool isDataLine, size_t &addr) -> bool
    {
        std::string_view line = trimView(rawLine);
        if (line.empty() || line.front() == '%')
        {
            return true;
        }

        if (!isDataLine)
        {
            const size_t firstSpace = line.find_first_of(" \t");
            if (firstSpace == std::string_view::npos)
            {
                if (line == "nop" || line == "hlt")
                {
                    return advance(addr, 4U);
                }
                return true;
            }

            const std::string_view firstToken = line.substr(0, firstSpace);
            if (isTextOpcode(firstToken))
            {
                if (isNoArgTextOpcode(firstToken))
                {
                    return true;
                }

                return advance(addr, 4U);
            }

            std::string_view rest = trimView(line.substr(firstSpace + 1));
            if (rest.empty())
            {
                return true;
            }

            const size_t opEnd = rest.find_first_of(" \t");
            const std::string_view opcode = (opEnd == std::string_view::npos) ? rest : rest.substr(0, opEnd);
            const std::string_view operandText = (opEnd == std::string_view::npos) ? std::string_view{} : trimView(rest.substr(opEnd + 1));
            if (!isTextOpcode(opcode))
            {
                return true;
            }

            const auto delta = applyDirective(opcode, operandText, addr);
            if (!delta.has_value())
            {
                return false;
            }

            if (*delta == 0)
            {
                return true;
            }

            return advance(addr, *delta);
        }

        const std::string directive = dataDirectiveOf(line);
        if (directive.empty() || directive == "align")
        {
            return true;
        }

        const size_t firstSpace = line.find_first_of(" \t");
        if (firstSpace == std::string_view::npos)
        {
            return true;
        }

        std::string_view rest = trimView(line.substr(firstSpace + 1));
        const size_t directiveEnd = rest.find_first_of(" \t");
        const std::string_view operandText = (directiveEnd == std::string_view::npos) ? std::string_view{} : trimView(rest.substr(directiveEnd + 1));
        const auto delta = applyDirective(directive, operandText, addr);
        if (!delta.has_value())
        {
            return false;
        }
        if (*delta == 0)
        {
            return true;
        }
        return advance(addr, *delta);
    };

    size_t addr = 0;
    for (const std::string &line : text_)
    {
        if (!processLine(line, false, addr))
        {
            return std::nullopt;
        }
    }

    for (const std::string &line : data_)
    {
        if (!processLine(line, true, addr))
        {
            return std::nullopt;
        }
    }

    return addr;
}

void CodeGenerator::emitText(const std::string &line)
{
    text_.push_back(normalizeMoonTextLine(line));
}

void CodeGenerator::emitIntentComment(std::string_view intent)
{
    if (!emitMoonComments_ || intent.empty())
    {
        return;
    }

    text_.emplace_back("");
    text_.push_back(std::format("%  {}", intent));
}

void CodeGenerator::emitSourceComment(size_t line)
{
    if (!emitMoonComments_ || line == 0 || sourceComments_.empty())
    {
        return;
    }

    if (line <= lastEmittedSourceCommentLine_)
    {
        return;
    }

    bool emittedAny = false;
    for (size_t commentLine = lastEmittedSourceCommentLine_ + 1; commentLine <= line; ++commentLine)
    {
        const auto it = sourceComments_.find(commentLine);
        if (it == sourceComments_.end() || it->second.empty())
        {
            continue;
        }

        if (!emittedAny)
        {
            text_.emplace_back("");
            emittedAny = true;
        }

        const std::string &rawComment = it->second;
        constexpr size_t firstPrefixBudget = 88;
        constexpr size_t continuedPrefixBudget = 90;
        size_t start = 0;
        bool emittedLineForComment = false;
        while (start <= rawComment.size())
        {
            size_t end = rawComment.find('\n', start);
            if (end == std::string::npos)
            {
                end = rawComment.size();
            }

            std::string_view lineView(rawComment.data() + start, end - start);
            lineView = utils::str::trim(lineView);
            if (!lineView.empty())
            {
                std::string remaining(lineView);
                bool firstSegmentForThisSourceLine = true;
                while (!remaining.empty())
                {
                    const size_t budget = firstSegmentForThisSourceLine
                                              ? firstPrefixBudget
                                              : continuedPrefixBudget;

                    size_t cut = remaining.size();
                    if (cut > budget)
                    {
                        cut = budget;
                        const size_t lastSpace = remaining.rfind(' ', cut);
                        if (lastSpace != std::string::npos && lastSpace > 0)
                        {
                            cut = lastSpace;
                        }
                    }

                    const std::string segment = std::string(utils::str::trim(std::string_view(remaining).substr(0, cut)));
                    if (!segment.empty())
                    {
                        if (!emittedLineForComment)
                        {
                            text_.push_back(std::format("%  SOURCE[L{}]: {}", commentLine, segment));
                            emittedLineForComment = true;
                        }
                        else
                        {
                            text_.push_back(std::format("%            {}", segment));
                        }
                        firstSegmentForThisSourceLine = false;
                    }

                    if (cut >= remaining.size())
                    {
                        remaining.clear();
                    }
                    else
                    {
                        remaining.erase(0, cut);
                        while (!remaining.empty() && remaining.front() == ' ')
                        {
                            remaining.erase(remaining.begin());
                        }
                    }
                }
            }

            if (end == rawComment.size())
            {
                break;
            }
            start = end + 1;
        }
    }

    lastEmittedSourceCommentLine_ = line;
}

void CodeGenerator::emitData(std::string line)
{
    line = normalizeMoonDataLine(line);

    if (line.empty())
    {
        return;
    }

    const std::string directive = dataDirectiveOf(line);
    if (directive == "db")
    {
        pendingDataWordAlign_ = true;
    }
    else if (directive == "res" || directive == "dw")
    {
        emitDataDirectiveOnly("align");
        pendingDataWordAlign_ = false;
    }
    else if (directive == "align")
    {
        pendingDataWordAlign_ = false;
    }

    const auto labelEnd = line.find_first_of(" \t");
    if (labelEnd != std::string::npos)
    {
        const std::string label = line.substr(0, labelEnd);
        if (dataLabels_.contains(label))
        {
            return;
        }
        dataLabels_.insert(label);
    }
    data_.push_back(std::move(line));
}

auto CodeGenerator::emitDataDirectiveOnly(std::string_view directive) -> void
{
    if (directive == "align" && !pendingDataWordAlign_)
    {
        return;
    }

    const std::string normalized = normalizeMoonDataLine(directive);
    if (!data_.empty() && data_.back() == normalized)
    {
        return;
    }

    data_.push_back(normalized);
}

void CodeGenerator::generateProgram()
{
    emitIntentComment("Initialize runtime and transfer control to main");
    emitText("          entry");
    emitIntentComment("Set r14 (frame pointer) to top of memory");
    emitText("          addi r14,r0,topaddr");
    emitIntentComment("Set r11 (expression stack pointer) to start of expr stack");
    emitText("          addi r11,r0,cg_expr_stack");
    emitIntentComment("Move r11 to top of 4096-word expression stack");
    emitText("          addi r11,r11,4096");
    emitIntentComment("Call main procedure with return address in r15");
    emitText("          jl   r15,main");
    emitIntentComment("Program termination");
    emitText("          hlt");

    ASTNode *funcDefList = root_->findFirstChild(ASTNodeType::FuncDefList);
    if (funcDefList != nullptr)
    {
        emitIntentComment("Generate all user-defined functions");
        for (ASTNode *funcDef : ast::childrenOfType(*funcDefList, ASTNodeType::FuncDef))
        {
            generateFunction(*funcDef);
        }
    }

    ASTNode *mainBody = nullptr;
    for (ASTNode *child : ast::childrenOf(*root_))
    {
        if (child->getType() == ASTNodeType::StatBlock)
        {
            mainBody = child;
            break;
        }
    }

    if (mainBody != nullptr)
    {
        generateMain(*mainBody);
    }

    builtinEmitter_.emitUsed(*this);

    emitData(std::format("{} res {}", "cg_out_buf", 24));
    emitData(std::format("{} db {}", "cg_newline", "13,10,0"));
    emitData(std::format("{} res {}", "cg_expr_stack", 4096));
}

void CodeGenerator::generateMain(ASTNode &node)
{
    FunctionContext ctx{};
    ctx.label = "main";
    ctx.isMain = true;
    ctx.nextFrameOffset = 8;
    collectLocals(node, ctx);

    functionStack_.push_back(ctx);
    emitIntentComment("Main routine body");
    emitText("main");
    emitIntentComment("Save return address of startup code to frame pointer -4");
    emitText("          sw   -4(r14),r15");
    emitInitObjectLocals(functionStack_.back());
    generateStatBlock(node);
    emitIntentComment("Load return address and return to system");
    emitText("          lw   r15,-4(r14)");
    emitText("          jr   r15");
    functionStack_.pop_back();
}

void CodeGenerator::generateFunction(ASTNode &node)
{
    ASTNode *returnType = nullptr;
    ASTNode *scopeSpec = nullptr;
    ASTNode *funcName = nullptr;
    ASTNode *paramList = nullptr;
    ASTNode *body = nullptr;

    for (ASTNode *child : ast::childrenOf(node))
    {
        switch (child->getType())
        {
            case ASTNodeType::Type:
                if (returnType == nullptr)
                {
                    returnType = child;
                }
                break;
            case ASTNodeType::ScopeSpec:
                if (scopeSpec == nullptr)
                {
                    scopeSpec = child;
                }
                break;
            case ASTNodeType::Id:
                if (funcName == nullptr)
                {
                    funcName = child;
                }
                break;
            case ASTNodeType::FParamList:
                if (paramList == nullptr)
                {
                    paramList = child;
                }
                break;
            case ASTNodeType::StatBlock:
                if (body == nullptr)
                {
                    body = child;
                }
                break;
            default:
                break;
        }
    }

    (void)returnType;

    if (funcName == nullptr || body == nullptr)
    {
        return;
    }

    std::string label;
    std::string functionDisplayName;
    std::string ownerClassName;
    if (scopeSpec != nullptr)
    {
        ASTNode *owner = scopeSpec->findFirstChild(ASTNodeType::Id);
        if (owner != nullptr && !owner->getData().empty())
        {
            ownerClassName = std::string(owner->getData());
            functionDisplayName = std::format("{}::{}", owner->getData(), funcName->getData());
        }
    }

    const FunctionEntry *entry = resolveFunctionForDefinition(node,
                                                              ownerClassName,
                                                              funcName->getData(),
                                                              paramList,
                                                              returnType);
    if (entry != nullptr)
    {
        label = functionLabel(ownerClassName, *entry);
    }

    if (label.empty() && !ownerClassName.empty())
    {
        label = sanitizeLabel(std::format("{}_{}", ownerClassName, funcName->getData()));
    }

    if (label.empty())
    {
        label = sanitizeLabel(funcName->getData());
        functionDisplayName = std::string(funcName->getData());
    }

    FunctionContext ctx{};
    ctx.label = label;
    ctx.ownerClass = ownerClassName;
    ctx.nextFrameOffset = ctx.ownerClass.empty() ? 8 : 12;
    collectParameters(paramList, ctx);
    collectLocals(*body, ctx);

    functionStack_.push_back(ctx);
    emitIntentComment(std::format("Function {}", functionDisplayName));
    emitText(label);
    emitIntentComment("Function prologue: save return address at frame base - 4");
    emitText("          sw   -4(r14),r15");
    emitIntentComment("Initialize local object members if any");
    emitInitObjectLocals(functionStack_.back());
    emitIntentComment("Execute function body");
    generateStatBlock(*body);
    if (!endsWithReturn(*body))
    {
        emitIntentComment("Function epilogue: restore return address and return to caller");
        emitText("          lw   r15,-4(r14)");
        emitText("          jr   r15");
    }
    functionStack_.pop_back();
}

void CodeGenerator::collectLocals(ASTNode &body, FunctionContext &ctx)
{
    for (ASTNode *child : ast::childrenOfType(body, ASTNodeType::VarDecl))
    {
        registerVarDecl(*child, ctx);
    }
}

void CodeGenerator::collectParameters(ASTNode *paramList, FunctionContext &ctx)
{
    if (paramList == nullptr)
    {
        return;
    }

    int paramOffset = static_cast<int>(ctx.nextFrameOffset);

    for (ASTNode *param : ast::childrenOfType(*paramList, ASTNodeType::FParam))
    {
        ASTNode *typeNode = param->findFirstChild(ASTNodeType::Type);
        ASTNode *idNode = param->findFirstChild(ASTNodeType::Id);
        if (typeNode == nullptr || idNode == nullptr || idNode->getData().empty())
        {
            continue;
        }

        VariableInfo info{};
        info.type = std::string(typeNode->getData());
        info.elementSize = elementSizeOfType(info.type);
        info.isParameter = true;

        ASTNode *dimList = param->findFirstChild(ASTNodeType::DimList);
        const bool hasArraySyntax = (dimList != nullptr);
        if (dimList != nullptr)
        {
            for (ASTNode *dim : ast::childrenOfType(*dimList, ASTNodeType::Dim))
            {
                if (dim->getData().empty())
                {
                    continue;
                }
                if (auto v = readIntLiteral(dim->getData()); v.has_value() && *v > 0)
                {
                    info.dimensions.push_back(static_cast<int>(*v));
                }
            }
        }

        const std::string paramName = std::string(idNode->getData());
        info.label = std::format("-{}(r14)", paramOffset);
        info.isArrayReference = hasArraySyntax || !isScalarType(info.type);
        info.slotBytes = (info.type == "float" && !info.isArrayReference) ? 8 : 4;
        ctx.parameters.emplace(paramName, info);

        paramOffset += static_cast<int>(info.slotBytes);
    }

    ctx.nextFrameOffset = static_cast<size_t>(paramOffset);
}

void CodeGenerator::registerVarDecl(ASTNode &varDecl, FunctionContext &ctx)
{
    ASTNode *typeNode = varDecl.findFirstChild(ASTNodeType::Type);
    ASTNode *idNode = varDecl.findFirstChild(ASTNodeType::Id);
    if (typeNode == nullptr || idNode == nullptr || idNode->getData().empty())
    {
        return;
    }

    VariableInfo info{};
    info.type = std::string(typeNode->getData());
    info.elementSize = elementSizeOfType(info.type);

    if (ASTNode *dimList = varDecl.findFirstChild(ASTNodeType::DimList); dimList != nullptr)
    {
        for (ASTNode *dim : ast::childrenOfType(*dimList, ASTNodeType::Dim))
        {
            if (dim->getData().empty())
            {
                continue;
            }

            if (auto v = readIntLiteral(dim->getData()); v.has_value() && *v > 0)
            {
                info.dimensions.push_back(static_cast<int>(*v));
            }
        }
    }

    const std::string varName = std::string(idNode->getData());
    const size_t size = info.elementSize * arrayElementCount(info.dimensions);
    info.slotBytes = size;
    ctx.nextFrameOffset += size;
    info.label = std::format("-{}(r14)", ctx.nextFrameOffset);

    ctx.variables.emplace(varName, std::move(info));
}

void CodeGenerator::generateStatBlock(ASTNode &node)
{
    for (ASTNode *child : ast::childrenOf(node))
    {
        if (child->getType() == ASTNodeType::VarDecl)
        {
            continue;
        }
        generateStatement(*child);
    }
}

void CodeGenerator::generateStatement(ASTNode &node)
{
    emitSourceComment(firstConcreteSourceLine(node));
    CodeGenVisitor visitor(*this);

    switch (node.getType())
    {
        case ASTNodeType::AssignStat:
            visitor.visitAssignment(node);
            return;
        case ASTNodeType::IfStat:
            visitor.visitIfStat(node);
            return;
        case ASTNodeType::WhileStat:
            visitor.visitWhileStat(node);
            return;
        case ASTNodeType::GetStat:
            visitor.visitRead(node);
            return;
        case ASTNodeType::PutStat:
            visitor.visitWrite(node);
            return;
        case ASTNodeType::ReturnStat:
            visitor.visitReturn(node);
            return;
        case ASTNodeType::FCall:
            visitor.visitFuncCall(node);
            return;
        case ASTNodeType::StatBlock:
            visitor.visitStatBlock(node);
            return;
        default:
            emitEvalExpr(node, "r1");
            return;
    }
}

void CodeGenerator::generateAssignment(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
    {
        return;
    }

    emitEvalExpr(*children[1], "r1");
    emitStoreToLValue(*children[0], "r1");
}

void CodeGenerator::generateIf(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.empty() || children[0] == nullptr)
    {
        return;
    }

    const std::string elseLabel = allocLabel("if_else");
    const std::string endLabel = allocLabel("if_end");

    emitEvalExpr(*children[0], "r1");
    emitText(std::format("          bz   r1,{}", elseLabel));

    if (children.size() > 1 && children[1] != nullptr)
    {
        generateStatement(*children[1]);
    }

    emitText(std::format("          j    {}", endLabel));
    emitText(elseLabel);

    if (children.size() > 2 && children[2] != nullptr)
    {
        generateStatement(*children[2]);
    }

    emitText(endLabel);
}

void CodeGenerator::generateWhile(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.empty() || children[0] == nullptr)
    {
        return;
    }

    const std::string startLabel = allocLabel("while_start");
    const std::string endLabel = allocLabel("while_end");

    emitText(startLabel);
    emitEvalExpr(*children[0], "r1");
    emitText(std::format("          bz   r1,{}", endLabel));

    if (children.size() > 1 && children[1] != nullptr)
    {
        generateStatement(*children[1]);
    }

    emitText(std::format("          j    {}", startLabel));
    emitText(endLabel);
}

void CodeGenerator::generateRead(ASTNode &node)
{
    ASTNode *target = nullptr;
    ASTNode *dataMemberTarget = node.findFirstChild(ASTNodeType::DataMember);
    ASTNode *dotTarget = node.findFirstChild(ASTNodeType::Dot);
    ASTNode *idTarget = node.findFirstChild(ASTNodeType::Id);

    if (dataMemberTarget != nullptr)
    {
        target = dataMemberTarget;
    }
    else if (dotTarget != nullptr)
    {
        target = dotTarget;
    }
    else if (idTarget != nullptr)
    {
        target = idTarget;
    }

    if (target == nullptr)
    {
        const auto children = node.getChildren();
        if (!children.empty())
        {
            target = children[0];
        }
    }

    if (target == nullptr)
    {
        return;
    }

    if (isFloatExpr(*target))
    {
        emitIntentComment("Read floating-point input from I/O buffer");
        emitText("          jl   r15,getfloat64");
        builtinEmitter_.markUsed<BuiltinKind::InvalidInput>();
        builtinEmitter_.markUsed<BuiltinKind::GetFloat64>();
    }
    else
    {
        emitIntentComment("Read integer input from I/O buffer");
        emitText("          jl   r15,getint");
        builtinEmitter_.markUsed<BuiltinKind::InvalidInput>();
        builtinEmitter_.markUsed<BuiltinKind::GetInt>();
    }
    emitIntentComment(std::format("Copy input value from r13 to r1 and store to {}", codegen::exprtext::describeExpr(*target)));
    emitText("          add  r1,r13,r0");
    emitStoreToLValue(*target, "r1");
}

void CodeGenerator::generateWrite(ASTNode &node)
{
    ASTNode *expr = nullptr;
    const auto children = node.getChildren();
    if (!children.empty())
    {
        expr = children[0];
    }

    if (expr == nullptr)
    {
        return;
    }

    ResolvedType exprType = inferExprType(*expr);
    if (exprType.valid && isAggregateType(exprType))
    {
        emitIntentComment("Pretty-print aggregate value");

        std::string storageType = exprType.baseType;
        if (!addressOfObjectExpr(*expr, "r1", storageType))
        {
            emitEvalExpr(*expr, "r1");
        }

        if (exprType.dimensions.empty())
        {
            emitWriteObjectValue(exprType.baseType, "r1");
        }
        else
        {
            emitWriteArrayValue(exprType.baseType, std::span<const int>(exprType.dimensions.data(), exprType.dimensions.size()), "r1");
        }

        emitText("          addi r1,r0,cg_newline");
        emitWriteString("r1");
        return;
    }

    emitEvalExpr(*expr, "r1");
    if (isFloatExpr(*expr))
    {
        emitIntentComment("Format floating-point value and print");
        emitWriteScalarValue("float", "r1");
        emitText("          addi r1,r0,cg_newline");
        emitWriteString("r1");
        return;
    }

    emitIntentComment("Convert integer value to string and print with newline");
    emitWriteIntReg("r1");
    emitText("          addi r1,r0,cg_newline");
    emitWriteString("r1");
}

void CodeGenerator::generateReturn(ASTNode &node)
{
    const auto children = node.getChildren();
    if (children.empty() || children[0] == nullptr)
    {
        emitIntentComment("Return from function (void return)");
        emitText("          jr   r15");
        return;
    }

    if (isObjectExpr(*children[0]))
    {
        std::string objectType;
        if (addressOfObjectExpr(*children[0], "r13", objectType))
        {
            emitIntentComment("Return object reference already in r13");
            emitText("          jr   r15");
            return;
        }
    }

    emitIntentComment(std::format("Return value: {}", codegen::exprtext::describeExpr(*children[0])));
    emitEvalExpr(*children[0], "r1");
    emitIntentComment("Move return value to r13 (return value register)");
    emitText("          add  r13,r1,r0");
    emitIntentComment("Jump back to caller");
    emitText("          jr   r15");
}

void CodeGenerator::generateFunctionCall(ASTNode &node, std::string_view targetReg)
{
    emitIntentComment(std::format("Prepare function call {}", codegen::exprtext::describeExpr(node)));

    ASTNode *idNode = nullptr;
    ASTNode *dotNode = nullptr;
    ASTNode *argList = nullptr;

    for (ASTNode *child : ast::childrenOf(node))
    {
        if (child->getType() == ASTNodeType::Id)
        {
            idNode = child;
        }
        else if (child->getType() == ASTNodeType::Dot)
        {
            dotNode = child;
        }
        else if (child->getType() == ASTNodeType::AParams)
        {
            argList = child;
        }
    }

    std::vector<ASTNode *> argNodes;
    bool haveReceiver = false;
    std::string receiverTmp;

    if (argList != nullptr)
    {
        for (ASTNode *arg : ast::childrenOf(*argList))
        {
            if (arg != nullptr)
            {
                argNodes.push_back(arg);
            }
        }
    }

    std::string label;
    const FunctionEntry *selectedCallee = nullptr;
    std::string selectedOwner;

    if (dotNode != nullptr)
    {
        const auto dotChildren = dotNode->getChildren();
        if (dotChildren.size() >= 2 && dotChildren[0] != nullptr && dotChildren[1] != nullptr
            && dotChildren[1]->getType() == ASTNodeType::Id)
        {
            std::string receiverTypeForAddress;
            if (addressOfObjectExpr(*dotChildren[0], "r1", receiverTypeForAddress))
            {
                receiverTmp = allocTemp();
                emitText(std::format("          sw   {}(r0),r1", receiverTmp));
                haveReceiver = true;
            }

            std::string receiverType;
            if (typeOfObjectExpr(*dotChildren[0], receiverType) && !receiverType.empty())
            {
                selectedCallee = resolveFunctionCall(dotChildren[1]->getData(), argList, receiverType);
                if (selectedCallee != nullptr)
                {
                    const std::string sig = functionSignatureKey(*selectedCallee);
                    if (auto owner = resolveMethodOwnerBySignature(receiverType, dotChildren[1]->getData(), sig); owner.has_value())
                    {
                        selectedOwner = *owner;
                        label = functionLabel(selectedOwner, *selectedCallee);
                    }
                }
            }

            if (label.empty())
            {
                label = sanitizeLabel(dotChildren[1]->getData());
            }
        }
    }
    else if (idNode != nullptr)
    {
        const std::string_view ownerClass = currentOwnerClass();
        if (!ownerClass.empty())
        {
            selectedCallee = resolveFunctionCall(idNode->getData(), argList, ownerClass);
            if (selectedCallee != nullptr)
            {
                const std::string sig = functionSignatureKey(*selectedCallee);
                if (auto owner = resolveMethodOwnerBySignature(ownerClass, idNode->getData(), sig); owner.has_value())
                {
                    selectedOwner = *owner;
                    label = functionLabel(selectedOwner, *selectedCallee);
                    receiverTmp = allocTemp();
                    emitLoadSymbol("r1", "-8(r14)");
                    emitText(std::format("          sw   {}(r0),r1", receiverTmp));
                    haveReceiver = true;
                }
            }
        }

        if (label.empty())
        {
            selectedCallee = resolveFunctionCall(idNode->getData(), argList);
            if (selectedCallee != nullptr)
            {
                label = functionLabel("", *selectedCallee);
            }
            else
            {
                label = sanitizeLabel(idNode->getData());
            }
        }
    }

    if (label.empty())
    {
        emitIntentComment("Call target unresolved, emit zero result");
        emitText(std::format("          addi {},r0,0", targetReg));
        return;
    }

    std::vector<size_t> argSlotBytes(argNodes.size(), 4);
    for (size_t i = 0; i < argNodes.size(); ++i)
    {
        if (selectedCallee != nullptr && i < selectedCallee->parameters.size())
        {
            const ParameterEntry &param = selectedCallee->parameters[i];
            if (param.type == "float" && param.dimensions.empty())
            {
                argSlotBytes[i] = 8;
            }
        }
    }

    for (size_t i = 0; i < argNodes.size(); ++i)
    {
        ASTNode *arg = argNodes[i];
        bool handled = false;
        if (arg->getType() == ASTNodeType::Id)
        {
            if (const VariableInfo *var = tryResolveVariable(arg->getData());
                var != nullptr && (!var->dimensions.empty() || !isScalarType(var->type)))
            {
                if (var->isArrayReference)
                {
                    emitLoadSymbol("r1", var->label);
                }
                else
                {
                    emitAddressOf("r1", var->label);
                }
                handled = true;
            }
        }

        if (!handled)
        {
            emitEvalExpr(*arg, "r1");

            const bool isStableObjectStorageRef =
                arg->getType() == ASTNodeType::Id ||
                arg->getType() == ASTNodeType::DataMember ||
                (arg->getType() == ASTNodeType::Dot &&
                 [&]() -> bool
                 {
                     const auto dotChildren = arg->getChildren();
                     return dotChildren.size() >= 2 && dotChildren[1] != nullptr && dotChildren[1]->getType() != ASTNodeType::FCall;
                 }());

            if (!isStableObjectStorageRef && isObjectExpr(*arg))
            {
                std::string argObjectType;
                if (typeOfObjectExpr(*arg, argObjectType) && !argObjectType.empty())
                {
                    const std::string stableTmp = allocTempBytes(elementSizeOfType(argObjectType));
                    emitAddressOf("r2", stableTmp);
                    emitCopyWords("r2", "r1", elementSizeOfType(argObjectType));
                    emitText("          add  r1,r2,r0");
                }
            }
        }

        if (argSlotBytes[i] == 8)
        {
            if (isFloatExpr(*arg))
            {
                emitIntentComment("Argument is float: preserve high word/sign in r2");
                emitText("          add  r2,r12,r0");
            }
            else
            {
                emitIntentComment("Argument is int for float slot: synthesize sign word in r2");
                emitText("          clti r2,r1,0");
                emitText("          sub  r2,r0,r2");
            }
            emitIntentComment("Push float argument low/high words onto expression stack");
            emitText("          subi r11,r11,4");
            emitText("          sw   0(r11),r1");
            emitText("          subi r11,r11,4");
            emitText("          sw   0(r11),r2");
        }
        else
        {
            emitIntentComment("Push scalar argument onto expression stack");
            emitText("          subi r11,r11,4");
            emitText("          sw   0(r11),r1");
        }
    }

    emitIntentComment("Open callee frame space on r14");
    emitText(std::format("          subi r14,r14,{}", CALL_FRAME_SIZE));
    size_t argOffset = 8;
    if (haveReceiver)
    {
        emitIntentComment("Store receiver object pointer in first call-frame argument slot");
        emitText(std::format("          lw   r1,{}(r0)", receiverTmp));
        emitText(std::format("          sw   -{}(r14),r1", argOffset));
        argOffset += 4;
    }
    std::vector<size_t> argWriteOffsets(argNodes.size(), 0);
    size_t writeOffset = argOffset;
    for (size_t i = 0; i < argNodes.size(); ++i)
    {
        argWriteOffsets[i] = writeOffset;
        writeOffset += argSlotBytes[i];
    }

    for (size_t i = argNodes.size(); i-- > 0;)
    {
        const size_t slotBytes = argSlotBytes[i];
        const size_t slotOffset = argWriteOffsets[i];
        if (slotBytes == 8)
        {
            emitIntentComment("Pop float argument words from expression stack and place into call frame");
            emitText("          lw   r2,0(r11)");
            emitText("          addi r11,r11,4");
            emitText("          lw   r1,0(r11)");
            emitText("          addi r11,r11,4");
            emitText(std::format("          sw   -{}(r14),r1", slotOffset));
            emitText(std::format("          sw   -{}(r14),r2", slotOffset + 4));
        }
        else
        {
            emitIntentComment("Pop scalar argument and place into call frame");
            emitText("          lw   r1,0(r11)");
            emitText("          addi r11,r11,4");
            emitText(std::format("          sw   -{}(r14),r1", slotOffset));
        }
    }

    bool handledDynamic = false;
    if (dotNode != nullptr)
    {
        const auto dotChildren = dotNode->getChildren();
        if (dotChildren.size() >= 2 && dotChildren[0] != nullptr && dotChildren[1] != nullptr
            && dotChildren[1]->getType() == ASTNodeType::Id && haveReceiver)
        {
            std::string receiverType;
            if (typeOfObjectExpr(*dotChildren[0], receiverType) && !receiverType.empty())
            {
                emitText(std::format("          lw   r1,{}(r0)", receiverTmp));
                if (selectedCallee != nullptr)
                {
                    handledDynamic = emitDynamicMethodCall(receiverType,
                                                          dotChildren[1]->getData(),
                                                          *selectedCallee,
                                                          "r1",
                                                          targetReg);
                }
            }
        }
    }

    if (!handledDynamic)
    {
        emitIntentComment("Direct call: jump-and-link to callee label");
        emitText(std::format("          jl   r15,{}", label));
        emitIntentComment("Move callee return value from r13 into target register");
        emitText(std::format("          add  {},r13,r0", targetReg));
    }

    if (selectedCallee == nullptr || selectedCallee->returnType != "float")
    {
        emitIntentComment("Update sign register r12 for integer return value");
        emitText(std::format("          clti r12,{},0", targetReg));
        emitText("          sub  r12,r0,r12");
    }

    emitIntentComment("Release callee frame space from r14");
    emitText(std::format("          addi r14,r14,{}", CALL_FRAME_SIZE));
}

void CodeGenerator::emitStoreToLValue(ASTNode &node, std::string_view valueReg)
{
    if (node.getType() == ASTNodeType::Id)
    {
        const VariableInfo *var = tryResolveVariable(node.getData());
        if (var != nullptr)
        {
            if (var->dimensions.empty() && !isScalarType(var->type))
            {
                const size_t bytes = elementSizeOfType(var->type);
                if (var->isParameter && var->isArrayReference)
                {
                    emitIntentComment(std::format("Load referenced object base for {} into r3", node.getData()));
                    emitLoadSymbol("r3", var->label);
                }
                else
                {
                    emitIntentComment(std::format("Compute local object address for {} into r3", node.getData()));
                    emitAddressOf("r3", var->label);
                }
                emitIntentComment(std::format("Copy {} bytes from {} into destination object", bytes, valueReg));
                emitCopyWords("r3", valueReg, bytes);
                return;
            }

            if (var->type == "float")
            {
                emitIntentComment(std::format("Store float low/high words into {}", node.getData()));
                emitAddressOf("r3", var->label);
                emitText(std::format("          sw   0(r3),{}", valueReg));
                if (var->isParameter)
                {
                    emitText("          sw   -4(r3),r12");
                }
                else
                {
                    emitText("          sw   4(r3),r12");
                }
                return;
            }

            emitIntentComment(std::format("Store scalar {} into {}", valueReg, node.getData()));
            emitStoreSymbol(var->label, valueReg);
            return;
        }

        const std::string_view ownerClass = currentOwnerClass();
        if (!ownerClass.empty())
        {
            const SymbolEntry *member = tryResolveClassMember(ownerClass, node.getData());
            auto offset = memberOffset(ownerClass, node.getData());
            if (member != nullptr && offset.has_value())
            {
                emitLoadSymbol("r3", "-8(r14)");
                if (offset.value() > 0)
                {
                    emitText(std::format("          addi r3,r3,{}", offset.value()));
                }

                if (!member->isArray && !isScalarType(member->type))
                {
                    const size_t bytes = elementSizeOfType(member->type);
                    emitCopyWords("r3", valueReg, bytes);
                    return;
                }

                if (member->type == "float")
                {
                    emitText(std::format("          sw   0(r3),{}", valueReg));
                    emitText("          sw   4(r3),r12");
                    return;
                }

                emitText(std::format("          sw   0(r3),{}", valueReg));
            }
        }
        return;
    }

    if (node.getType() == ASTNodeType::Dot)
    {
        emitIntentComment("Preserve source value in r5 while resolving object member address");
        emitText(std::format("          add  r5,{},r0", valueReg));

        const auto children = node.getChildren();
        if (children.size() < 2)
        {
            return;
        }

        ASTNode *objNode = children[0];
        ASTNode *memberNode = children[1];

        if (objNode == nullptr || memberNode == nullptr)
        {
            return;
        }

        std::string objectType;
        emitIntentComment("Save r12 temporarily while computing object address");
        emitText("          subi r11,r11,4");
        emitText("          sw   0(r11),r12");
        if (!addressOfObjectExpr(*objNode, "r3", objectType))
        {
            emitIntentComment("Restore r12 after failed object-address resolution");
            emitText("          lw   r12,0(r11)");
            emitText("          addi r11,r11,4");
            return;
        }

        emitIntentComment("Restore r12 after object-address resolution");
        emitText("          lw   r12,0(r11)");
        emitText("          addi r11,r11,4");

        if (memberNode->getType() == ASTNodeType::Id)
        {
            auto offset = memberOffset(objectType, memberNode->getData());
            const SymbolEntry *member = memberEntry(objectType, memberNode->getData());
            if (!offset.has_value())
            {
                return;
            }

            if (offset.value() > 0)
            {
                emitText(std::format("          addi r3,r3,{}", offset.value()));
            }

            if (member != nullptr && !member->isArray && !isScalarType(member->type))
            {
                emitIntentComment("Assign full object member by word-copy");
                emitCopyWords("r3", "r5", elementSizeOfType(member->type));
                return;
            }

            if (member != nullptr && member->type == "float")
            {
                emitIntentComment("Assign float member from r5/r12 pair");
                emitText("          sw   0(r3),r5");
                emitText("          sw   4(r3),r12");
                return;
            }

            emitIntentComment("Assign scalar member from r5");
            emitText("          sw   0(r3),r5");
            return;
        }

        if (memberNode->getType() == ASTNodeType::DataMember)
        {
            const auto memberChildren = memberNode->getChildren();
            if (memberChildren.size() < 2 || memberChildren[0] == nullptr || memberChildren[1] == nullptr
                || memberChildren[0]->getType() != ASTNodeType::Id || memberChildren[1]->getType() != ASTNodeType::IndexList)
            {
                return;
            }

            auto baseOffset = memberOffset(objectType, memberChildren[0]->getData());
            const SymbolEntry *member = memberEntry(objectType, memberChildren[0]->getData());
            if (!baseOffset.has_value() || member == nullptr)
            {
                return;
            }

            if (baseOffset.value() > 0)
            {
                emitText(std::format("          addi r3,r3,{}", baseOffset.value()));
            }

            std::vector<int> dims;
            for (int d : member->dimensions)
            {
                dims.push_back(d);
            }

            if (member->type == "float")
            {
                emitIntentComment("Save r12 before index computation for float array member");
                emitText("          subi r11,r11,4");
                emitText("          sw   0(r11),r12");
            }

            if (!linearizedArrayIndex(*memberChildren[1], dims, "r2"))
            {
                return;
            }

            if (member->type == "float")
            {
                emitIntentComment("Restore r12 after index computation for float array member");
                emitText("          lw   r12,0(r11)");
                emitText("          addi r11,r11,4");
            }

            const size_t elemSize = elementSizeOfType(member->type);
            emitText(std::format("          muli r2,r2,{}", elemSize));
            emitText("          add  r3,r3,r2");

            if (!isScalarType(member->type))
            {
                emitIntentComment("Assign object element in member array by word-copy");
                emitCopyWords("r3", "r5", elemSize);
                return;
            }

            if (member->type == "float")
            {
                emitIntentComment("Assign float element in member array from r5/r12");
                emitText("          sw   0(r3),r5");
                emitText("          sw   4(r3),r12");
                return;
            }

            emitIntentComment("Assign scalar element in member array from r5");
            emitText("          sw   0(r3),r5");
            return;
        }
        return;
    }

    if (node.getType() != ASTNodeType::DataMember)
    {
        return;
    }

    const auto children = node.getChildren();
    if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
    {
        return;
    }

    ASTNode *idNode = children[0];
    ASTNode *indexList = children[1];
    if (idNode->getType() != ASTNodeType::Id || indexList->getType() != ASTNodeType::IndexList)
    {
        return;
    }

    const VariableInfo *var = tryResolveVariable(idNode->getData());
    if (var == nullptr)
    {
        return;
    }

    emitText(std::format("          add  r4,{},r0", valueReg));

    if (var->type == "float")
    {
        emitIntentComment("Save r12 before computing indexed destination for float array");
        emitText("          subi r11,r11,4");
        emitText("          sw   0(r11),r12");
    }

    if (!linearizedArrayIndex(*indexList, var->dimensions, "r2"))
    {
        return;
    }

    if (var->type == "float")
    {
        emitIntentComment("Restore r12 after computing indexed destination for float array");
        emitText("          lw   r12,0(r11)");
        emitText("          addi r11,r11,4");
    }

    emitText(std::format("          muli r2,r2,{}", var->elementSize));
    if (var->isArrayReference)
    {
        emitLoadSymbol("r3", var->label);
    }
    else
    {
        emitAddressOf("r3", var->label);
    }
    emitText("          add  r3,r3,r2");

    if (!isScalarType(var->type))
    {
        emitIntentComment("Assign object array element by word-copy");
        emitCopyWords("r3", "r4", var->elementSize);
        return;
    }

    if (var->type == "float")
    {
        emitIntentComment("Assign float array element from r4/r12");
        emitText("          sw   0(r3),r4");
        emitText("          sw   4(r3),r12");
        return;
    }

    emitIntentComment("Assign scalar array element from r4");
    emitText("          sw   0(r3),r4");
}

void CodeGenerator::emitLoadFromExpr(ASTNode &node, std::string_view targetReg)
{
    if (node.getType() == ASTNodeType::Id)
    {
        const VariableInfo *var = tryResolveVariable(node.getData());
        if (var != nullptr)
        {
            if (var->dimensions.empty() && !isScalarType(var->type))
            {
                if (var->isParameter && var->isArrayReference)
                {
                    emitLoadSymbol(targetReg, var->label);
                }
                else
                {
                    emitAddressOf(targetReg, var->label);
                }
                return;
            }

            emitLoadSymbol(targetReg, var->label);
            if (var->type == "float")
            {
                emitAddressOf("r3", var->label);
                if (var->isParameter)
                {
                    emitText("          lw   r12,-4(r3)");
                }
                else
                {
                    emitText("          lw   r12,4(r3)");
                }
            }
            else
            {
                emitText(std::format("          clti r12,{},0", targetReg));
                emitText("          sub  r12,r0,r12");
            }
            return;
        }

        const std::string_view ownerClass = currentOwnerClass();
        if (!ownerClass.empty())
        {
            const SymbolEntry *member = tryResolveClassMember(ownerClass, node.getData());
            auto offset = memberOffset(ownerClass, node.getData());
            if (member != nullptr && offset.has_value())
            {
                emitLoadSymbol("r3", "-8(r14)");
                if (offset.value() > 0)
                {
                    emitText(std::format("          addi r3,r3,{}", offset.value()));
                }

                if (!member->isArray && !isScalarType(member->type))
                {
                    emitText(std::format("          add  {},r3,r0", targetReg));
                    return;
                }

                emitText(std::format("          lw   {},0(r3)", targetReg));
                if (member->type == "float")
                {
                    emitText("          lw   r12,4(r3)");
                }
                else
                {
                    emitText(std::format("          clti r12,{},0", targetReg));
                    emitText("          sub  r12,r0,r12");
                }
                return;
            }
        }

        emitText(std::format("          addi {},r0,0", targetReg));
        return;
    }

    if (node.getType() == ASTNodeType::IntLit)
    {
        if (auto value = readIntLiteral(node.getData()); value.has_value())
        {
            emitLoadImmediate(targetReg, *value);
            emitText(std::format("          clti r12,{},0", targetReg));
            emitText("          sub  r12,r0,r12");
            return;
        }
        emitText(std::format("          addi {},r0,0", targetReg));
        emitText("          addi r12,r0,0");
        return;
    }

    if (node.getType() == ASTNodeType::FloatLit)
    {
        if (auto parsed = readFloatLiteralParts(node.getData()); parsed.has_value())
        {
            emitLoadImmediate(targetReg, parsed->first);
            emitText(std::format("          addi r12,r0,{}", parsed->second));
            return;
        }
        emitText(std::format("          addi {},r0,0", targetReg));
        emitText("          addi r12,r0,0");
        return;
    }

    if (node.getType() == ASTNodeType::DataMember)
    {
        emitIntentComment(std::format("Read array element {}", codegen::exprtext::describeExpr(node)));

        const auto children = node.getChildren();
        if (children.size() >= 2 && children[0] != nullptr && children[1] != nullptr
            && children[0]->getType() == ASTNodeType::Id && children[1]->getType() == ASTNodeType::IndexList)
        {
            const VariableInfo *var = tryResolveVariable(children[0]->getData());
            if (var == nullptr)
            {
                emitText(std::format("          addi {},r0,0", targetReg));
                return;
            }

            if (!linearizedArrayIndex(*children[1], var->dimensions, "r2"))
            {
                emitText(std::format("          addi {},r0,0", targetReg));
                return;
            }

            emitText(std::format("          muli r2,r2,{}", var->elementSize));
            if (var->isArrayReference)
            {
                emitLoadSymbol("r3", var->label);
            }
            else
            {
                emitAddressOf("r3", var->label);
            }
            emitText("          add  r3,r3,r2");

            if (!isScalarType(var->type))
            {
                emitText(std::format("          add  {},r3,r0", targetReg));
                return;
            }

            emitText(std::format("          lw   {},0(r3)", targetReg));
            if (var->type == "float")
            {
                emitText("          lw   r12,4(r3)");
            }
            else
            {
                emitText(std::format("          clti r12,{},0", targetReg));
                emitText("          sub  r12,r0,r12");
            }
            return;
        }
    }

    if (node.getType() == ASTNodeType::FCall)
    {
        emitIntentComment(std::format("Evaluate call {}", codegen::exprtext::describeExpr(node)));
        generateFunctionCall(node, targetReg);
        return;
    }

    emitEvalExpr(node, targetReg);
}

void CodeGenerator::emitEvalExpr(ASTNode &node, std::string_view targetReg)
{
    switch (node.getType())
    {
        case ASTNodeType::Id:
        case ASTNodeType::IntLit:
        case ASTNodeType::FloatLit:
        case ASTNodeType::DataMember:
        case ASTNodeType::FCall:
            emitLoadFromExpr(node, targetReg);
            return;

        case ASTNodeType::AddOp:
            if (node.getAddOp() == AddOpKind::Plus)
            {
                emitEvalBinary(node, targetReg, "add");
                return;
            }
            if (node.getAddOp() == AddOpKind::Minus)
            {
                emitEvalBinary(node, targetReg, "sub");
                return;
            }
            if (node.getAddOp() == AddOpKind::Or)
            {
                emitEvalBinary(node, targetReg, "add");
                emitText(std::format("          cnei {},{},0", targetReg, targetReg));
                return;
            }
            break;

        case ASTNodeType::MultOp:
            if (node.getMultOp() == MultOpKind::Mult)
            {
                emitEvalBinary(node, targetReg, "mul");
                return;
            }
            if (node.getMultOp() == MultOpKind::Div)
            {
                emitEvalBinary(node, targetReg, "div");
                return;
            }
            if (node.getMultOp() == MultOpKind::And)
            {
                emitEvalBinary(node, targetReg, "mul");
                emitText(std::format("          cnei {},{},0", targetReg, targetReg));
                return;
            }
            break;

        case ASTNodeType::RelOp:
        {
            static const std::unordered_map<int, std::string_view> relOpsMap{
                {static_cast<int>(RelOpKind::Eq), "ceq"},
                {static_cast<int>(RelOpKind::NotEq), "cne"},
                {static_cast<int>(RelOpKind::Lt), "clt"},
                {static_cast<int>(RelOpKind::Gt), "cgt"},
                {static_cast<int>(RelOpKind::Leq), "cle"},
                {static_cast<int>(RelOpKind::Geq), "cge"}
            };

            const auto it = relOpsMap.find(static_cast<int>(node.getRelOp()));
            if (it != relOpsMap.end())
            {
                emitEvalRel(node, targetReg, it->second);
                return;
            }
            break;
        }

        case ASTNodeType::RelExpr:
        {
            const auto children = node.getChildren();
            if (children.size() == 3 && children[0] != nullptr && children[1] != nullptr && children[2] != nullptr)
            {
                ASTNode *lhs = nullptr;
                ASTNode *rhs = nullptr;
                ASTNode *opNode = nullptr;

                if (children[1]->getType() == ASTNodeType::RelOp)
                {
                    lhs = children[0];
                    rhs = children[2];
                    opNode = children[1];
                }
                else if (children[2]->getType() == ASTNodeType::RelOp)
                {
                    lhs = children[0];
                    rhs = children[1];
                    opNode = children[2];
                }

                if (lhs != nullptr && rhs != nullptr && opNode != nullptr)
                {
                    std::string instr;
                    switch (opNode->getRelOp())
                    {
                        case RelOpKind::Eq: instr = "ceq"; break;
                        case RelOpKind::NotEq: instr = "cne"; break;
                        case RelOpKind::Lt: instr = "clt"; break;
                        case RelOpKind::Gt: instr = "cgt"; break;
                        case RelOpKind::Leq: instr = "cle"; break;
                        case RelOpKind::Geq: instr = "cge"; break;
                        default: instr.clear(); break;
                    }

                    if (!instr.empty())
                    {
                        emitEvalExpr(*lhs, "r1");
                        emitText("          subi r11,r11,8");
                        emitText("          sw   0(r11),r1");
                        emitText("          sw   4(r11),r12");
                        emitEvalExpr(*rhs, "r2");
                        emitText("          add  r3,r12,r0");
                        emitText("          lw   r1,0(r11)");
                        emitText("          lw   r12,4(r11)");
                        emitText("          addi r11,r11,8");

                        const bool lhsIsFloat = isFloatExpr(*lhs);
                        const bool rhsIsFloat = isFloatExpr(*rhs);
                        if (lhsIsFloat || rhsIsFloat)
                        {
                            if (!lhsIsFloat)
                            {
                                emitText("          addi r12,r0,0");
                            }
                            if (!rhsIsFloat)
                            {
                                emitText("          addi r3,r0,0");
                            }

                            builtinEmitter_.markUsed<BuiltinKind::FloatCmp64>();
                            emitText("          jl   r15,float_cmp64");

                            if (instr == "ceq")
                            {
                                emitText(std::format("          ceqi {},r13,0", targetReg));
                            }
                            else if (instr == "cne")
                            {
                                emitText(std::format("          cnei {},r13,0", targetReg));
                            }
                            else if (instr == "clt")
                            {
                                emitText(std::format("          clti {},r13,0", targetReg));
                            }
                            else if (instr == "cgt")
                            {
                                emitText(std::format("          cgti {},r13,0", targetReg));
                            }
                            else if (instr == "cle")
                            {
                                emitText(std::format("          clei {},r13,0", targetReg));
                            }
                            else if (instr == "cge")
                            {
                                emitText(std::format("          cgei {},r13,0", targetReg));
                            }
                            return;
                        }

                        emitText(std::format("          {}  {},r1,r2", instr, targetReg));
                        return;
                    }
                }
            }
            break;
        }

        case ASTNodeType::Not:
        {
            const auto children = node.getChildren();
            if (!children.empty() && children[0] != nullptr)
            {
                emitIntentComment(std::format("Evaluate {}", codegen::exprtext::describeExpr(node)));
                emitEvalExpr(*children[0], targetReg);
                emitText(std::format("          ceqi {},{},0", targetReg, targetReg));
                return;
            }
            break;
        }

        case ASTNodeType::Sign:
        {
            const auto children = node.getChildren();
            if (!children.empty() && children[0] != nullptr)
            {
                emitIntentComment(std::format("Evaluate {}", codegen::exprtext::describeExpr(node)));
                emitEvalExpr(*children[0], targetReg);
                if (node.getSign() == SignKind::Minus)
                {
                    emitText(std::format("          sub  {},r0,{}", targetReg, targetReg));
                }
                return;
            }
            break;
        }

        case ASTNodeType::Dot:
        {
            emitIntentComment(std::format("Read member value {}", codegen::exprtext::describeExpr(node)));

            const auto children = node.getChildren();
            if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
            {
                break;
            }

            ASTNode *objNode = children[0];
            ASTNode *memberNode = children[1];

            std::string objectType;
            if (!typeOfObjectExpr(*objNode, objectType))
            {
                break;
            }

            if (memberNode->getType() == ASTNodeType::FCall)
            {
                ASTNode *methodId = nullptr;
                ASTNode *argList = nullptr;
                for (ASTNode *callChild : ast::childrenOf(*memberNode))
                {
                    if (callChild->getType() == ASTNodeType::Id)
                    {
                        methodId = callChild;
                    }
                    else if (callChild->getType() == ASTNodeType::AParams)
                    {
                        argList = callChild;
                    }
                }

                if (methodId == nullptr)
                {
                    break;
                }

                std::vector<ASTNode *> argNodes;
                bool haveReceiver = false;
                std::string receiverTmp;
                std::string receiverType;
                if (addressOfObjectExpr(*objNode, "r1", receiverType))
                {
                    receiverTmp = allocTemp();
                    emitText(std::format("          sw   {}(r0),r1", receiverTmp));
                    haveReceiver = true;
                }
                if (argList != nullptr)
                {
                    for (ASTNode *arg : ast::childrenOf(*argList))
                    {
                        if (arg != nullptr)
                        {
                            argNodes.push_back(arg);
                        }
                    }
                }

                std::string label;
                const FunctionEntry *selectedMethod = resolveFunctionCall(methodId->getData(), argList, objectType);
                if (selectedMethod != nullptr)
                {
                    const std::string sig = functionSignatureKey(*selectedMethod);
                    if (auto owner = resolveMethodOwnerBySignature(objectType, methodId->getData(), sig); owner.has_value())
                    {
                        label = functionLabel(*owner, *selectedMethod);
                    }
                }

                if (label.empty())
                {
                    label = sanitizeLabel(std::format("{}_{}", objectType, methodId->getData()));
                }

                std::vector<size_t> argSlotBytes(argNodes.size(), 4);
                for (size_t i = 0; i < argNodes.size(); ++i)
                {
                    if (selectedMethod != nullptr && i < selectedMethod->parameters.size())
                    {
                        const ParameterEntry &param = selectedMethod->parameters[i];
                        if (param.type == "float" && param.dimensions.empty())
                        {
                            argSlotBytes[i] = 8;
                        }
                    }
                }

                for (size_t i = 0; i < argNodes.size(); ++i)
                {
                    ASTNode *arg = argNodes[i];
                    bool handled = false;
                    if (arg->getType() == ASTNodeType::Id)
                    {
                        if (const VariableInfo *var = tryResolveVariable(arg->getData());
                            var != nullptr && (!var->dimensions.empty() || !isScalarType(var->type)))
                        {
                            if (var->isArrayReference)
                            {
                                emitLoadSymbol("r1", var->label);
                            }
                            else
                            {
                                emitAddressOf("r1", var->label);
                            }
                            handled = true;
                        }
                    }

                    if (!handled)
                    {
                        emitEvalExpr(*arg, "r1");

                        const bool isStableObjectStorageRef =
                            arg->getType() == ASTNodeType::Id ||
                            arg->getType() == ASTNodeType::DataMember ||
                            (arg->getType() == ASTNodeType::Dot &&
                             [&]() -> bool
                             {
                                 const auto dotChildren = arg->getChildren();
                                 return dotChildren.size() >= 2 && dotChildren[1] != nullptr && dotChildren[1]->getType() != ASTNodeType::FCall;
                             }());

                        if (!isStableObjectStorageRef && isObjectExpr(*arg))
                        {
                            std::string argObjectType;
                            if (typeOfObjectExpr(*arg, argObjectType) && !argObjectType.empty())
                            {
                                const std::string stableTmp = allocTempBytes(elementSizeOfType(argObjectType));
                                emitAddressOf("r2", stableTmp);
                                emitCopyWords("r2", "r1", elementSizeOfType(argObjectType));
                                emitText("          add  r1,r2,r0");
                            }
                        }
                    }

                    if (argSlotBytes[i] == 8)
                    {
                        if (isFloatExpr(*arg))
                        {
                            emitText("          add  r2,r12,r0");
                        }
                        else
                        {
                            emitText("          clti r2,r1,0");
                            emitText("          sub  r2,r0,r2");
                        }
                        emitText("          subi r11,r11,4");
                        emitText("          sw   0(r11),r1");
                        emitText("          subi r11,r11,4");
                        emitText("          sw   0(r11),r2");
                    }
                    else
                    {
                        emitText("          subi r11,r11,4");
                        emitText("          sw   0(r11),r1");
                    }
                }

                emitText(std::format("          subi r14,r14,{}", CALL_FRAME_SIZE));
                size_t argOffset = 8;
                if (haveReceiver)
                {
                    emitText(std::format("          lw   r1,{}(r0)", receiverTmp));
                    emitText(std::format("          sw   -{}(r14),r1", argOffset));
                    argOffset += 4;
                }
                std::vector<size_t> argWriteOffsets(argNodes.size(), 0);
                size_t writeOffset = argOffset;
                for (size_t i = 0; i < argNodes.size(); ++i)
                {
                    argWriteOffsets[i] = writeOffset;
                    writeOffset += argSlotBytes[i];
                }

                for (size_t i = argNodes.size(); i-- > 0;)
                {
                    const size_t slotBytes = argSlotBytes[i];
                    const size_t slotOffset = argWriteOffsets[i];
                    if (slotBytes == 8)
                    {
                        emitText("          lw   r2,0(r11)");
                        emitText("          addi r11,r11,4");
                        emitText("          lw   r1,0(r11)");
                        emitText("          addi r11,r11,4");
                        emitText(std::format("          sw   -{}(r14),r1", slotOffset));
                        emitText(std::format("          sw   -{}(r14),r2", slotOffset + 4));
                    }
                    else
                    {
                        emitText("          lw   r1,0(r11)");
                        emitText("          addi r11,r11,4");
                        emitText(std::format("          sw   -{}(r14),r1", slotOffset));
                    }
                }

                bool handledDynamic = false;
                if (haveReceiver && !objectType.empty())
                {
                    emitText(std::format("          lw   r1,{}(r0)", receiverTmp));
                    if (selectedMethod != nullptr)
                    {
                        handledDynamic = emitDynamicMethodCall(objectType,
                                                              methodId->getData(),
                                                              *selectedMethod,
                                                              "r1",
                                                              targetReg);
                    }
                }

                if (!handledDynamic)
                {
                    emitText(std::format("          jl   r15,{}", label));
                    emitText(std::format("          add  {},r13,r0", targetReg));
                }

                if (selectedMethod == nullptr || selectedMethod->returnType != "float")
                {
                    emitText(std::format("          clti r12,{},0", targetReg));
                    emitText("          sub  r12,r0,r12");
                }

                emitText(std::format("          addi r14,r14,{}", CALL_FRAME_SIZE));
                return;
            }

            if (memberNode->getType() == ASTNodeType::Id)
            {
                auto offset = memberOffset(objectType, memberNode->getData());
                const SymbolEntry *member = memberEntry(objectType, memberNode->getData());
                if (!offset.has_value())
                {
                    break;
                }

                if (!addressOfObjectExpr(*objNode, targetReg, objectType))
                {
                    break;
                }

                if (offset.value() > 0)
                {
                    const std::string offsetStr = std::to_string(offset.value());
                    emitText("          addi " + std::string(targetReg) + "," + std::string(targetReg) + "," + offsetStr);
                }

                if (member != nullptr && !member->isArray && !isScalarType(member->type))
                {
                    return;
                }

                if (member != nullptr && member->type == "float")
                {
                    emitText(std::format("          lw   r12,4({})", targetReg));
                }
                else
                {
                    emitText(std::format("          lw   {},0({})", targetReg, targetReg));
                    emitText(std::format("          clti r12,{},0", targetReg));
                    emitText("          sub  r12,r0,r12");
                    return;
                }

                emitText(std::format("          lw   {},0({})", targetReg, targetReg));
                return;
            }

            if (memberNode->getType() == ASTNodeType::DataMember)
            {
                const auto memberChildren = memberNode->getChildren();
                if (memberChildren.size() < 2 || memberChildren[0] == nullptr || memberChildren[1] == nullptr
                    || memberChildren[0]->getType() != ASTNodeType::Id || memberChildren[1]->getType() != ASTNodeType::IndexList)
                {
                    break;
                }

                if (!addressOfObjectExpr(*objNode, "r6", objectType))
                {
                    break;
                }

                auto baseOffset = memberOffset(objectType, memberChildren[0]->getData());
                const SymbolEntry *member = memberEntry(objectType, memberChildren[0]->getData());
                if (!baseOffset.has_value() || member == nullptr)
                {
                    break;
                }

                if (baseOffset.value() > 0)
                {
                    emitText(std::format("          addi r6,r6,{}", baseOffset.value()));
                }

                std::vector<int> dims;
                for (int d : member->dimensions)
                {
                    dims.push_back(d);
                }
                if (!linearizedArrayIndex(*memberChildren[1], dims, "r2"))
                {
                    break;
                }

                const size_t elemSize = elementSizeOfType(member->type);
                emitText(std::format("          muli r2,r2,{}", elemSize));
                emitText("          add  r6,r6,r2");

                if (!isScalarType(member->type))
                {
                    emitText(std::format("          add  {},r6,r0", targetReg));
                    return;
                }

                emitText(std::format("          lw   {},0(r6)", targetReg));
                if (member->type == "float")
                {
                    emitText("          lw   r12,4(r6)");
                }
                else
                {
                    emitText(std::format("          clti r12,{},0", targetReg));
                    emitText("          sub  r12,r0,r12");
                }
                return;
            }
            break;
        }

        default:
            break;
    }

    emitText(std::format("          addi {},r0,0", targetReg));
}

void CodeGenerator::emitEvalBinary(ASTNode &node, std::string_view targetReg, std::string_view opInstr)
{
    if (isFloatExpr(node))
    {
        emitEvalBinaryFloat(node, targetReg, opInstr);
        return;
    }

    const auto children = node.getChildren();
    if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
    {
        emitText(std::format("          addi {},r0,0", targetReg));
        return;
    }

    if (!(isSimpleExprNode(*children[0]) && isSimpleExprNode(*children[1])))
    {
        emitIntentComment(std::format("Evaluate: {} {} {} (store result in {})",
                                              codegen::exprtext::describeExpr(*children[0]),
                                              codegen::exprtext::opInstrToText(opInstr),
                                              codegen::exprtext::describeExpr(*children[1]),
                                              targetReg));
    }

    emitIntentComment(std::format("Push left operand {} onto expression stack", codegen::exprtext::describeExpr(*children[0])));
    emitEvalExpr(*children[0], "r1");
    emitText("          subi r11,r11,4");
    emitText("          sw   0(r11),r1");
    emitIntentComment(std::format("Evaluate right operand {} into r2", codegen::exprtext::describeExpr(*children[1])));
    emitEvalExpr(*children[1], "r2");
    emitIntentComment("Pop left operand from stack back to r1");
    emitText("          lw   r1,0(r11)");
    emitText("          addi r11,r11,4");

    if (opInstr == "div")
    {
        emitIntentComment("Division: check for division by zero");
        emitText("          ceqi r3,r2,0");
        emitText("          bnz  r3,division_by_zero");
        builtinEmitter_.markUsed<BuiltinKind::DivisionByZero>();
        emitIntentComment(std::format("Perform division: {} = {} / {}", targetReg, "r1", "r2"));
        emitText(std::format("          div  {},r1,r2", targetReg));
        emitIntentComment("Set sign flag r12 based on result");
        emitText(std::format("          clti r12,{},0", targetReg));
        emitText("          sub  r12,r0,r12");
        return;
    }

    emitIntentComment(std::format("Perform {}: {} = r1 {} r2", codegen::exprtext::opInstrToText(opInstr), targetReg, codegen::exprtext::opInstrToText(opInstr)));
    emitText(std::format("          {}  {},r1,r2", opInstr, targetReg));
    emitIntentComment("Set sign flag r12 based on result");
    emitText(std::format("          clti r12,{},0", targetReg));
    emitText("          sub  r12,r0,r12");
}

void CodeGenerator::emitEvalBinaryFloat(ASTNode &node, std::string_view targetReg, std::string_view opInstr)
{
    const auto children = node.getChildren();
    if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
    {
        emitText(std::format("          addi {},r0,0", targetReg));
        return;
    }

    if (!(isSimpleExprNode(*children[0]) && isSimpleExprNode(*children[1])))
    {
        emitIntentComment(std::format("Evaluate floating-point operation: {} {} {} (result in {})",
                                              codegen::exprtext::describeExpr(*children[0]),
                                              codegen::exprtext::opInstrToText(opInstr),
                                              codegen::exprtext::describeExpr(*children[1]),
                                              targetReg));
    }

    emitIntentComment("Push left float operand low/high words onto expression stack");
    emitEvalExpr(*children[0], "r1");
    emitText("          subi r11,r11,8");
    emitText("          sw   0(r11),r1");
    emitText("          sw   4(r11),r12");
    emitIntentComment("Evaluate right float operand into r2/r3 context");
    emitEvalExpr(*children[1], "r2");
    emitText("          add  r3,r12,r0");
    emitIntentComment("Pop left float operand back from expression stack");
    emitText("          lw   r1,0(r11)");
    emitText("          lw   r12,4(r11)");
    emitText("          addi r11,r11,8");

    const bool lhsIsFloat = isFloatExpr(*children[0]);
    const bool rhsIsFloat = isFloatExpr(*children[1]);
    if (!lhsIsFloat)
    {
        emitIntentComment("Left operand was int: normalize high word/sign to 0");
        emitText("          addi r12,r0,0");
    }
    if (!rhsIsFloat)
    {
        emitIntentComment("Right operand was int: normalize high word/sign to 0");
        emitText("          addi r3,r0,0");
    }

    if (opInstr == "add")
    {
        emitIntentComment("Call float_add64 helper and copy return value from r13");
        builtinEmitter_.markUsed<BuiltinKind::FloatAdd64>();
        emitText("          jl   r15,float_add64");
        emitText(std::format("          add  {},r13,r0", targetReg));
        return;
    }

    if (opInstr == "sub")
    {
        emitIntentComment("Call float_sub64 helper and copy return value from r13");
        builtinEmitter_.markUsed<BuiltinKind::FloatAdd64>();
        builtinEmitter_.markUsed<BuiltinKind::FloatSub64>();
        emitText("          jl   r15,float_sub64");
        emitText(std::format("          add  {},r13,r0", targetReg));
        return;
    }

    if (opInstr == "mul")
    {
        emitIntentComment("Call float_mul64 helper and copy return value from r13");
        builtinEmitter_.markUsed<BuiltinKind::FloatMul64>();
        emitText("          jl   r15,float_mul64");
        emitText(std::format("          add  {},r13,r0", targetReg));
        return;
    }

    if (opInstr == "div")
    {
        emitIntentComment("Call float_div64 helper (includes divide-by-zero guard)");
        builtinEmitter_.markUsed<BuiltinKind::FloatDiv64>();
        builtinEmitter_.markUsed<BuiltinKind::DivisionByZero>();
        emitText("          jl   r15,float_div64");
        emitText(std::format("          add  {},r13,r0", targetReg));
        return;
    }

    emitText(std::format("          addi {},r0,0", targetReg));
    emitText("          addi r12,r0,0");
}

void CodeGenerator::emitEvalRel(ASTNode &node, std::string_view targetReg, std::string_view opInstr)
{
    const auto children = node.getChildren();
    if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
    {
        emitText(std::format("          addi {},r0,0", targetReg));
        return;
    }

    if (!(isSimpleExprNode(*children[0]) && isSimpleExprNode(*children[1])))
    {
        emitIntentComment(std::format("Comparison: {} {} {} ? (result in {} as 1 true / 0 false)",
                                              codegen::exprtext::describeExpr(*children[1]),
                                              codegen::exprtext::opInstrToText(opInstr),
                                              codegen::exprtext::describeExpr(*children[0]),
                                              targetReg));
    }

    emitIntentComment("Push right operand + sign onto stack for comparison");
    emitEvalExpr(*children[1], "r1");
    emitText("          subi r11,r11,8");
    emitText("          sw   0(r11),r1");
    emitText("          sw   4(r11),r12");
    emitIntentComment("Evaluate left operand for comparison");
    emitEvalExpr(*children[0], "r2");
    emitText("          add  r3,r12,r0");
    emitIntentComment("Pop right operand values from stack to r1/r12");
    emitText("          lw   r1,0(r11)");
    emitText("          lw   r12,4(r11)");
    emitText("          addi r11,r11,8");

    const bool rhsIsFloat = isFloatExpr(*children[1]);
    const bool lhsIsFloat = isFloatExpr(*children[0]);
    if (rhsIsFloat || lhsIsFloat)
    {
        if (!rhsIsFloat)
        {
            emitIntentComment("Right operand is integer, clear sign for float comparison");
            emitText("          addi r12,r0,0");
        }
        if (!lhsIsFloat)
        {
            emitIntentComment("Left operand is integer, clear sign for float comparison");
            emitText("          addi r3,r0,0");
        }

        emitIntentComment("Call floating-point comparison function");
        builtinEmitter_.markUsed<BuiltinKind::FloatCmp64>();
        emitText("          jl   r15,float_cmp64");

        emitIntentComment(std::format("Extract comparison result from r13 and apply {} operator", codegen::exprtext::opInstrToText(opInstr)));
        if (opInstr == "ceq")
        {
            emitText(std::format("          ceqi {},r13,0", targetReg));
        }
        else if (opInstr == "cne")
        {
            emitText(std::format("          cnei {},r13,0", targetReg));
        }
        else if (opInstr == "clt")
        {
            emitText(std::format("          clti {},r13,0", targetReg));
        }
        else if (opInstr == "cgt")
        {
            emitText(std::format("          cgti {},r13,0", targetReg));
        }
        else if (opInstr == "cle")
        {
            emitText(std::format("          clei {},r13,0", targetReg));
        }
        else if (opInstr == "cge")
        {
            emitText(std::format("          cgei {},r13,0", targetReg));
        }
        return;
    }

    emitText(std::format("          {}  {},r1,r2", opInstr, targetReg));
}

auto CodeGenerator::isAddressExpr(std::string_view label) -> bool
{
    return label.find('(') != std::string_view::npos && label.find(')') != std::string_view::npos;
}

void CodeGenerator::emitLoadSymbol(std::string_view targetReg, std::string_view label)
{
    if (isAddressExpr(label))
    {
        emitText(std::format("          lw   {},{}", targetReg, label));
        return;
    }

    emitText(std::format("          lw   {},{}(r0)", targetReg, label));
}

void CodeGenerator::emitStoreSymbol(std::string_view label, std::string_view sourceReg)
{
    if (isAddressExpr(label))
    {
        emitText(std::format("          sw   {},{}", label, sourceReg));
        return;
    }

    emitText(std::format("          sw   {}(r0),{}", label, sourceReg));
}

void CodeGenerator::emitAddressOf(std::string_view targetReg, std::string_view label)
{
    if (!isAddressExpr(label))
    {
        emitText(std::format("          addi {},r0,{}", targetReg, label));
        return;
    }

    const size_t open = label.find('(');
    const size_t close = label.find(')', open + 1);
    if (open == std::string_view::npos || close == std::string_view::npos || close <= open + 1)
    {
        emitText(std::format("          addi {},r0,0", targetReg));
        return;
    }

    const std::string_view offset = label.substr(0, open);
    const std::string_view base = label.substr(open + 1, close - open - 1);
    emitText(std::format("          addi {},{},{}", targetReg, base, offset));
}

auto CodeGenerator::memberEntry(std::string_view className, std::string_view memberName) const -> const SymbolEntry *
{
    const ClassEntry *classInfo = symbolTable_.lookupClass(className);
    if (classInfo == nullptr)
    {
        return nullptr;
    }

    std::unordered_set<std::string_view> visited;
    std::function<const SymbolEntry *(const ClassEntry *)> findMember = [&](const ClassEntry *cls) -> const SymbolEntry *
    {
        if (cls == nullptr || visited.contains(cls->name))
        {
            return nullptr;
        }
        visited.insert(cls->name);

        if (auto it = cls->members.find(memberName); it != cls->members.end())
        {
            return (*it).second;
        }

        for (std::string_view parentName : cls->inherits)
        {
            const ClassEntry *parent = symbolTable_.lookupClass(parentName);
            if (const SymbolEntry *entry = findMember(parent); entry != nullptr)
            {
                return entry;
            }
        }

        return nullptr;
    };

    return findMember(classInfo);
}

auto CodeGenerator::typeOfObjectExpr(ASTNode &node, std::string &outType) const -> bool
{
    outType.clear();

    if (node.getType() == ASTNodeType::Id)
    {
        if (const VariableInfo *var = tryResolveVariable(node.getData()); var != nullptr)
        {
            outType = var->type;
            return true;
        }

        const std::string_view ownerClass = currentOwnerClass();
        if (!ownerClass.empty())
        {
            if (const SymbolEntry *member = tryResolveClassMember(ownerClass, node.getData()); member != nullptr)
            {
                outType = std::string(member->type);
                return true;
            }
        }
        return false;
    }

    if (node.getType() == ASTNodeType::DataMember)
    {
        const auto children = node.getChildren();
        if (children.size() >= 1 && children[0] != nullptr && children[0]->getType() == ASTNodeType::Id)
        {
            if (const VariableInfo *var = tryResolveVariable(children[0]->getData()); var != nullptr)
            {
                outType = var->type;
                return true;
            }

            const std::string_view ownerClass = currentOwnerClass();
            if (!ownerClass.empty())
            {
                if (const SymbolEntry *member = tryResolveClassMember(ownerClass, children[0]->getData()); member != nullptr)
                {
                    outType = std::string(member->type);
                    return true;
                }
            }
        }
        return false;
    }

    if (node.getType() == ASTNodeType::Dot)
    {
        const auto children = node.getChildren();
        if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
        {
            return false;
        }

        std::string baseType;
        if (!typeOfObjectExpr(*children[0], baseType))
        {
            return false;
        }

        if (children[1]->getType() == ASTNodeType::Id)
        {
            if (const SymbolEntry *member = memberEntry(baseType, children[1]->getData()); member != nullptr)
            {
                outType = std::string(member->type);
                return true;
            }
            return false;
        }

        if (children[1]->getType() == ASTNodeType::DataMember)
        {
            const auto dmChildren = children[1]->getChildren();
            if (dmChildren.size() >= 1 && dmChildren[0] != nullptr && dmChildren[0]->getType() == ASTNodeType::Id)
            {
                if (const SymbolEntry *member = memberEntry(baseType, dmChildren[0]->getData()); member != nullptr)
                {
                    outType = std::string(member->type);
                    return true;
                }
            }
        }

        if (children[1]->getType() == ASTNodeType::FCall)
        {
            ASTNode *methodId = nullptr;
            ASTNode *argList = nullptr;
            for (ASTNode *callChild : ast::childrenOf(*children[1]))
            {
                if (callChild->getType() == ASTNodeType::Id)
                {
                    methodId = callChild;
                }
                else if (callChild->getType() == ASTNodeType::AParams)
                {
                    argList = callChild;
                }
            }

            if (methodId == nullptr)
            {
                return false;
            }

            if (const FunctionEntry *fn = resolveFunctionCall(methodId->getData(), argList, baseType); fn != nullptr)
            {
                outType = std::string(fn->returnType);
                return true;
            }
        }
    }

    if (node.getType() == ASTNodeType::FCall)
    {
        ASTNode *idNode = nullptr;
        ASTNode *dotNode = nullptr;
        ASTNode *argList = nullptr;

        for (ASTNode *child : ast::childrenOf(node))
        {
            if (child->getType() == ASTNodeType::Id)
            {
                idNode = child;
            }
            else if (child->getType() == ASTNodeType::Dot)
            {
                dotNode = child;
            }
            else if (child->getType() == ASTNodeType::AParams)
            {
                argList = child;
            }
        }

        if (dotNode != nullptr)
        {
            const auto dotChildren = dotNode->getChildren();
            if (dotChildren.size() >= 2 && dotChildren[0] != nullptr && dotChildren[1] != nullptr
                && dotChildren[1]->getType() == ASTNodeType::Id)
            {
                std::string baseType;
                if (typeOfObjectExpr(*dotChildren[0], baseType))
                {
                    if (const FunctionEntry *fn = resolveFunctionCall(dotChildren[1]->getData(), argList, baseType); fn != nullptr)
                    {
                        outType = std::string(fn->returnType);
                        return true;
                    }
                }
            }
        }

        if (idNode != nullptr)
        {
            const std::string_view ownerClass = currentOwnerClass();
            if (!ownerClass.empty())
            {
                if (const FunctionEntry *method = resolveFunctionCall(idNode->getData(), argList, ownerClass); method != nullptr)
                {
                    outType = std::string(method->returnType);
                    return true;
                }
            }

            if (const FunctionEntry *fn = resolveFunctionCall(idNode->getData(), argList); fn != nullptr)
            {
                outType = std::string(fn->returnType);
                return true;
            }
        }

        return false;
    }

    const auto children = node.getChildren();
    if (children.size() == 1 && children[0] != nullptr)
    {
        return typeOfObjectExpr(*children[0], outType);
    }

    return false;
}

auto CodeGenerator::addressOfObjectExpr(ASTNode &node, std::string_view targetReg, std::string &outType) -> bool
{
    outType.clear();

    if (node.getType() == ASTNodeType::Id)
    {
        const VariableInfo *var = tryResolveVariable(node.getData());
        if (var != nullptr)
        {
            outType = var->type;
            if (var->isParameter && var->isArrayReference)
            {
                emitLoadSymbol(targetReg, var->label);
            }
            else
            {
                emitAddressOf(targetReg, var->label);
            }
            return true;
        }

        const std::string_view ownerClass = currentOwnerClass();
        if (ownerClass.empty())
        {
            return false;
        }

        const SymbolEntry *member = tryResolveClassMember(ownerClass, node.getData());
        auto offset = memberOffset(ownerClass, node.getData());
        if (member == nullptr || !offset.has_value())
        {
            return false;
        }

        emitLoadSymbol(targetReg, "-8(r14)");
        if (offset.value() > 0)
        {
            emitText(std::format("          addi {},{},{}", targetReg, targetReg, offset.value()));
        }
        outType = std::string(member->type);
        return true;
    }

    if (node.getType() == ASTNodeType::DataMember)
    {
        const auto children = node.getChildren();
        if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr
            || children[0]->getType() != ASTNodeType::Id || children[1]->getType() != ASTNodeType::IndexList)
        {
            return false;
        }

        const VariableInfo *var = tryResolveVariable(children[0]->getData());
        if (var != nullptr)
        {
            if (!linearizedArrayIndex(*children[1], var->dimensions, "r4"))
            {
                return false;
            }

            emitText(std::format("          muli r4,r4,{}", var->elementSize));
            if (var->isArrayReference)
            {
                emitLoadSymbol(targetReg, var->label);
            }
            else
            {
                emitAddressOf(targetReg, var->label);
            }
            emitText(std::format("          add  {},{},r4", targetReg, targetReg));
            outType = var->type;
            return true;
        }

        const std::string_view ownerClass = currentOwnerClass();
        if (ownerClass.empty())
        {
            return false;
        }

        const SymbolEntry *member = tryResolveClassMember(ownerClass, children[0]->getData());
        auto baseOffset = memberOffset(ownerClass, children[0]->getData());
        if (member == nullptr || !baseOffset.has_value())
        {
            return false;
        }

        std::vector<int> dims;
        dims.reserve(member->dimensions.size());
        for (int d : member->dimensions)
        {
            dims.push_back(d);
        }
        if (!linearizedArrayIndex(*children[1], dims, "r4"))
        {
            return false;
        }

        emitLoadSymbol(targetReg, "-8(r14)");
        if (baseOffset.value() > 0)
        {
            emitText(std::format("          addi {},{},{}", targetReg, targetReg, baseOffset.value()));
        }

        const size_t elemSize = elementSizeOfType(member->type);
        emitText(std::format("          muli r4,r4,{}", elemSize));
        emitText(std::format("          add  {},{},r4", targetReg, targetReg));
        outType = std::string(member->type);
        return true;
    }

    if (node.getType() == ASTNodeType::Dot)
    {
        const auto children = node.getChildren();
        if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
        {
            return false;
        }

        std::string baseType;
        if (!addressOfObjectExpr(*children[0], targetReg, baseType))
        {
            return false;
        }

        if (children[1]->getType() == ASTNodeType::Id)
        {
            auto offset = memberOffset(baseType, children[1]->getData());
            const SymbolEntry *member = memberEntry(baseType, children[1]->getData());
            if (!offset.has_value() || member == nullptr)
            {
                return false;
            }

            if (offset.value() > 0)
            {
                emitText(std::format("          addi {},{},{}", targetReg, targetReg, offset.value()));
            }
            outType = std::string(member->type);
            return true;
        }

        if (children[1]->getType() == ASTNodeType::DataMember)
        {
            const auto dmChildren = children[1]->getChildren();
            if (dmChildren.size() < 2 || dmChildren[0] == nullptr || dmChildren[1] == nullptr
                || dmChildren[0]->getType() != ASTNodeType::Id || dmChildren[1]->getType() != ASTNodeType::IndexList)
            {
                return false;
            }

            auto baseOffset = memberOffset(baseType, dmChildren[0]->getData());
            const SymbolEntry *member = memberEntry(baseType, dmChildren[0]->getData());
            if (!baseOffset.has_value() || member == nullptr)
            {
                return false;
            }

            if (baseOffset.value() > 0)
            {
                emitText(std::format("          addi {},{},{}", targetReg, targetReg, baseOffset.value()));
            }

            emitText("          subi r11,r11,4");
            emitText(std::format("          sw   0(r11),{}", targetReg));

            std::vector<int> dims;
            for (int d : member->dimensions)
            {
                dims.push_back(d);
            }
            if (!linearizedArrayIndex(*dmChildren[1], dims, "r4"))
            {
                return false;
            }

            emitText(std::format("          lw   {},0(r11)", targetReg));
            emitText("          addi r11,r11,4");

            const size_t elemSize = elementSizeOfType(member->type);
            emitText(std::format("          muli r4,r4,{}", elemSize));
            emitText(std::format("          add  {},{},r4", targetReg, targetReg));
            outType = std::string(member->type);
            return true;
        }

        return false;
    }

    return false;
}

auto CodeGenerator::tryResolveVariable(std::string_view name) const -> const VariableInfo *
{
    for (auto it = functionStack_.rbegin(); it != functionStack_.rend(); ++it)
    {
        if (auto found = it->variables.find(std::string(name)); found != it->variables.end())
        {
            return &found->second;
        }
        if (auto found = it->parameters.find(std::string(name)); found != it->parameters.end())
        {
            return &found->second;
        }
    }
    return nullptr;
}

auto CodeGenerator::currentOwnerClass() const -> std::string_view
{
    if (functionStack_.empty())
    {
        return {};
    }
    return functionStack_.back().ownerClass;
}

auto CodeGenerator::tryResolveClassMember(std::string_view className, std::string_view memberName) const -> const SymbolEntry *
{
    return memberEntry(className, memberName);
}

auto CodeGenerator::elementSizeOfType(std::string_view typeName) const -> size_t
{
    if (typeName == "integer")
    {
        return 4;
    }

    if (typeName == "float")
    {
        return 8;
    }

    std::unordered_set<std::string_view> visited;
    const size_t size = classSize(typeName, visited);
    return size == 0 ? 4 : size;
}

auto CodeGenerator::classSize(std::string_view className, std::unordered_set<std::string_view> &visited) const -> size_t
{
    if (visited.contains(className))
    {
        return 0;
    }

    const ClassEntry *classInfo = symbolTable_.lookupClass(className);
    if (classInfo == nullptr)
    {
        return 0;
    }

    std::vector<const SymbolEntry *> orderedMembers;
    collectClassLayoutMembers(classInfo, visited, orderedMembers);

    size_t size = 0;
    for (const SymbolEntry *member : orderedMembers)
    {
        if (member == nullptr)
        {
            continue;
        }

        const size_t elemSize = elementSizeOfType(member->type);
        size_t elems = 1;
        if (member->isArray)
        {
            for (int dim : member->dimensions)
            {
                if (dim > 0)
                {
                    elems *= static_cast<size_t>(dim);
                }
            }
        }

        size += elemSize * elems;
    }

    return size + 4;
}

auto CodeGenerator::arrayElementCount(const std::vector<int> &dimensions) -> size_t
{
    if (dimensions.empty())
    {
        return 1;
    }

    size_t count = 1;
    for (int d : dimensions)
    {
        if (d > 0)
        {
            count *= static_cast<size_t>(d);
        }
    }
    return std::max<size_t>(1, count);
}

auto CodeGenerator::isFloatExpr(ASTNode &node) const -> bool
{
    switch (node.getType())
    {
        case ASTNodeType::FloatLit:
            return true;

        case ASTNodeType::Id:
        {
            const VariableInfo *var = tryResolveVariable(node.getData());
            if (var != nullptr)
            {
                return var->type == "float";
            }

            const std::string_view ownerClass = currentOwnerClass();
            if (!ownerClass.empty())
            {
                if (const SymbolEntry *member = tryResolveClassMember(ownerClass, node.getData()); member != nullptr)
                {
                    return member->type == "float";
                }
            }

            return false;
        }

        case ASTNodeType::DataMember:
        {
            std::string resolvedType;
            return typeOfObjectExpr(node, resolvedType) && resolvedType == "float";
        }

        case ASTNodeType::Dot:
        {
            std::string resolvedType;
            return typeOfObjectExpr(node, resolvedType) && resolvedType == "float";
        }

        case ASTNodeType::FCall:
        {
            ASTNode *idNode = nullptr;
            ASTNode *dotNode = nullptr;
            ASTNode *argList = nullptr;
            for (ASTNode *child : ast::childrenOf(node))
            {
                if (child->getType() == ASTNodeType::Id)
                {
                    idNode = child;
                }
                else if (child->getType() == ASTNodeType::Dot)
                {
                    dotNode = child;
                }
                else if (child->getType() == ASTNodeType::AParams)
                {
                    argList = child;
                }
            }

            if (dotNode != nullptr)
            {
                const auto dotChildren = dotNode->getChildren();
                if (dotChildren.size() >= 2 && dotChildren[0] != nullptr && dotChildren[1] != nullptr
                    && dotChildren[1]->getType() == ASTNodeType::Id)
                {
                    std::string receiverType;
                    if (typeOfObjectExpr(*dotChildren[0], receiverType))
                    {
                        if (const FunctionEntry *fn = resolveFunctionCall(dotChildren[1]->getData(), argList, receiverType); fn != nullptr)
                        {
                            return fn->returnType == "float";
                        }
                    }
                }
            }

            if (idNode != nullptr)
            {
                const std::string_view ownerClass = currentOwnerClass();
                if (!ownerClass.empty())
                {
                    if (const FunctionEntry *method = resolveFunctionCall(idNode->getData(), argList, ownerClass); method != nullptr)
                    {
                        return method->returnType == "float";
                    }
                }

                if (const FunctionEntry *fn = resolveFunctionCall(idNode->getData(), argList); fn != nullptr)
                {
                    return fn->returnType == "float";
                }
            }

            return false;
        }

        case ASTNodeType::AddOp:
        case ASTNodeType::MultOp:
        case ASTNodeType::RelOp:
        case ASTNodeType::RelExpr:
        case ASTNodeType::Sign:
        case ASTNodeType::Not:
        {
            return std::ranges::any_of(node.getChildren(), [this](ASTNode *child)
            -> bool {
                return child != nullptr && isFloatExpr(*child);
            });
        }

        default:
            return false;
    }
}

auto CodeGenerator::isObjectExpr(ASTNode &node) const -> bool
{
    std::string resolvedType;
    return typeOfObjectExpr(node, resolvedType) && !isScalarType(resolvedType);
}

auto CodeGenerator::isScalarType(std::string_view typeName) -> bool
{
    return typeName == "integer" || typeName == "float";
}

auto CodeGenerator::memberOffset(std::string_view className, std::string_view memberName) const -> std::optional<size_t>
{
    const std::string cacheKey = std::format("{}|{}", className, memberName);
    if (auto it = memberOffsetCache_.find(cacheKey); it != memberOffsetCache_.end())
    {
        return it->second;
    }

    const ClassEntry *classInfo = symbolTable_.lookupClass(className);
    if (classInfo == nullptr)
    {
        memberOffsetCache_.emplace(cacheKey, std::nullopt);
        return std::nullopt;
    }

    std::unordered_set<std::string_view> visited;
    std::vector<const SymbolEntry *> orderedMembers;
    collectClassLayoutMembers(classInfo, visited, orderedMembers);

    size_t offset = 4;
    for (const SymbolEntry *member : orderedMembers)
    {
        if (member == nullptr)
        {
            continue;
        }

        if (member->name == memberName)
        {
            memberOffsetCache_.emplace(cacheKey, offset);
            return offset;
        }

        const size_t elemSize = elementSizeOfType(member->type);
        size_t elems = 1;
        if (member->isArray)
        {
            for (int dim : member->dimensions)
            {
                if (dim > 0)
                {
                    elems *= static_cast<size_t>(dim);
                }
            }
        }
        offset += elemSize * elems;
    }

    memberOffsetCache_.emplace(cacheKey, std::nullopt);
    return std::nullopt;
}

void CodeGenerator::collectClassLayoutMembers(const ClassEntry *classInfo,
                                              std::unordered_set<std::string_view> &visited,
                                              std::vector<const SymbolEntry *> &outMembers) const
{
    if (classInfo == nullptr || visited.contains(classInfo->name))
    {
        return;
    }
    visited.insert(classInfo->name);

    for (std::string_view base : classInfo->inherits)
    {
        collectClassLayoutMembers(symbolTable_.lookupClass(base), visited, outMembers);
    }

    std::vector<const SymbolEntry *> ownMembers;
    ownMembers.reserve(classInfo->members.size());
    for (const auto &[_, member] : classInfo->members)
    {
        if (member != nullptr)
        {
            ownMembers.push_back(member);
        }
    }

    std::ranges::sort(ownMembers,
                      [](const SymbolEntry *lhs, const SymbolEntry *rhs)
                      {
                          if (lhs->line != rhs->line)
                          {
                              return lhs->line < rhs->line;
                          }
                          if (lhs->column != rhs->column)
                          {
                              return lhs->column < rhs->column;
                          }
                          return lhs->name < rhs->name;
                      });

    outMembers.insert(outMembers.end(), ownMembers.begin(), ownMembers.end());
}

auto CodeGenerator::methodOwner(std::string_view className, std::string_view methodName) const -> std::optional<std::string>
{
    std::unordered_set<std::string_view> visited;

    std::function<std::optional<std::string>(const ClassEntry *)> findOwner = [&](const ClassEntry *cls) -> std::optional<std::string>
    {
        if (cls == nullptr || visited.contains(cls->name))
        {
            return std::nullopt;
        }
        visited.insert(cls->name);

        if (cls->methods.contains(methodName))
        {
            return std::string(cls->name);
        }

        for (std::string_view parentName : cls->inherits)
        {
            const ClassEntry *parent = symbolTable_.lookupClass(parentName);
            if (auto owner = findOwner(parent); owner.has_value())
            {
                return owner;
            }
        }

        return std::nullopt;
    };

    const ClassEntry *start = symbolTable_.lookupClass(className);
    return findOwner(start);
}

auto CodeGenerator::classInheritsFrom(std::string_view candidateClass, std::string_view baseClass) const -> bool
{
    if (candidateClass == baseClass)
    {
        return true;
    }

    const ClassEntry *candidateInfo = symbolTable_.lookupClass(candidateClass);
    if (candidateInfo == nullptr)
    {
        return false;
    }

    return std::ranges::any_of(candidateInfo->inherits, [this, baseClass](std::string_view parent)
    {
        return parent == baseClass || classInheritsFrom(parent, baseClass);
    });
}

auto CodeGenerator::isAssignableType(std::string_view expectedType, std::string_view actualType) const -> bool
{
    if (expectedType == actualType)
    {
        return true;
    }

    if (isScalarType(expectedType) || isScalarType(actualType))
    {
        return false;
    }

    return classInheritsFrom(actualType, expectedType);
}

auto CodeGenerator::functionSignatureKey(const FunctionEntry &entry) -> std::string
{
    auto typeToken = [&](std::string_view typeName) -> std::string
    {
        if (typeName == "integer")
        {
            return "i";
        }
        if (typeName == "float")
        {
            return "f";
        }
        return std::format("o{}", sanitizeLabel(typeName));
    };

    std::string sig;
    for (size_t i = 0; i < entry.parameters.size(); ++i)
    {
        if (!sig.empty())
        {
            sig += "_";
        }

        const ParameterEntry &param = entry.parameters[i];
        sig += typeToken(param.type);
        if (!param.dimensions.empty())
        {
            sig += std::format("a{}", param.dimensions.size());
        }
    }

    if (sig.empty())
    {
        sig = "v";
    }

    return sig;
}

auto CodeGenerator::functionLabel(std::string_view ownerClass, const FunctionEntry &entry) -> std::string
{
    return functionLabel(ownerClass, entry.name, entry.parameters);
}

auto CodeGenerator::functionLabel(std::string_view ownerClass,
                                  std::string_view callableName,
                                  std::span<const ParameterEntry> parameters) -> std::string
{
        std::string_view normalizedName = callableName;
        if (const size_t sep = callableName.rfind("::"); sep != std::string_view::npos)
        {
            normalizedName = callableName.substr(sep + 2);
        }

    auto typeToken = [&](std::string_view typeName) -> std::string
    {
        if (typeName == "integer")
        {
            return "i";
        }
        if (typeName == "float")
        {
            return "f";
        }
        return std::format("o{}", sanitizeLabel(typeName));
    };

    std::string sig;
    for (const ParameterEntry &param : parameters)
    {
        if (!sig.empty())
        {
            sig += "_";
        }
        sig += typeToken(param.type);
        if (!param.dimensions.empty())
        {
            sig += std::format("a{}", param.dimensions.size());
        }
    }

    if (sig.empty())
    {
        sig = "v";
    }

    if (!ownerClass.empty())
    {
        return sanitizeLabel(std::format("{}_{}__{}", ownerClass, normalizedName, sig));
    }

    return sanitizeLabel(std::format("{}__{}", normalizedName, sig));
}

auto CodeGenerator::inferExprType(ASTNode &node) const -> ResolvedType
{
    ResolvedType out{};

    switch (node.getType())
    {
        case ASTNodeType::IntLit:
            out.baseType = "integer";
            out.valid = true;
            return out;

        case ASTNodeType::FloatLit:
            out.baseType = "float";
            out.valid = true;
            return out;

        case ASTNodeType::Id:
        {
            const VariableInfo *var = tryResolveVariable(node.getData());
            if (var == nullptr)
            {
                return out;
            }
            out.baseType = var->type;
            out.dimensions = var->dimensions;
            out.valid = true;
            return out;
        }

        case ASTNodeType::DataMember:
        {
            const auto children = node.getChildren();
            if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
            {
                return out;
            }

            if (children[0]->getType() == ASTNodeType::Id)
            {
                if (const VariableInfo *var = tryResolveVariable(children[0]->getData()); var != nullptr)
                {
                    out.baseType = var->type;
                    out.valid = true;
                    return out;
                }
            }

            return out;
        }

        case ASTNodeType::Dot:
        {
            const auto children = node.getChildren();
            if (children.size() < 2 || children[0] == nullptr || children[1] == nullptr)
            {
                return out;
            }

            std::string objectType;
            if (!typeOfObjectExpr(*children[0], objectType) || objectType.empty())
            {
                return out;
            }

            if (children[1]->getType() == ASTNodeType::Id)
            {
                if (const SymbolEntry *member = memberEntry(objectType, children[1]->getData()); member != nullptr)
                {
                    out.baseType = std::string(member->type);
                    out.dimensions = std::vector<int>(member->dimensions.begin(), member->dimensions.end());
                    out.valid = true;
                    return out;
                }
            }

            if (children[1]->getType() == ASTNodeType::DataMember)
            {
                const auto dmChildren = children[1]->getChildren();
                if (dmChildren.size() >= 1 && dmChildren[0] != nullptr && dmChildren[0]->getType() == ASTNodeType::Id)
                {
                    if (const SymbolEntry *member = memberEntry(objectType, dmChildren[0]->getData()); member != nullptr)
                    {
                        out.baseType = std::string(member->type);
                        out.valid = true;
                        return out;
                    }
                }
            }

            if (children[1]->getType() == ASTNodeType::FCall)
            {
                ASTNode *methodId = nullptr;
                ASTNode *argList = nullptr;
                for (ASTNode *callChild : ast::childrenOf(*children[1]))
                {
                    if (callChild->getType() == ASTNodeType::Id)
                    {
                        methodId = callChild;
                    }
                    else if (callChild->getType() == ASTNodeType::AParams)
                    {
                        argList = callChild;
                    }
                }

                if (methodId != nullptr)
                {
                    if (const FunctionEntry *fn = resolveFunctionCall(methodId->getData(), argList, objectType); fn != nullptr)
                    {
                        out.baseType = std::string(fn->returnType);
                        out.valid = true;
                        return out;
                    }
                }
            }

            out.baseType = objectType;
            out.valid = true;
            return out;
        }

        case ASTNodeType::FCall:
        {
            ASTNode *idNode = nullptr;
            ASTNode *dotNode = nullptr;
            ASTNode *argList = nullptr;
            for (ASTNode *child : ast::childrenOf(node))
            {
                if (child->getType() == ASTNodeType::Id)
                {
                    idNode = child;
                }
                else if (child->getType() == ASTNodeType::Dot)
                {
                    dotNode = child;
                }
                else if (child->getType() == ASTNodeType::AParams)
                {
                    argList = child;
                }
            }

            if (dotNode != nullptr)
            {
                const auto dotChildren = dotNode->getChildren();
                if (dotChildren.size() >= 2 && dotChildren[0] != nullptr && dotChildren[1] != nullptr
                    && dotChildren[1]->getType() == ASTNodeType::Id)
                {
                    std::string receiverType;
                    if (typeOfObjectExpr(*dotChildren[0], receiverType))
                    {
                        if (const FunctionEntry *fn = resolveFunctionCall(dotChildren[1]->getData(), argList, receiverType); fn != nullptr)
                        {
                            out.baseType = std::string(fn->returnType);
                            out.valid = true;
                            return out;
                        }
                    }
                }
            }

            if (idNode != nullptr)
            {
                const std::string_view ownerClass = currentOwnerClass();
                if (!ownerClass.empty())
                {
                    if (const FunctionEntry *method = resolveFunctionCall(idNode->getData(), argList, ownerClass); method != nullptr)
                    {
                        out.baseType = std::string(method->returnType);
                        out.valid = true;
                        return out;
                    }
                }

                if (const FunctionEntry *fn = resolveFunctionCall(idNode->getData(), argList); fn != nullptr)
                {
                    out.baseType = std::string(fn->returnType);
                    out.valid = true;
                    return out;
                }
            }

            return out;
        }

        case ASTNodeType::AddOp:
        case ASTNodeType::MultOp:
        case ASTNodeType::Sign:
        {
            bool hasFloat = false;
            for (ASTNode *child : node.getChildren())
            {
                if (child == nullptr)
                {
                    continue;
                }
                ResolvedType childType = inferExprType(*child);
                if (!childType.valid)
                {
                    return out;
                }
                if (childType.baseType == "float")
                {
                    hasFloat = true;
                }
            }

            out.baseType = hasFloat ? "float" : "integer";
            out.valid = true;
            return out;
        }

        case ASTNodeType::RelOp:
        case ASTNodeType::RelExpr:
        case ASTNodeType::Not:
            out.baseType = "integer";
            out.valid = true;
            return out;

        default:
            return out;
    }
}

auto CodeGenerator::callArgumentsMatch(std::span<const ParameterEntry> expectedParams, const ASTNode *argListNode) const -> bool
{
    const size_t actualCount = (argListNode != nullptr) ? argListNode->getChildren().size() : 0;
    if (actualCount != expectedParams.size())
    {
        return false;
    }
    if (argListNode == nullptr)
    {
        return expectedParams.empty();
    }

    const auto argChildren = argListNode->getChildren();
    for (size_t i = 0; i < expectedParams.size(); ++i)
    {
        const ParameterEntry &param = expectedParams[i];
        ASTNode *argNode = argChildren[i];
        if (argNode == nullptr)
        {
            return false;
        }

        ResolvedType argType = inferExprType(*argNode);
        if (!argType.valid)
        {
            return false;
        }

        if (!param.dimensions.empty())
        {
            if (argType.dimensions.empty())
            {
                return false;
            }

            if (argType.dimensions.size() != param.dimensions.size())
            {
                return false;
            }
        }

        if (!isAssignableType(param.type, argType.baseType))
        {
            return false;
        }
    }

    return true;
}

auto CodeGenerator::resolveFunctionCall(std::string_view callableName,
                                        const ASTNode *argListNode,
                                        std::optional<std::string_view> ownerClass) const -> const FunctionEntry *
{
    std::vector<const FunctionEntry *> candidates;
    std::vector<std::string_view> owners;

    if (ownerClass.has_value())
    {
        const ClassEntry *start = symbolTable_.lookupClass(*ownerClass);
        if (start == nullptr)
        {
            return nullptr;
        }

        std::unordered_set<std::string_view> visited;
        std::function<void(const ClassEntry &)> collect = [&](const ClassEntry &cls)
        {
            if (visited.contains(cls.name))
            {
                return;
            }
            visited.insert(cls.name);

            const auto tryAddEntry = [&](const FunctionEntry *entry)
            {
                if (entry == nullptr)
                {
                    return;
                }

                const std::string key = functionSignatureKey(*entry);
                for (size_t i = 0; i < candidates.size(); ++i)
                {
                    if (candidates[i] == nullptr || functionSignatureKey(*candidates[i]) != key)
                    {
                        continue;
                    }

                    if (classInheritsFrom(cls.name, owners[i]))
                    {
                        candidates[i] = entry;
                        owners[i] = cls.name;
                    }
                    return;
                }

                candidates.push_back(entry);
                owners.push_back(cls.name);
            };

            if (auto it = cls.methods.find(callableName); it != cls.methods.end())
            {
                tryAddEntry((*it).second);
            }

            for (const FunctionEntry *entry : cls.overloadedMethods)
            {
                if (entry != nullptr && entry->name == callableName)
                {
                    tryAddEntry(entry);
                }
            }

            for (std::string_view parentName : cls.inherits)
            {
                const ClassEntry *parent = symbolTable_.lookupClass(parentName);
                if (parent != nullptr)
                {
                    collect(*parent);
                }
            }
        };

        collect(*start);
    }
    else
    {
        symbolTable_.collectFunctionsByName(callableName, candidates);
    }

    const FunctionEntry *selected = nullptr;
    for (const FunctionEntry *candidate : candidates)
    {
        if (candidate == nullptr)
        {
            continue;
        }
        if (!callArgumentsMatch(candidate->parameters, argListNode))
        {
            continue;
        }

        if (selected != nullptr)
        {
            return nullptr;
        }

        selected = candidate;
    }

    return selected;
}

auto CodeGenerator::resolveMethodOwnerBySignature(std::string_view className,
                                                  std::string_view methodName,
                                                  std::string_view signatureKey) const -> std::optional<std::string>
{
    std::unordered_set<std::string_view> visited;

    std::function<std::optional<std::string>(const ClassEntry *)> findOwner = [&](const ClassEntry *cls) -> std::optional<std::string>
    {
        if (cls == nullptr || visited.contains(cls->name))
        {
            return std::nullopt;
        }
        visited.insert(cls->name);

        auto checkEntry = [&](const FunctionEntry *entry) -> std::optional<std::string>
        {
            if (entry == nullptr)
            {
                return std::nullopt;
            }
            if (entry->name != methodName)
            {
                return std::nullopt;
            }
            if (functionSignatureKey(*entry) != signatureKey)
            {
                return std::nullopt;
            }
            return std::string(cls->name);
        };

        if (auto it = cls->methods.find(methodName); it != cls->methods.end())
        {
            if (auto owner = checkEntry((*it).second); owner.has_value())
            {
                return owner;
            }
        }

        for (const FunctionEntry *entry : cls->overloadedMethods)
        {
            if (auto owner = checkEntry(entry); owner.has_value())
            {
                return owner;
            }
        }

        for (std::string_view parentName : cls->inherits)
        {
            if (auto owner = findOwner(symbolTable_.lookupClass(parentName)); owner.has_value())
            {
                return owner;
            }
        }

        return std::nullopt;
    };

    return findOwner(symbolTable_.lookupClass(className));
}

auto CodeGenerator::resolveFunctionForDefinition(ASTNode &/*node*/,
                                                 std::string_view ownerClass,
                                                 std::string_view callableName,
                                                 ASTNode *paramList,
                                                 ASTNode *returnTypeNode) const -> const FunctionEntry *
{
    std::vector<std::string_view> paramTypes;
    std::vector<size_t> paramRanks;
    if (paramList != nullptr)
    {
        for (ASTNode *param : ast::childrenOfType(*paramList, ASTNodeType::FParam))
        {
            ASTNode *typeNode = param->findFirstChild(ASTNodeType::Type);
            if (typeNode == nullptr)
            {
                return nullptr;
            }

            paramTypes.push_back(typeNode->getData());
            ASTNode *dimList = param->findFirstChild(ASTNodeType::DimList);
            size_t rank = 0;
            if (dimList != nullptr)
            {
                for (ASTNode *dim : ast::childrenOfType(*dimList, ASTNodeType::Dim))
                {
                    if (dim != nullptr)
                    {
                        ++rank;
                    }
                }
            }
            paramRanks.push_back(rank);
        }
    }

    std::string_view returnType = "void";
    if (returnTypeNode != nullptr && !returnTypeNode->getData().empty())
    {
        returnType = returnTypeNode->getData();
    }

    std::vector<const FunctionEntry *> candidates;
    if (!ownerClass.empty())
    {
        symbolTable_.collectFunctionsByName(std::format("{}::{}", ownerClass, callableName), candidates);
    }
    else
    {
        symbolTable_.collectFunctionsByName(callableName, candidates);
    }

    for (const FunctionEntry *entry : candidates)
    {
        if (entry == nullptr)
        {
            continue;
        }
        if (entry->returnType != returnType)
        {
            continue;
        }
        if (entry->parameters.size() != paramTypes.size())
        {
            continue;
        }

        bool match = true;
        for (size_t i = 0; i < entry->parameters.size(); ++i)
        {
            const ParameterEntry &param = entry->parameters[i];
            if (param.type != paramTypes[i] || param.dimensions.size() != paramRanks[i])
            {
                match = false;
                break;
            }
        }

        if (match)
        {
            return entry;
        }
    }

    return nullptr;
}

auto CodeGenerator::classId(std::string_view className) -> int
{
    if (auto it = classIds_.find(std::string(className)); it != classIds_.end())
    {
        return it->second;
    }

    const int next = static_cast<int>(classIds_.size()) + 1;
    classIds_.emplace(std::string(className), next);
    return next;
}

void CodeGenerator::emitInitObjectLocals(const FunctionContext &ctx)
{
    for (const auto &[_, var] : ctx.variables)
    {
        if (var.isParameter || isScalarType(var.type))
        {
            continue;
        }

        emitAddressOf("r1", var.label);
        if (var.dimensions.empty())
        {
            emitInitObjectStorage(var.type, "r1");
            continue;
        }

        const size_t elemSize = elementSizeOfType(var.type);
        const size_t count = arrayElementCount(var.dimensions);
        for (size_t i = 0; i < count; ++i)
        {
            if (i == 0)
            {
                emitText("          add  r3,r1,r0");
            }
            else
            {
                emitText(std::format("          addi r3,r1,{}", i * elemSize));
            }
            emitInitObjectStorage(var.type, "r3");
        }
    }
}

void CodeGenerator::emitInitObjectStorage(std::string_view objectType, std::string_view addrReg)
{
    if (isScalarType(objectType))
    {
        return;
    }

    const ClassEntry *classInfo = symbolTable_.lookupClass(objectType);
    if (classInfo == nullptr)
    {
        return;
    }

    emitLoadImmediate("r2", classId(objectType));
    emitText(std::format("          sw   0({}),r2", addrReg));

    std::unordered_set<std::string_view> visited;
    std::vector<const SymbolEntry *> orderedMembers;
    collectClassLayoutMembers(classInfo, visited, orderedMembers);

    for (const SymbolEntry *member : orderedMembers)
    {
        if (member == nullptr || isScalarType(member->type))
        {
            continue;
        }

        const auto baseOffset = memberOffset(objectType, member->name);
        if (!baseOffset.has_value())
        {
            continue;
        }

        const size_t elemSize = elementSizeOfType(member->type);
        const size_t count = member->isArray ? arrayElementCount(std::vector<int>(member->dimensions.begin(), member->dimensions.end())) : 1;
        const bool spillBaseR6 = (addrReg == "r6");
        if (spillBaseR6)
        {
            emitText("          subi r11,r11,4");
            emitText("          sw   0(r11),r6");
        }

        for (size_t i = 0; i < count; ++i)
        {
            if (spillBaseR6)
            {
                emitText("          lw   r6,0(r11)");
            }

            const size_t elementOffset = baseOffset.value() + (i * elemSize);
            emitText(std::format("          add  r5,{},r0", addrReg));
            if (elementOffset == 0)
            {
                emitText("          add  r6,r5,r0");
            }
            else
            {
                emitText(std::format("          addi r6,r5,{}", elementOffset));
            }
            emitInitObjectStorage(member->type, "r6");
        }

        if (spillBaseR6)
        {
            emitText("          addi r11,r11,4");
        }
    }
}

auto CodeGenerator::emitDynamicMethodCall(std::string_view staticType,
                                          std::string_view methodName,
                                          const FunctionEntry &selectedMethod,
                                          std::string_view receiverAddrReg,
                                          std::string_view targetReg) -> bool
{
    const std::string selectedSig = functionSignatureKey(selectedMethod);
    const auto staticOwner = resolveMethodOwnerBySignature(staticType, methodName, selectedSig);
    if (!staticOwner.has_value())
    {
        return false;
    }

    const std::string defaultLabel = functionLabel(*staticOwner, selectedMethod);

    std::vector<std::pair<int, std::string>> dynamicTargets;
    dynamicTargets.reserve(symbolTable_.allClasses().size());

    for (const ClassEntry *cls : symbolTable_.allClasses())
    {
        if (cls == nullptr || !classInheritsFrom(cls->name, staticType))
        {
            continue;
        }

        const auto owner = resolveMethodOwnerBySignature(cls->name, methodName, selectedSig);
        if (!owner.has_value())
        {
            continue;
        }

        const std::string label = functionLabel(*owner, selectedMethod);
        if (label == defaultLabel)
        {
            continue;
        }

        dynamicTargets.emplace_back(classId(cls->name), label);
    }

    if (dynamicTargets.empty())
    {
        return false;
    }

    const std::string recvAlignedLabel = allocLabel("dyn_recv_aligned");
    emitText(std::format("          andi r10,{},3", receiverAddrReg));
    emitText(std::format("          bz   r10,{}", recvAlignedLabel));
    emitText("          jl   r15,index_out_of_bounds");
    emitText(recvAlignedLabel);
    emitText("          nop");
    builtinEmitter_.markUsed<BuiltinKind::IndexOutOfBounds>();

    emitText(std::format("          lw   r8,0({})", receiverAddrReg));

    std::vector<std::string> callLabels;
    callLabels.reserve(dynamicTargets.size());
    for (size_t i = 0; i < dynamicTargets.size(); ++i)
    {
        const std::string matchLabel = allocLabel("dyn_match");
        callLabels.push_back(matchLabel);

        emitLoadImmediate("r9", dynamicTargets[i].first);
        emitText("          ceq  r10,r8,r9");
        emitText(std::format("          bnz  r10,{}", matchLabel));
    }

    const std::string doneLabel = allocLabel("dyn_done");
    emitText(std::format("          jl   r15,{}", defaultLabel));
    emitText(std::format("          j    {}", doneLabel));

    for (size_t i = 0; i < dynamicTargets.size(); ++i)
    {
        emitText(callLabels[i]);
        emitText(std::format("          jl   r15,{}", dynamicTargets[i].second));
        emitText(std::format("          j    {}", doneLabel));
    }

    emitText(doneLabel);
    emitText(std::format("          add  {},r13,r0", targetReg));
    return true;
}

auto CodeGenerator::linearizedArrayIndex(ASTNode &indexList, const std::vector<int> &dimensions, std::string_view targetReg) -> bool
{
    const auto indices = indexList.getChildren();
    if (indices.empty())
    {
        emitText(std::format("          addi {},r0,0", targetReg));
        return true;
    }

    emitText(std::format("          addi {},r0,0", targetReg));

    for (size_t i = 0; i < indices.size(); ++i)
    {
        ASTNode *dimNode = indices[i];
        if (dimNode == nullptr || dimNode->getType() != ASTNodeType::Dim)
        {
            return false;
        }

        const auto dimChildren = dimNode->getChildren();
        if (dimChildren.empty() || dimChildren[0] == nullptr)
        {
            return false;
        }

        emitIntentComment(std::format("Resolve index {}", codegen::exprtext::describeExpr(*dimChildren[0])));

        emitText(std::format("          subi r11,r11,4"));
        emitText(std::format("          sw   0(r11),{}", targetReg));

        emitEvalExpr(*dimChildren[0], "r7");

        if (i < dimensions.size() && dimensions[i] > 0)
        {
            const std::string idxNonNeg = allocLabel("idx_nonneg");
            const std::string idxInRange = allocLabel("idx_inrange");

            emitText("          clti r2,r7,0");
            emitText(std::format("          bz   r2,{}", idxNonNeg));
            emitText("          jl   r15,index_out_of_bounds");
            emitText(idxNonNeg);
            emitText("          nop");

            emitText(std::format("          cgei r2,r7,{}", dimensions[i]));
            emitText(std::format("          bz   r2,{}", idxInRange));
            emitText("          jl   r15,index_out_of_bounds");
            emitText(idxInRange);
            emitText("          nop");
            builtinEmitter_.markUsed<BuiltinKind::IndexOutOfBounds>();
        }

        size_t stride = 1;
        if (i + 1 < dimensions.size())
        {
            for (size_t j = i + 1; j < dimensions.size(); ++j)
            {
                if (dimensions[j] > 0)
                {
                    stride *= static_cast<size_t>(dimensions[j]);
                }
            }
        }

        if (stride > 1)
        {
            emitIntentComment(std::format("Scale index by stride {}", stride));
            emitText(std::format("          muli r7,r7,{}", stride));
        }
        emitText("          lw   r12,0(r11)");
        emitText("          addi r11,r11,4");
        emitText(std::format("          add  {},r12,r7", targetReg));
    }

    return true;
}

auto CodeGenerator::allocTemp() -> std::string
{
    const std::string label = std::format("cg_tmp_{}", tempCounter_++);
    emitData(std::format("{} res 4", label));
    return label;
}

auto CodeGenerator::allocTempBytes(size_t bytes) -> std::string
{
    const std::string label = std::format("cg_tmp_{}", tempCounter_++);
    emitData(std::format("{} res {}", label, std::max<size_t>(bytes, 4)));
    return label;
}

auto CodeGenerator::allocLabel(std::string_view prefix) -> std::string
{
    return std::format("{}_{}", prefix, labelCounter_++);
}

auto CodeGenerator::sanitizeLabel(std::string_view raw) -> std::string
{
    std::string out;
    out.reserve(raw.size() + 4);

    if (raw.empty())
    {
        return "unnamed";
    }

    auto normalize = [](unsigned char c) -> char
    {
        if (std::isalnum(c) != 0)
        {
            return static_cast<char>(c);
        }
        return '_';
    };

    if (std::isalpha(static_cast<unsigned char>(raw.front())) == 0)
    {
        out.push_back('L');
        out.push_back('_');
    }

    for (char c : raw)
    {
        out.push_back(normalize(static_cast<unsigned char>(c)));
    }

    static const std::unordered_set<std::string_view> reserved{
        "entry", "align", "org", "dw", "db", "res",
        "lw", "lb", "sw", "sb",
        "add", "sub", "mul", "div", "mod", "and", "or", "not",
        "ceq", "cne", "clt", "cle", "cgt", "cge",
        "addi", "subi", "muli", "divi", "modi", "andi", "ori",
        "ceqi", "cnei", "clti", "clei", "cgti", "cgei",
        "sl", "sr", "getc", "putc", "bz", "bnz", "j", "jr", "jl", "jlr", "nop", "hlt"
    };

    std::string lowered = out;
    for (char &ch : lowered)
    {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }

    const bool registerLike = lowered.size() >= 2 && lowered[0] == 'r' &&
                              std::all_of(lowered.begin() + 1, lowered.end(),
                                          [](unsigned char c) { return std::isdigit(c) != 0; });

    if (reserved.contains(lowered) || registerLike)
    {
        out = "L_" + out;
    }

    return out;
}

auto CodeGenerator::readIntLiteral(std::string_view sv) -> std::optional<int64_t>
{
    std::string_view t = utils::str::trim(sv);
    if (t.empty())
    {
        return std::nullopt;
    }

    bool negative = false;
    if (t.front() == '+' || t.front() == '-')
    {
        negative = (t.front() == '-');
        t.remove_prefix(1);
    }

    if (t.empty())
    {
        return std::nullopt;
    }

    unsigned __int128 acc = 0;
    for (char c : t)
    {
        if (c < '0' || c > '9')
        {
            return std::nullopt;
        }

        acc = (acc * 10) + static_cast<unsigned>(c - '0');
        const unsigned __int128 limit = negative
                                            ? static_cast<unsigned __int128>(std::numeric_limits<int64_t>::max()) + 1U
                                            : static_cast<unsigned __int128>(std::numeric_limits<int64_t>::max());
        if (acc > limit)
        {
            return std::nullopt;
        }
    }

    if (negative)
    {
        if (acc == static_cast<unsigned __int128>(std::numeric_limits<int64_t>::max()) + 1U)
        {
            return std::numeric_limits<int64_t>::min();
        }
        return -static_cast<int64_t>(acc);
    }

    return static_cast<int64_t>(acc);
}

auto CodeGenerator::readFloatLiteralParts(std::string_view sv) -> std::optional<std::pair<int64_t, int>>
{
    const std::string_view t = utils::str::trim(sv);
    if (t.empty())
    {
        return std::nullopt;
    }

    std::string_view cur = t;
    bool negative = false;
    if (!cur.empty() && (cur.front() == '+' || cur.front() == '-'))
    {
        negative = (cur.front() == '-');
        cur.remove_prefix(1);
    }

    if (cur.empty())
    {
        return std::nullopt;
    }

    unsigned __int128 mantissa = 0;
    bool seenDigit = false;
    bool seenDot = false;
    int scale = 0;

    for (const char c : cur)
    {
        if (c == '.')
        {
            if (seenDot)
            {
                return std::nullopt;
            }
            seenDot = true;
            continue;
        }

        if (c < '0' || c > '9')
        {
            return std::nullopt;
        }

        seenDigit = true;
        mantissa = (mantissa * 10) + static_cast<unsigned>(c - '0');
        if (seenDot)
        {
            ++scale;
        }

        const unsigned __int128 limit = static_cast<unsigned __int128>(std::numeric_limits<int64_t>::max())
                                        + (negative ? 1U : 0U);
        if (mantissa > limit)
        {
            return std::nullopt;
        }
    }

    if (!seenDigit)
    {
        return std::nullopt;
    }

    while (scale > 0 && (mantissa % 10U) == 0U)
    {
        mantissa /= 10U;
        --scale;
    }

    int64_t signedMantissa = 0;
    if (negative)
    {
        const unsigned __int128 minMag = static_cast<unsigned __int128>(std::numeric_limits<int64_t>::max()) + 1U;
        if (mantissa == minMag)
        {
            signedMantissa = std::numeric_limits<int64_t>::min();
        }
        else
        {
            signedMantissa = -static_cast<int64_t>(mantissa);
        }
    }
    else
    {
        signedMantissa = static_cast<int64_t>(mantissa);
    }

    return std::pair<int64_t, int>{signedMantissa, scale};
}

void CodeGenerator::emitLoadImmediate(std::string_view targetReg, int64_t value)
{
    constexpr int64_t minImm = -32768;
    constexpr int64_t maxImm = 32767;

    if (value >= minImm && value <= maxImm)
    {
        emitText(std::format("          addi {},r0,{}", targetReg, value));
        return;
    }

    const std::string label = std::format("cg_lit_{}", tempCounter_++);
    emitData(std::format("{} dw {}", label, value));
    emitText(std::format("          lw   {},{}(r0)", targetReg, label));
}

void CodeGenerator::emitWriteString(std::string_view sourceReg)
{
    emitText(std::format("          subi r14,r14,{}", CALL_FRAME_SIZE));
    emitText(std::format("          sw   -8(r14),{}", sourceReg));
    emitText("          jl   r15,putstr");
    emitText(std::format("          addi r14,r14,{}", CALL_FRAME_SIZE));
    builtinEmitter_.markUsed<BuiltinKind::PutStr>();
}

void CodeGenerator::emitWriteIntReg(std::string_view valueReg)
{
    emitText(std::format("          subi r14,r14,{}", CALL_FRAME_SIZE));
    emitText(std::format("          sw   -8(r14),{}", valueReg));
    emitText("          addi r2,r0,cg_out_buf");
    emitText("          sw   -12(r14),r2");
    emitText("          jl   r15,intstr");
    emitText("          sw   -8(r14),r13");
    emitText("          jl   r15,putstr");
    emitText(std::format("          addi r14,r14,{}", CALL_FRAME_SIZE));
    builtinEmitter_.markUsed<BuiltinKind::PutStr>();
    builtinEmitter_.markUsed<BuiltinKind::IntStr>();
}

auto CodeGenerator::isAggregateType(const ResolvedType &typeInfo) -> bool
{
    return !typeInfo.baseType.empty() && (!typeInfo.dimensions.empty() || !isScalarType(typeInfo.baseType));
}

auto CodeGenerator::makeStringLiteralLabel(std::string_view text) -> std::string
{
    const std::string label = allocLabel("cg_str");
    std::string bytes;
    bytes.reserve((text.size() * 4) + 2);

    for (size_t i = 0; i < text.size(); ++i)
    {
        if (i > 0)
        {
            bytes += ',';
        }
        bytes += std::to_string(static_cast<int>(static_cast<unsigned char>(text[i])));
    }

    if (!text.empty())
    {
        bytes += ',';
    }
    bytes += '0';

    emitData(std::format("{} db {}", label, bytes));
    return label;
}

void CodeGenerator::emitWriteScalarValue(std::string_view typeName, std::string_view valueReg)
{
    if (typeName == "float")
    {
        emitText("          subi r11,r11,4");
        emitText("          sw   0(r11),r8");
        emitText("          subi r11,r11,8");
        emitText("          add  r5,r11,r0");
        emitText(std::format("          sw   0(r5),{}", valueReg));
        emitText("          sw   4(r5),r12");
        emitText(std::format("          subi r14,r14,{}", CALL_FRAME_SIZE));
        emitText("          sw   -8(r14),r5");
        emitText("          jl   r15,putfloat64");
        emitText(std::format("          addi r14,r14,{}", CALL_FRAME_SIZE));
        emitText("          addi r11,r11,8");
        emitText("          lw   r8,0(r11)");
        emitText("          addi r11,r11,4");
        builtinEmitter_.markUsed<BuiltinKind::PutFloat64>();
        builtinEmitter_.markUsed<BuiltinKind::IntStr>();
        builtinEmitter_.markUsed<BuiltinKind::PutStr>();
        return;
    }

    emitWriteIntReg(valueReg);
}

void CodeGenerator::emitWriteFloatValue(std::string_view addrReg)
{
    emitText(std::format("          lw   r4,0({})", addrReg));
    emitText(std::format("          lw   r12,4({})", addrReg));
    emitWriteScalarValue("float", "r4");
}

void CodeGenerator::emitWriteObjectValue(std::string_view className, std::string_view addrReg)
{
    const ClassEntry *classInfo = symbolTable_.lookupClass(className);
    if (classInfo == nullptr)
    {
        emitWriteString("r1");
        return;
    }

    emitText(std::format("          add  r8,{},r0", addrReg));

    const std::string openLabel = makeStringLiteralLabel(std::format("{}{{", className));
    emitText("          addi r1,r0," + openLabel);
    emitWriteString("r1");

    std::unordered_set<std::string_view> visited;
    std::vector<const SymbolEntry *> orderedMembers;
    collectClassLayoutMembers(classInfo, visited, orderedMembers);

    for (size_t i = 0; i < orderedMembers.size(); ++i)
    {
        const SymbolEntry *member = orderedMembers[i];
        if (member == nullptr)
        {
            continue;
        }

        if (i > 0)
        {
            const std::string commaLabel = makeStringLiteralLabel(", ");
            emitText("          addi r1,r0," + commaLabel);
            emitWriteString("r1");
        }

        const std::string nameLabel = makeStringLiteralLabel(std::format("{}=", member->name));
        emitText("          addi r1,r0," + nameLabel);
        emitWriteString("r1");

        const auto offset = memberOffset(className, member->name);
        if (!offset.has_value())
        {
            continue;
        }

        emitText("          add  r3,r8,r0");
        if (offset.value() > 0)
        {
            emitText(std::format("          addi r3,r3,{}", offset.value()));
        }

        if (member->isArray)
        {
            emitText("          subi r11,r11,4");
            emitText("          sw   0(r11),r8");
            emitWriteArrayValue(member->type,
                                std::span<const int>(member->dimensions.begin(), member->dimensions.end()),
                                "r3");
            emitText("          lw   r8,0(r11)");
            emitText("          addi r11,r11,4");
        }
        else if (!isScalarType(member->type))
        {
            emitText("          subi r11,r11,4");
            emitText("          sw   0(r11),r8");
            emitWriteObjectValue(member->type, "r3");
            emitText("          lw   r8,0(r11)");
            emitText("          addi r11,r11,4");
        }
        else
        {
            if (member->type == "float")
            {
                emitWriteFloatValue("r3");
            }
            else
            {
                emitText("          lw   r4,0(r3)");
                emitWriteScalarValue(member->type, "r4");
            }
        }
    }

    const std::string closeLabel = makeStringLiteralLabel("}");
    emitText("          addi r1,r0," + closeLabel);
    emitWriteString("r1");
}

void CodeGenerator::emitWriteArrayValue(std::string_view elementType, std::span<const int> dimensions, std::string_view addrReg)
{
    const auto emitRecursive = [&](auto &&self, std::string_view currentType, std::span<const int> dims, std::string_view baseReg) -> void
    {
        emitText(std::format("          add  r8,{},r0", baseReg));
        const std::string_view stableBaseReg = "r8";

        if (dims.empty())
        {
            if (isScalarType(currentType))
            {
                if (currentType == "float")
                {
                    emitWriteFloatValue("r8");
                }
                else
                {
                    emitText("          lw   r4,0(r8)");
                    emitWriteScalarValue(currentType, "r4");
                }
            }
            else
            {
                emitText("          subi r11,r11,4");
                emitText("          sw   0(r11),r8");
                emitWriteObjectValue(currentType, stableBaseReg);
                emitText("          lw   r8,0(r11)");
                emitText("          addi r11,r11,4");
            }
            return;
        }

        const std::string openLabel = makeStringLiteralLabel("[");
        emitText("          addi r1,r0," + openLabel);
        emitWriteString("r1");

        size_t outerCount = 1;
        if (dims.front() > 0)
        {
            outerCount = static_cast<size_t>(dims.front());
        }

        size_t stride = elementSizeOfType(currentType);
        for (size_t i = 1; i < dims.size(); ++i)
        {
            if (dims[i] > 0)
            {
                stride *= static_cast<size_t>(dims[i]);
            }
        }

        for (size_t i = 0; i < outerCount; ++i)
        {
            if (i > 0)
            {
                const std::string commaLabel = makeStringLiteralLabel(", ");
                emitText("          addi r1,r0," + commaLabel);
                emitWriteString("r1");
            }

            emitText("          add  r3,r8,r0");
            if (i > 0)
            {
                emitText(std::format("          addi r3,r3,{}", i * stride));
            }

            if (dims.size() == 1)
            {
                if (isScalarType(currentType))
                {
                    if (currentType == "float")
                    {
                        emitWriteFloatValue("r3");
                    }
                    else
                    {
                        emitText("          lw   r4,0(r3)");
                        emitWriteScalarValue(currentType, "r4");
                    }
                }
                else
                {
                    emitText("          subi r11,r11,4");
                    emitText("          sw   0(r11),r8");
                    emitWriteObjectValue(currentType, "r3");
                    emitText("          lw   r8,0(r11)");
                    emitText("          addi r11,r11,4");
                }
            }
            else
            {
                emitText("          subi r11,r11,4");
                emitText("          sw   0(r11),r8");
                self(self, currentType, dims.subspan(1), "r3");
                emitText("          lw   r8,0(r11)");
                emitText("          addi r11,r11,4");
            }
        }

        const std::string closeLabel = makeStringLiteralLabel("]");
        emitText("          addi r1,r0," + closeLabel);
        emitWriteString("r1");
    };

    emitRecursive(emitRecursive, elementType, dimensions, addrReg);
}

void CodeGenerator::emitCopyWords(std::string_view dstAddrReg, std::string_view srcAddrReg, size_t bytes)
{
    if (bytes == 0)
    {
        return;
    }

    for (size_t offset = 0; offset + 4 <= bytes; offset += 4)
    {
        emitText(std::format("          lw   r6,{}({})", offset, srcAddrReg));
        emitText(std::format("          sw   {}({}),r6", offset, dstAddrReg));
    }
}


[[nodiscard]] auto CodeGenerator::endsWithReturn(ASTNode &node) -> bool
{
    const auto children = node.getChildren();
    if (children.empty() || children.back() == nullptr)
    {
        return false;
    }

    ASTNode *last = children.back();
    if (last->getType() == ASTNodeType::ReturnStat)
    {
        return true;
    }

    if (last->getType() == ASTNodeType::StatBlock)
    {
        return endsWithReturn(*last);
    }

    return false;
}
