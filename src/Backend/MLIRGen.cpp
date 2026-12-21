#include "tesselate/Backend/MLIRGen.hpp"

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Backend/Lowering.hpp"
#include "tesselate/Backend/ProgramModel.hpp"
#include "tesselate/Dialect/Tsl.hpp"
#include "tesselate/Frontend/SourceMap.hpp"
#include "tesselate/Semantic/Resolution.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/StringRef.h>
#include <llvm/BinaryFormat/Dwarf.h>
#include <llvm/Support/raw_ostream.h>
#include <map>
#include <mlir/Dialect/Arith/IR/Arith.h>
#include <mlir/Dialect/ControlFlow/IR/ControlFlow.h>
#include <mlir/Dialect/ControlFlow/IR/ControlFlowOps.h>
#include <mlir/Dialect/Func/IR/FuncOps.h>
#include <mlir/Dialect/LLVMIR/LLVMAttrs.h>
#include <mlir/Dialect/LLVMIR/LLVMDialect.h>
#include <mlir/Dialect/LLVMIR/LLVMTypes.h>
#include <mlir/IR/Attributes.h>
#include <mlir/IR/Block.h>
#include <mlir/IR/Builders.h>
#include <mlir/IR/BuiltinAttributes.h>
#include <mlir/IR/BuiltinOps.h>
#include <mlir/IR/BuiltinTypes.h>
#include <mlir/IR/Diagnostics.h>
#include <mlir/IR/Location.h>
#include <mlir/IR/MLIRContext.h>
#include <mlir/IR/OpDefinition.h>
#include <mlir/IR/OwningOpRef.h>
#include <mlir/IR/PatternMatch.h>
#include <mlir/IR/Region.h>
#include <mlir/IR/Value.h>
#include <mlir/IR/ValueRange.h>
#include <mlir/IR/Verifier.h>
#include <mlir/Support/LLVM.h>
#include <mlir/Transforms/RegionUtils.h>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tesselate
{

namespace
{

struct Variable
{
    mlir::Value address;
    Type type;
    bool reference = false;
    std::vector<mlir::Value> runtimeDimensions;
};

struct Expr
{
    mlir::Value value;
    Type type;
    bool reference = false;
    std::vector<mlir::Value> runtimeDimensions;
};

[[nodiscard]] auto children(
    const ASTNode& node
) -> std::span<ASTNode* const>
{
    return node.getChildren();
}

[[nodiscard]] auto child(
    const ASTNode& node, ASTNodeType type
) -> ASTNode*
{
    return node.findFirstChild(type);
}

class Generator
{
public:

    Generator(
        mlir::MLIRContext& context,
        const ProgramModel& model,
        const Resolution& resolution,
        const SourceMap& sources,
        bool debugInfo
    )
        : context_(context)
        , builder_(&context)
        , model_(model)
        , sources_(sources)
        , resolution_(resolution)
        , here_(builder_.getUnknownLoc())
        , debugInfo_(debugInfo)
    {
    }

    auto run(
        ASTNode& program, bool hasMain
    ) -> mlir::OwningOpRef<mlir::ModuleOp>
    {
        module_ = mlir::ModuleOp::create(location(program));
        if (debugInfo_)
        {
            unit_ = mlir::LLVM::DICompileUnitAttr::get(
                mlir::DistinctAttr::create(builder_.getUnitAttr()),
                llvm::dwarf::DW_LANG_C_plus_plus_14,
                debugFile(sources_.locate(program.getLine()).file),
                builder_.getStringAttr("tesselate"),
                false,
                mlir::LLVM::DIEmissionKind::Full
            );
            (*module_)->setLoc(mlir::FusedLoc::get(&context_, {module_->getLoc()}, unit_));
        }
        builder_.setInsertionPointToEnd(module_->getBody());
        declareRuntime();
        createStructTypes();
        emitClasses();
        for (const Function& function : model_.functions())
        {
            if (!function.imported)
            {
                emitFunction(function);
            }
        }
        if (hasMain)
        {
            emitMain(*children(program).back());
        }
        removeDeadCode();
        if (failed_ || mlir::failed(mlir::verify(*module_)))
        {
            module_->print(llvm::errs());
            return {};
        }
        return std::move(module_);
    }

private:

    mlir::MLIRContext& context_;
    mlir::OpBuilder builder_;
    const ProgramModel& model_;
    std::map<std::string_view, mlir::LLVM::LLVMStructType, std::less<>> structTypes_;
    const SourceMap& sources_;
    const Resolution& resolution_;
    mlir::Location here_;
    bool debugInfo_;
    mlir::LLVM::DICompileUnitAttr unit_;
    mlir::LLVM::DISubprogramAttr subprogram_;
    std::map<std::string_view, mlir::LLVM::DICompositeTypeAttr, std::less<>> debugClasses_;
    bool failed_ = false;
    mlir::OwningOpRef<mlir::ModuleOp> module_;
    std::vector<std::map<std::string_view, Variable, std::less<>>> scopes_;
    const Function* current_ = nullptr;
    mlir::Value self_;
    mlir::Value resultSlot_;
    mlir::Block* entry_ = nullptr;

    [[nodiscard]] auto location(
        const ASTNode& node
    ) -> mlir::Location
    {
        const SourceLocation place = sources_.locate(node.getLine());
        return mlir::FileLineColLoc::get(
            &context_,
            place.file,
            static_cast<unsigned>(place.line),
            static_cast<unsigned>(node.getColumn())
        );
    }

    [[nodiscard]] auto here() -> mlir::Location
    {
        return here_;
    }

    class Here
    {
    public:

        Here(
            mlir::Location& slot, mlir::Location place
        )
            : slot_(slot)
            , saved_(slot)
        {
            slot_ = place;
        }
        ~Here()
        {
            slot_ = saved_;
        }
        Here(const Here&) = delete;
        auto operator=(const Here&) -> Here& = delete;
        Here(Here&&) = delete;
        auto operator=(Here&&) -> Here& = delete;

    private:

        mlir::Location& slot_;
        mlir::Location saved_;
    };

    [[nodiscard]] auto nowhere() -> Here
    {
        return {here_, builder_.getUnknownLoc()};
    }

    [[nodiscard]] auto at(
        const ASTNode* node
    ) -> Here
    {
        return {here_, node != nullptr ? location(*node) : builder_.getUnknownLoc()};
    }

    [[nodiscard]] auto i1() -> mlir::Type
    {
        return builder_.getI1Type();
    }

    [[nodiscard]] auto i64() -> mlir::Type
    {
        return builder_.getI64Type();
    }

    [[nodiscard]] auto f64() -> mlir::Type
    {
        return builder_.getF64Type(); // NOLINT(cppcoreguidelines-slicing)
    }

    [[nodiscard]] auto pointer() -> mlir::Type
    {
        return mlir::LLVM::LLVMPointerType::get(&context_);
    }

    [[nodiscard]] auto constant(
        int64_t value
    ) -> mlir::Value
    {
        return mlir::arith::ConstantOp::create(builder_, here(), builder_.getI64IntegerAttr(value));
    }

    [[nodiscard]] auto floatConstant(
        double value
    ) -> mlir::Value
    {
        return mlir::arith::ConstantOp::create(builder_, here(), builder_.getF64FloatAttr(value));
    }

    void declareRuntime()
    {
        const Here outside = nowhere();
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToStart(module_->getBody());
        for (const char* name : {"tsl_index_error", "tsl_division_error"})
        {
            auto function = mlir::func::FuncOp::create(
                builder_, here(), name, builder_.getFunctionType({}, {})
            );
            function.setPrivate();
        }
    }

    [[nodiscard]] auto storageType(
        const Type& type
    ) -> mlir::Type
    {
        mlir::Type element;
        switch (type.kind)
        {
        case Type::Kind::Int:
            element = i64();
            break;
        case Type::Kind::Float:
            element = f64();
            break;
        case Type::Kind::Class:
            element = structTypes_.at(type.name);
            break;
        case Type::Kind::Void:
            return {};
        }
        int64_t count = 1;
        for (const int64_t size : type.dimensions)
        {
            count *= size;
        }
        if (type.isArray())
        {
            return mlir::LLVM::LLVMArrayType::get(element, static_cast<unsigned>(count));
        }
        return element;
    }

    [[nodiscard]] auto elementType(
        const Type& type
    ) -> mlir::Type
    {
        return storageType(type.element());
    }

    void createStructTypes()
    {
        for (const std::string_view name : model_.classOrder())
        {
            structType(name);
        }
    }

    auto structType(
        std::string_view name
    ) -> mlir::LLVM::LLVMStructType
    {
        if (const auto found = structTypes_.find(name); found != structTypes_.end())
        {
            return found->second;
        }
        std::vector<mlir::Type> body{i64()};
        for (const Field& field : model_.classNamed(name).layout)
        {
            if (field.type.kind == Type::Kind::Class)
            {
                structType(field.type.name);
            }
            body.push_back(storageType(field.type));
        }
        return structTypes_.emplace(name, mlir::LLVM::LLVMStructType::getLiteral(&context_, body))
            .first->second;
    }

    void emitClasses()
    {
        const std::set<std::string, std::less<>> keys = model_.methodKeys();
        for (const std::string_view name : model_.classOrder())
        {
            const Class& info = model_.classNamed(name);
            std::vector<mlir::Attribute> fields;
            fields.reserve(info.layout.size());
            for (const Field& field : info.layout)
            {
                fields.push_back(builder_.getStringAttr(field.key));
            }
            std::vector<mlir::NamedAttribute> methods;
            for (const std::string& key : keys)
            {
                if (const Function* method = model_.resolveMethod(info, key))
                {
                    methods.push_back(builder_.getNamedAttr(
                        key, mlir::FlatSymbolRefAttr::get(&context_, method->symbol)
                    ));
                }
            }
            std::vector<mlir::Attribute> ancestors;
            ancestors.reserve(info.ancestors.size());
            for (const std::string_view ancestor : info.ancestors)
            {
                ancestors.push_back(mlir::FlatSymbolRefAttr::get(&context_, ancestor));
            }
            tsl::ClassOp::create(
                builder_,
                here(),
                builder_.getStringAttr(info.name),
                mlir::TypeAttr::get(structTypes_.at(info.name)),
                builder_.getArrayAttr(fields),
                builder_.getDictionaryAttr(methods),
                builder_.getArrayAttr(ancestors)
            );
        }
    }

    [[nodiscard]] auto functionType(
        const Function& function
    ) -> mlir::FunctionType
    {
        std::vector<mlir::Type> inputs;
        if (!function.owner.empty())
        {
            inputs.push_back(pointer());
        }
        if (function.result.isObject())
        {
            inputs.push_back(pointer());
        }
        for (const auto& [name, type] : function.parameters)
        {
            if (type.isScalar())
            {
                inputs.push_back(storageType(type));
                continue;
            }
            inputs.push_back(pointer());
            for (const int64_t size : type.dimensions)
            {
                if (size == unsizedDimension)
                {
                    inputs.push_back(i64());
                }
            }
        }
        std::vector<mlir::Type> results;
        if (function.result.isScalar())
        {
            results.push_back(storageType(function.result));
        }
        return builder_.getFunctionType(inputs, results);
    }

    [[nodiscard]] auto lookupFunction(
        std::string_view symbol
    ) -> mlir::func::FuncOp
    {
        return module_->lookupSymbol<mlir::func::FuncOp>(symbol);
    }

    [[nodiscard]] auto declareFunction(
        const Function& function
    ) -> mlir::func::FuncOp
    {
        const Here outside = nowhere();
        if (auto existing = lookupFunction(function.symbol))
        {
            return existing;
        }
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToEnd(module_->getBody());
        auto declaration = mlir::func::FuncOp::create(
            builder_,
            function.definition != nullptr ? location(*function.definition) : here(),
            function.symbol,
            functionType(function)
        );
        if (function.imported)
        {
            declaration.setPrivate();
        }
        return declaration;
    }

    [[nodiscard]] auto debugFile(
        std::string_view path
    ) -> mlir::LLVM::DIFileAttr
    {
        std::error_code ignored;
        const std::filesystem::path absolute = std::filesystem::absolute(path, ignored);
        return mlir::LLVM::DIFileAttr::get(
            &context_, absolute.filename().string(), absolute.parent_path().string()
        );
    }

    [[nodiscard]] auto debugLine(
        const ASTNode* node
    ) -> unsigned
    {
        return node != nullptr ? static_cast<unsigned>(sources_.locate(node->getLine()).line) : 0;
    }

    [[nodiscard]] auto sizeInBits(
        const Type& type
    ) -> uint64_t
    {
        uint64_t bits = 64;
        if (type.kind == Type::Kind::Class)
        {
            for (const Field& field : model_.classNamed(type.name).layout)
            {
                bits += sizeInBits(field.type);
            }
        }
        for (const int64_t size : type.dimensions)
        {
            if (size != unsizedDimension)
            {
                bits *= static_cast<uint64_t>(size);
            }
        }
        return bits;
    }

    [[nodiscard]] auto debugClass(
        std::string_view name
    ) -> mlir::LLVM::DICompositeTypeAttr
    {
        if (const auto found = debugClasses_.find(name); found != debugClasses_.end())
        {
            return found->second;
        }
        const Class& info = model_.classNamed(name);
        std::vector<mlir::LLVM::DINodeAttr> members;
        uint64_t offset = 64;
        for (const Field& field : info.layout)
        {
            const uint64_t size = sizeInBits(field.type);
            members.push_back(
                mlir::LLVM::DIDerivedTypeAttr::get(
                    &context_,
                    llvm::dwarf::DW_TAG_member,
                    builder_.getStringAttr(field.name),
                    debugType(field.type),
                    size,
                    0,
                    offset,
                    std::nullopt,
                    nullptr
                )
            );
            offset += size;
        }
        const auto type = mlir::LLVM::DICompositeTypeAttr::get(
            &context_,
            llvm::dwarf::DW_TAG_structure_type,
            builder_.getStringAttr(info.name),
            info.definition != nullptr ? debugFile(sources_.locate(info.definition->getLine()).file)
                                       : nullptr,
            debugLine(info.definition),
            nullptr,
            nullptr,
            mlir::LLVM::DIFlags::Zero,
            offset,
            64,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            members
        );
        return debugClasses_.emplace(name, type).first->second;
    }

    [[nodiscard]] auto debugType(
        const Type& type, llvm::ArrayRef<mlir::LLVM::DILocalVariableAttr> counts = {}
    ) -> mlir::LLVM::DITypeAttr
    {
        mlir::LLVM::DITypeAttr element;
        switch (type.kind)
        {
        case Type::Kind::Int:
            element = mlir::LLVM::DIBasicTypeAttr::get(
                &context_, llvm::dwarf::DW_TAG_base_type, "int", 64, llvm::dwarf::DW_ATE_signed
            );
            break;
        case Type::Kind::Float:
            element = mlir::LLVM::DIBasicTypeAttr::get(
                &context_, llvm::dwarf::DW_TAG_base_type, "float", 64, llvm::dwarf::DW_ATE_float
            );
            break;
        case Type::Kind::Class:
            element = debugClass(type.name);
            break;
        case Type::Kind::Void:
            return mlir::LLVM::DINullTypeAttr::get(&context_);
        }
        if (!type.isArray())
        {
            return element;
        }
        std::vector<mlir::LLVM::DINodeAttr> ranges;
        size_t next = 0;
        for (const int64_t size : type.dimensions)
        {
            mlir::Attribute count;
            if (size != unsizedDimension)
            {
                count = builder_.getI64IntegerAttr(size);
            }
            else if (next < counts.size())
            {
                count = counts[next++];
            }
            ranges.push_back(
                mlir::LLVM::DISubrangeAttr::get(&context_, count, nullptr, nullptr, nullptr)
            );
        }
        const bool sized = !std::ranges::contains(type.dimensions, unsizedDimension);
        return mlir::LLVM::DICompositeTypeAttr::get(
            &context_,
            llvm::dwarf::DW_TAG_array_type,
            nullptr,
            nullptr,
            0,
            nullptr,
            element,
            mlir::LLVM::DIFlags::Zero,
            sized ? sizeInBits(type) : 0,
            64,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            ranges
        );
    }

    [[nodiscard]] auto debugPointer(
        unsigned tag, mlir::LLVM::DITypeAttr base
    ) -> mlir::LLVM::DITypeAttr
    {
        return mlir::LLVM::DIDerivedTypeAttr::get(
            &context_, tag, nullptr, base, 64, 0, 0, std::nullopt, nullptr
        );
    }

    [[nodiscard]] auto debugParameterType(
        const Type& type
    ) -> mlir::LLVM::DITypeAttr
    {
        if (type.isScalar() || type.kind == Type::Kind::Void)
        {
            return debugType(type);
        }
        return debugPointer(llvm::dwarf::DW_TAG_reference_type, debugType(type));
    }

    void beginDebugFunction(
        mlir::func::FuncOp op,
        llvm::StringRef name,
        const ASTNode* definition,
        const Function* function
    )
    {
        subprogram_ = {};
        if (!debugInfo_)
        {
            return;
        }
        std::vector<mlir::LLVM::DITypeAttr> signature;
        mlir::LLVM::DIScopeAttr scope;
        if (function != nullptr)
        {
            signature.push_back(debugParameterType(function->result));
            if (!function->owner.empty())
            {
                const mlir::LLVM::DICompositeTypeAttr owner = debugClass(function->owner);
                scope = mlir::cast<mlir::LLVM::DIScopeAttr>(owner);
                signature.push_back(debugPointer(llvm::dwarf::DW_TAG_pointer_type, owner));
            }
            for (const auto& [parameter, type] : function->parameters)
            {
                signature.push_back(debugParameterType(type));
            }
        }
        else
        {
            signature.push_back(debugType({.kind = Type::Kind::Int, .name = {}, .dimensions = {}}));
        }
        const mlir::LLVM::DIFileAttr file =
            definition != nullptr ? debugFile(sources_.locate(definition->getLine()).file)
                                  : unit_.getFile();
        const unsigned line = debugLine(definition);
        subprogram_ = mlir::LLVM::DISubprogramAttr::get(
            &context_,
            mlir::DistinctAttr::create(builder_.getUnitAttr()),
            unit_,
            scope != nullptr ? scope : mlir::LLVM::DIScopeAttr(file),
            builder_.getStringAttr(name),
            builder_.getStringAttr(op.getSymName()),
            file,
            line,
            line,
            mlir::LLVM::DISubprogramFlags::Definition,
            mlir::LLVM::DISubroutineTypeAttr::get(&context_, signature),
            {},
            {}
        );
        op->setLoc(mlir::FusedLoc::get(&context_, {op.getLoc()}, subprogram_));
    }

    auto describe(
        mlir::Value address,
        std::string_view name,
        mlir::LLVM::DITypeAttr type,
        unsigned line,
        unsigned argument = 0,
        mlir::LLVM::DIFlags flags = mlir::LLVM::DIFlags::Zero
    ) -> mlir::LLVM::DILocalVariableAttr
    {
        const auto variable = mlir::LLVM::DILocalVariableAttr::get(
            &context_,
            subprogram_,
            builder_.getStringAttr(name),
            subprogram_.getFile(),
            line,
            argument,
            0,
            type,
            flags
        );
        mlir::LLVM::DbgDeclareOp::create(builder_, here(), address, variable);
        return variable;
    }

    auto describeValue(
        mlir::Value value,
        std::string_view name,
        mlir::LLVM::DITypeAttr type,
        unsigned argument = 0,
        mlir::LLVM::DIFlags flags = mlir::LLVM::DIFlags::Zero
    ) -> mlir::LLVM::DILocalVariableAttr
    {
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToStart(entry_);
        const mlir::Value address =
            mlir::LLVM::AllocaOp::create(builder_, here(), pointer(), value.getType(), constant(1));
        mlir::LLVM::StoreOp::create(builder_, here(), value, address);
        return describe(address, name, type, subprogram_.getLine(), argument, flags);
    }

    auto declareLocal(
        std::string_view name,
        const Type& type,
        const ASTNode* declaration = nullptr,
        unsigned argument = 0
    ) -> Variable
    {
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToStart(entry_);
        const mlir::Value address = mlir::LLVM::AllocaOp::create(
            builder_, here(), pointer(), storageType(type), constant(1)
        );
        if (subprogram_ && !name.empty())
        {
            describe(
                address,
                name,
                debugType(type),
                declaration != nullptr ? debugLine(declaration) : subprogram_.getLine(),
                argument
            );
        }
        Variable variable{
            .address = address,
            .type = type,
            .reference = false,
            .runtimeDimensions = {},
        };
        scopes_.back()[name] = variable;
        return variable;
    }

    void initializeStorage(
        mlir::Value address, const Type& type
    )
    {
        mlir::LLVM::MemsetOp::create(
            builder_,
            here(),
            address,
            mlir::arith::ConstantOp::create(builder_, here(), builder_.getI8IntegerAttr(0)),
            sizeOf(type),
            false
        );
        if (type.kind != Type::Kind::Class)
        {
            return;
        }
        const mlir::func::FuncOp initializer = objectInitializer(type.name);
        forEachElement(address, type, {}, [&](mlir::Value element) -> void {
            mlir::func::CallOp::create(builder_, here(), initializer, mlir::ValueRange{element});
        });
    }

    auto objectInitializer(
        std::string_view className
    ) -> mlir::func::FuncOp
    {
        const Here outside = at(model_.classNamed(className).definition);
        const std::string symbol = "init." + std::string(className);
        if (auto existing = lookupFunction(symbol))
        {
            return existing;
        }
        const Class& info = model_.classNamed(className);
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToEnd(module_->getBody());
        auto function = mlir::func::FuncOp::create(
            builder_, here(), symbol, builder_.getFunctionType({pointer()}, {})
        );
        function.setPrivate();
        function->setAttr(generatedAttribute, builder_.getUnitAttr());
        builder_.setInsertionPointToStart(function.addEntryBlock());
        const mlir::Value self = function.getArgument(0);
        mlir::LLVM::StoreOp::create(
            builder_,
            here(),
            tsl::ClassIdOp::create(
                builder_, here(), i64(), mlir::FlatSymbolRefAttr::get(&context_, info.name)
            )
                .getId(),
            staticFieldAddress(self, info, 0)
        );
        for (size_t i = 0; i < info.layout.size(); ++i)
        {
            const Field& field = info.layout[i];
            if (field.type.kind != Type::Kind::Class)
            {
                continue;
            }
            const mlir::func::FuncOp nested = objectInitializer(field.type.name);
            forEachElement(
                staticFieldAddress(self, info, i + 1),
                field.type,
                {},
                [&](mlir::Value element) -> void {
                    mlir::func::CallOp::create(builder_, here(), nested, mlir::ValueRange{element});
                }
            );
        }
        mlir::func::ReturnOp::create(builder_, here());
        return function;
    }

    [[nodiscard]] auto staticFieldAddress(
        mlir::Value object, const Class& info, size_t index
    ) -> mlir::Value
    {
        return mlir::LLVM::GEPOp::create(
            builder_,
            here(),
            pointer(),
            structTypes_.at(info.name),
            object,
            llvm::ArrayRef<mlir::LLVM::GEPArg>{0, static_cast<int32_t>(index)}
        );
    }

    [[nodiscard]] auto fieldAddress(
        mlir::Value object, std::string_view className, const std::string& key, bool reference
    ) -> mlir::Value
    {
        const Class& info = model_.classNamed(className);
        if (!reference)
        {
            for (size_t i = 0; i < info.layout.size(); ++i)
            {
                if (info.layout[i].key == key)
                {
                    return staticFieldAddress(object, info, i + 1);
                }
            }
        }
        const mlir::Value address = tsl::FieldAddrOp::create(
            builder_,
            here(),
            pointer(),
            object,
            mlir::FlatSymbolRefAttr::get(&context_, className),
            builder_.getStringAttr(key)
        );
        return address;
    }

    template <typename Body>
    void loop(
        mlir::Value count, Body body
    )
    {
        mlir::Region* region = builder_.getInsertionBlock()->getParent();
        auto* header = new mlir::Block();
        auto* bodyBlock = new mlir::Block();
        auto* exit = new mlir::Block();
        header->addArgument(i64(), here());
        region->push_back(header);
        region->push_back(bodyBlock);
        region->push_back(exit);

        mlir::cf::BranchOp::create(builder_, here(), header, mlir::ValueRange{constant(0)});
        builder_.setInsertionPointToStart(header);
        const mlir::Value index = header->getArgument(0);
        const mlir::Value more = mlir::arith::CmpIOp::create(
            builder_, here(), mlir::arith::CmpIPredicate::slt, index, count
        );
        mlir::cf::CondBranchOp::create(builder_, here(), more, bodyBlock, exit);

        builder_.setInsertionPointToStart(bodyBlock);
        body(index);
        const mlir::Value next = mlir::arith::AddIOp::create(builder_, here(), index, constant(1));
        mlir::cf::BranchOp::create(builder_, here(), header, mlir::ValueRange{next});
        builder_.setInsertionPointToStart(exit);
    }

    [[nodiscard]] auto elementCount(
        const Type& type, const std::vector<mlir::Value>& runtime
    ) -> mlir::Value
    {
        mlir::Value count = constant(1);
        size_t next = 0;
        for (const int64_t size : type.dimensions)
        {
            const mlir::Value dimension =
                size == unsizedDimension ? runtime.at(next++) : constant(size);
            count = mlir::arith::MulIOp::create(builder_, here(), count, dimension);
        }
        return count;
    }

    template <typename Body>
    void forEachElement(
        mlir::Value address, const Type& type, const std::vector<mlir::Value>& runtime, Body body
    )
    {
        if (!type.isArray())
        {
            body(address);
            return;
        }
        const mlir::Type element = elementType(type);
        loop(elementCount(type, runtime), [&](mlir::Value index) -> void {
            body(
                mlir::LLVM::GEPOp::create(
                    builder_,
                    here(),
                    pointer(),
                    element,
                    address,
                    llvm::ArrayRef<mlir::LLVM::GEPArg>{index}
                )
            );
        });
    }

    void emitFunction(
        const Function& function
    )
    {
        if (function.body == nullptr)
        {
            return;
        }
        mlir::func::FuncOp op = declareFunction(function);
        beginDebugFunction(
            op,
            function.owner.empty()
                ? std::string(function.name)
                : std::string(function.owner) + "::" + std::string(function.name),
            function.definition,
            &function
        );
        entry_ = op.addEntryBlock();
        builder_.setInsertionPointToStart(entry_);
        scopes_.assign(1, {});
        current_ = &function;
        self_ = {};
        resultSlot_ = {};

        unsigned argument = 0;
        unsigned debugArgument = 1;
        if (!function.owner.empty())
        {
            self_ = op.getArgument(argument++);
            if (subprogram_)
            {
                describeValue(
                    self_,
                    "this",
                    debugPointer(llvm::dwarf::DW_TAG_pointer_type, debugClass(function.owner)),
                    debugArgument++,
                    mlir::LLVM::DIFlags::Artificial | mlir::LLVM::DIFlags::ObjectPointer
                );
            }
        }
        if (function.result.isObject())
        {
            resultSlot_ = op.getArgument(argument++);
        }
        for (const auto& [name, type] : function.parameters)
        {
            const mlir::Value value = op.getArgument(argument++);
            if (type.isScalar())
            {
                const Variable local = declareLocal(name, type, nullptr, debugArgument++);
                mlir::LLVM::StoreOp::create(builder_, here(), value, local.address);
                continue;
            }
            Variable variable{
                .address = value,
                .type = type,
                .reference = type.isObject(),
                .runtimeDimensions = {},
            };
            for (const int64_t size : type.dimensions)
            {
                if (size == unsizedDimension)
                {
                    variable.runtimeDimensions.push_back(op.getArgument(argument++));
                }
            }
            if (subprogram_)
            {
                std::vector<mlir::LLVM::DILocalVariableAttr> counts;
                counts.reserve(variable.runtimeDimensions.size());
                for (const mlir::Value count : variable.runtimeDimensions)
                {
                    counts.push_back(describeValue(
                        count,
                        "__" + std::string(name) + "_size" + std::to_string(counts.size()),
                        debugType({.kind = Type::Kind::Int, .name = {}, .dimensions = {}}),
                        0,
                        mlir::LLVM::DIFlags::Artificial
                    ));
                }
                describeValue(
                    value,
                    name,
                    debugPointer(llvm::dwarf::DW_TAG_reference_type, debugType(type, counts)),
                    debugArgument++
                );
            }
            scopes_.back()[name] = variable;
        }

        emitBody(*function.body);
        finishFunction(function.result);
        current_ = nullptr;
    }

    void emitMain(
        ASTNode& body
    )
    {
        builder_.setInsertionPointToEnd(module_->getBody());
        auto op = mlir::func::FuncOp::create(
            builder_, location(body), "main", builder_.getFunctionType({}, {builder_.getI32Type()})
        );
        beginDebugFunction(op, "main", &body, nullptr);
        entry_ = op.addEntryBlock();
        builder_.setInsertionPointToStart(entry_);
        scopes_.assign(1, {});
        current_ = nullptr;
        self_ = {};
        resultSlot_ = {};
        emitBody(body);
        if (!blockTerminated())
        {
            const mlir::Value zero =
                mlir::arith::ConstantOp::create(builder_, here(), builder_.getI32IntegerAttr(0));
            mlir::func::ReturnOp::create(builder_, here(), mlir::ValueRange{zero});
        }
    }

    [[nodiscard]] auto blockTerminated() -> bool
    {
        mlir::Block* block = builder_.getInsertionBlock();
        return !block->empty() && block->back().hasTrait<mlir::OpTrait::IsTerminator>();
    }

    void finishFunction(
        const Type& result
    )
    {
        if (blockTerminated())
        {
            return;
        }
        if (result.isScalar())
        {
            const mlir::Value zero =
                result.kind == Type::Kind::Float ? floatConstant(0.0) : constant(0);
            mlir::func::ReturnOp::create(builder_, here(), mlir::ValueRange{zero});
            return;
        }
        mlir::func::ReturnOp::create(builder_, here());
    }

    void emitBody(
        ASTNode& body
    )
    {
        for (ASTNode const* statement : children(body))
        {
            if (statement->getType() == ASTNodeType::VarDecl)
            {
                const Here inside = at(statement);
                const Type type = ProgramModel::parseType(
                    child(*statement, ASTNodeType::Type), child(*statement, ASTNodeType::DimList)
                );
                const Variable local =
                    declareLocal(child(*statement, ASTNodeType::Id)->getData(), type, statement);
                initializeStorage(local.address, type);
            }
        }
        for (ASTNode* statement : children(body))
        {
            if (statement->getType() != ASTNodeType::VarDecl)
            {
                emitStatement(*statement);
            }
        }
    }

    void removeDeadCode()
    {
        mlir::IRRewriter rewriter(builder_.getContext());
        module_->walk([&](mlir::func::FuncOp function) -> void {
            if (function.getBody().empty())
            {
                return;
            }
            (void)mlir::eraseUnreachableBlocks(rewriter, function.getBody());
            (void)mlir::runRegionDCE(rewriter, function.getBody());
        });
    }

    void startUnreachableBlock()
    {
        mlir::Region* region = builder_.getInsertionBlock()->getParent();
        auto* block = new mlir::Block();
        region->push_back(block);
        builder_.setInsertionPointToStart(block);
    }

    void emitStatements(
        ASTNode& block
    )
    {
        for (ASTNode* statement : children(block))
        {
            emitStatement(*statement);
        }
    }

    void emitStatement(
        ASTNode& statement
    )
    {
        const Here inside{here_, statement.getLine() > 0 ? location(statement) : here_};
        switch (statement.getType())
        {
        case ASTNodeType::AssignStat:
            emitAssignment(*children(statement)[0], *children(statement)[1]);
            break;
        case ASTNodeType::IfStat:
            emitIf(statement);
            break;
        case ASTNodeType::WhileStat:
            emitWhile(statement);
            break;
        case ASTNodeType::GetStat:
            emitRead(*children(statement)[0]);
            break;
        case ASTNodeType::PutStat:
            emitPrint(evaluate(*children(statement)[0]));
            tsl::NewlineOp::create(builder_, location(statement));
            break;
        case ASTNodeType::ReturnStat:
            emitReturn(statement);
            break;
        case ASTNodeType::StatBlock:
            emitStatements(statement);
            break;
        default:
            static_cast<void>(evaluate(statement));
            break;
        }
    }

    [[nodiscard]] auto truth(
        const Expr& value
    ) -> mlir::Value
    {
        if (value.type.kind == Type::Kind::Float)
        {
            return mlir::arith::CmpFOp::create(
                builder_, here(), mlir::arith::CmpFPredicate::UNE, value.value, floatConstant(0.0)
            );
        }
        return mlir::arith::CmpIOp::create(
            builder_, here(), mlir::arith::CmpIPredicate::ne, value.value, constant(0)
        );
    }

    void emitIf(
        ASTNode& statement
    )
    {
        const mlir::Value condition = truth(evaluate(*children(statement)[0]));
        mlir::Region* region = builder_.getInsertionBlock()->getParent();
        auto* thenBlock = new mlir::Block();
        auto* elseBlock = new mlir::Block();
        auto* after = new mlir::Block();
        region->push_back(thenBlock);
        region->push_back(elseBlock);
        region->push_back(after);
        mlir::cf::CondBranchOp::create(
            builder_, location(statement), condition, thenBlock, elseBlock
        );

        for (const auto& [block, body] : {
                 std::pair{thenBlock, children(statement)[1]},
                 std::pair{elseBlock, children(statement)[2]},
             })
        {
            builder_.setInsertionPointToStart(block);
            emitStatements(*body);
            if (!blockTerminated())
            {
                mlir::cf::BranchOp::create(builder_, here(), after);
            }
        }
        builder_.setInsertionPointToStart(after);
    }

    void emitWhile(
        ASTNode& statement
    )
    {
        mlir::Region* region = builder_.getInsertionBlock()->getParent();
        auto* header = new mlir::Block();
        auto* body = new mlir::Block();
        auto* after = new mlir::Block();
        region->push_back(header);
        region->push_back(body);
        region->push_back(after);
        mlir::cf::BranchOp::create(builder_, location(statement), header);

        builder_.setInsertionPointToStart(header);
        const mlir::Value condition = truth(evaluate(*children(statement)[0]));
        mlir::cf::CondBranchOp::create(builder_, here(), condition, body, after);

        builder_.setInsertionPointToStart(body);
        emitStatements(*children(statement)[1]);
        if (!blockTerminated())
        {
            mlir::cf::BranchOp::create(builder_, here(), header);
        }
        builder_.setInsertionPointToStart(after);
    }

    void emitReturn(
        ASTNode& statement
    )
    {
        std::optional<Expr> result;
        if (!children(statement).empty())
        {
            result = evaluate(*children(statement)[0]);
        }
        if (current_ == nullptr)
        {
            const mlir::Value zero =
                mlir::arith::ConstantOp::create(builder_, here(), builder_.getI32IntegerAttr(0));
            mlir::func::ReturnOp::create(builder_, here(), mlir::ValueRange{zero});
        }
        else if (result && current_->result.isObject())
        {
            copyObject(resultSlot_, current_->result, *result);
            mlir::func::ReturnOp::create(builder_, here());
        }
        else if (result && current_->result.isScalar())
        {
            mlir::func::ReturnOp::create(
                builder_, here(), mlir::ValueRange{convert(*result, current_->result.kind)}
            );
        }
        else
        {
            mlir::func::ReturnOp::create(builder_, here());
        }
        startUnreachableBlock();
    }

    void emitRead(
        ASTNode& target
    )
    {
        const Expr place = address(target);
        const mlir::Value value =
            tsl::ReadOp::create(builder_, location(target), storageType(place.type));
        mlir::LLVM::StoreOp::create(builder_, here(), value, place.value);
    }

    [[nodiscard]] auto convert(
        const Expr& value, Type::Kind kind
    ) -> mlir::Value
    {
        if (value.type.kind == kind)
        {
            return value.value;
        }
        if (kind == Type::Kind::Float)
        {
            return mlir::arith::SIToFPOp::create(builder_, here(), f64(), value.value);
        }
        return mlir::arith::FPToSIOp::create(builder_, here(), i64(), value.value);
    }

    void emitAssignment(
        ASTNode& target, ASTNode& source
    )
    {
        const Expr place = address(target);
        const Expr value = evaluate(source);
        if (place.type.isScalar())
        {
            mlir::LLVM::StoreOp::create(
                builder_, location(target), convert(value, place.type.kind), place.value
            );
        }
        else if (place.type.isObject())
        {
            copyObject(place.value, place.type, value, place.reference);
        }
        else
        {
            copyBytes(place.value, value.value, place.type);
        }
    }

    void copyBytes(
        mlir::Value destination, mlir::Value source, const Type& type
    )
    {
        mlir::LLVM::MemcpyOp::create(builder_, here(), destination, source, sizeOf(type), false);
    }

    [[nodiscard]] auto sizeOf(
        const Type& type
    ) -> mlir::Value
    {
        const mlir::Value null = mlir::LLVM::ZeroOp::create(builder_, here(), pointer());
        const mlir::Value end = mlir::LLVM::GEPOp::create(
            builder_,
            here(),
            pointer(),
            storageType(type),
            null,
            llvm::ArrayRef<mlir::LLVM::GEPArg>{1}
        );
        return mlir::LLVM::PtrToIntOp::create(builder_, here(), i64(), end);
    }

    void copyObject(
        mlir::Value destination,
        const Type& type,
        const Expr& source,
        bool destinationReference = false
    )
    {
        const Class& info = model_.classNamed(type.name);
        for (const Field& field : info.layout)
        {
            const mlir::Value to =
                fieldAddress(destination, type.name, field.key, destinationReference);
            const mlir::Value from = fieldAddress(
                source.value,
                source.type.name,
                field.key,
                source.reference || source.type.name != type.name
            );
            if (field.type.isScalar())
            {
                const mlir::Value value =
                    mlir::LLVM::LoadOp::create(builder_, here(), storageType(field.type), from);
                mlir::LLVM::StoreOp::create(builder_, here(), value, to);
            }
            else
            {
                copyBytes(to, from, field.type);
            }
        }
    }

    void emitPrint(
        const Expr& value
    )
    {
        if (value.type.isScalar())
        {
            tsl::WriteOp::create(builder_, here(), value.value);
            return;
        }
        if (value.type.isArray())
        {
            printArray(value.value, value.type, value.runtimeDimensions, 0);
            return;
        }
        mlir::func::CallOp::create(
            builder_, here(), objectPrinter(value.type.name), mlir::ValueRange{value.value}
        );
    }

    void printArray(
        mlir::Value base,
        const Type& type,
        const std::vector<mlir::Value>& runtime,
        size_t dimension
    )
    {
        std::vector<mlir::Value> sizes;
        size_t next = 0;
        sizes.reserve(type.dimensions.size());
        for (const int64_t size : type.dimensions)
        {
            sizes.push_back(size == unsizedDimension ? runtime.at(next++) : constant(size));
        }
        printDimension(base, type, sizes, dimension, constant(0));
    }

    void printDimension(
        mlir::Value base,
        const Type& type,
        const std::vector<mlir::Value>& sizes,
        size_t dimension,
        mlir::Value offset
    )
    {
        tsl::WriteTextOp::create(builder_, here(), builder_.getStringAttr("["));
        loop(sizes[dimension], [&](mlir::Value index) -> void {
            mlir::Region* region = builder_.getInsertionBlock()->getParent();
            auto* separator = new mlir::Block();
            auto* item = new mlir::Block();
            region->push_back(separator);
            region->push_back(item);
            const mlir::Value first = mlir::arith::CmpIOp::create(
                builder_, here(), mlir::arith::CmpIPredicate::eq, index, constant(0)
            );
            mlir::cf::CondBranchOp::create(builder_, here(), first, item, separator);
            builder_.setInsertionPointToStart(separator);
            tsl::WriteTextOp::create(builder_, here(), builder_.getStringAttr(", "));
            mlir::cf::BranchOp::create(builder_, here(), item);
            builder_.setInsertionPointToStart(item);

            const mlir::Value scaled =
                mlir::arith::MulIOp::create(builder_, here(), offset, sizes[dimension]);
            const mlir::Value position =
                mlir::arith::AddIOp::create(builder_, here(), scaled, index);
            if (dimension + 1 < sizes.size())
            {
                printDimension(base, type, sizes, dimension + 1, position);
                return;
            }
            const mlir::Value element = mlir::LLVM::GEPOp::create(
                builder_,
                here(),
                pointer(),
                elementType(type),
                base,
                llvm::ArrayRef<mlir::LLVM::GEPArg>{position}
            );
            const Type elementType = type.element();
            if (elementType.isScalar())
            {
                emitPrint(
                    Expr{
                        .value = mlir::LLVM::LoadOp::create(
                            builder_, here(), storageType(elementType), element
                        ),
                        .type = elementType,
                        .reference = false,
                        .runtimeDimensions = {},
                    }
                );
            }
            else
            {
                emitPrint(
                    Expr{
                        .value = element,
                        .type = elementType,
                        .reference = false,
                        .runtimeDimensions = {},
                    }
                );
            }
        });
        tsl::WriteTextOp::create(builder_, here(), builder_.getStringAttr("]"));
    }

    auto objectPrinter(
        std::string_view className
    ) -> mlir::func::FuncOp
    {
        const Here outside = at(model_.classNamed(className).definition);
        const std::string symbol = "print." + std::string(className);
        if (auto existing = lookupFunction(symbol))
        {
            return existing;
        }
        const Class& info = model_.classNamed(className);
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToEnd(module_->getBody());
        auto function = mlir::func::FuncOp::create(
            builder_, here(), symbol, builder_.getFunctionType({pointer()}, {})
        );
        function.setPrivate();
        function->setAttr(generatedAttribute, builder_.getUnitAttr());
        builder_.setInsertionPointToStart(function.addEntryBlock());
        const mlir::Value self = function.getArgument(0);
        tsl::WriteTextOp::create(
            builder_, here(), builder_.getStringAttr(std::string(className) + "{")
        );
        for (size_t i = 0; i < info.layout.size(); ++i)
        {
            const Field& field = info.layout[i];
            const std::string label =
                std::string(i == 0 ? "" : ", ") + std::string(field.name) + "=";
            tsl::WriteTextOp::create(builder_, here(), builder_.getStringAttr(label));
            const mlir::Value place = fieldAddress(self, className, field.key, true);
            if (field.type.isScalar())
            {
                emitPrint(
                    Expr{
                        .value = mlir::LLVM::LoadOp::create(
                            builder_, here(), storageType(field.type), place
                        ),
                        .type = field.type,
                        .reference = false,
                        .runtimeDimensions = {},
                    }
                );
            }
            else
            {
                emitPrint(
                    Expr{
                        .value = place,
                        .type = field.type,
                        .reference = false,
                        .runtimeDimensions = {},
                    }
                );
            }
        }
        tsl::WriteTextOp::create(builder_, here(), builder_.getStringAttr("}"));
        mlir::func::ReturnOp::create(builder_, here());
        return function;
    }

    [[nodiscard]] auto lookupVariable(
        std::string_view name
    ) -> const Variable*
    {
        for (auto& scope : std::views::reverse(scopes_))
        {
            if (const auto found = scope.find(name); found != scope.end())
            {
                return &found->second;
            }
        }
        return nullptr;
    }

    [[nodiscard]] auto load(
        const Expr& place
    ) -> Expr
    {
        if (!place.type.isScalar())
        {
            return place;
        }
        return Expr{
            .value =
                mlir::LLVM::LoadOp::create(builder_, here(), storageType(place.type), place.value),
            .type = place.type,
            .reference = false,
            .runtimeDimensions = {},
        };
    }

    [[nodiscard]] auto nameAddress(
        const ASTNode& id
    ) -> Expr
    {
        if (const Variable* variable =
                resolution_.fields.contains(&id) ? nullptr : lookupVariable(id.getData()))
        {
            return Expr{
                .value = variable->address,
                .type = variable->type,
                .reference = variable->reference,
                .runtimeDimensions = variable->runtimeDimensions,
            };
        }
        const Field* field = resolvedField(id, current_->owner);
        if (field == nullptr)
        {
            return invalid();
        }
        return Expr{
            .value = fieldAddress(self_, current_->owner, field->key, true),
            .type = field->type,
            .reference = false,
            .runtimeDimensions = {},
        };
    }

    void checkBounds(
        mlir::Value index, mlir::Value size
    )
    {
        const mlir::Value outside = mlir::arith::CmpIOp::create(
            builder_, here(), mlir::arith::CmpIPredicate::uge, index, size
        );
        trapIf(outside, "tsl_index_error");
    }

    void trapIf(
        mlir::Value condition, llvm::StringRef handler
    )
    {
        mlir::Region* region = builder_.getInsertionBlock()->getParent();
        auto* failure = new mlir::Block();
        auto* after = new mlir::Block();
        region->push_back(failure);
        region->push_back(after);
        mlir::cf::CondBranchOp::create(builder_, here(), condition, failure, after);
        builder_.setInsertionPointToStart(failure);
        mlir::func::CallOp::create(
            builder_, here(), handler, mlir::TypeRange{}, mlir::ValueRange{}
        );
        mlir::LLVM::UnreachableOp::create(builder_, here());
        builder_.setInsertionPointToStart(after);
    }

    [[nodiscard]] auto indexAddress(
        const Expr& array, const ASTNode& indices
    ) -> Expr
    {
        std::vector<mlir::Value> sizes;
        size_t next = 0;
        sizes.reserve(array.type.dimensions.size());
        for (const int64_t size : array.type.dimensions)
        {
            sizes.push_back(
                size == unsizedDimension ? array.runtimeDimensions.at(next++) : constant(size)
            );
        }
        mlir::Value position = constant(0);
        size_t dimension = 0;
        for (const ASTNode* index : children(indices))
        {
            const mlir::Value value = convert(evaluate(*children(*index)[0]), Type::Kind::Int);
            checkBounds(value, sizes[dimension]);
            position = mlir::arith::MulIOp::create(builder_, here(), position, sizes[dimension]);
            position = mlir::arith::AddIOp::create(builder_, here(), position, value);
            ++dimension;
        }
        Type type = array.type;
        type.dimensions.erase(
            type.dimensions.begin(),
            type.dimensions.begin() + static_cast<std::ptrdiff_t>(dimension)
        );
        for (size_t rest = dimension; rest < sizes.size(); ++rest)
        {
            position = mlir::arith::MulIOp::create(builder_, here(), position, sizes[rest]);
        }
        const mlir::Value element = mlir::LLVM::GEPOp::create(
            builder_,
            here(),
            pointer(),
            elementType(array.type),
            array.value,
            llvm::ArrayRef<mlir::LLVM::GEPArg>{position}
        );
        std::vector<mlir::Value> runtime;
        for (size_t rest = dimension; rest < sizes.size(); ++rest)
        {
            if (array.type.dimensions[rest] == unsizedDimension)
            {
                runtime.push_back(sizes[rest]);
            }
        }
        return Expr{
            .value = element,
            .type = type,
            .reference = false,
            .runtimeDimensions = runtime,
        };
    }

    [[nodiscard]] auto memberAddress(
        const Expr& object, const ASTNode& member
    ) -> Expr
    {
        const Field* field = resolvedField(member, object.type.name);
        if (field == nullptr)
        {
            return invalid();
        }
        Expr place{
            .value = fieldAddress(object.value, object.type.name, field->key, object.reference),
            .type = field->type,
            .reference = false,
            .runtimeDimensions = {},
        };
        if (member.getType() == ASTNodeType::DataMember)
        {
            return indexAddress(place, *children(member)[1]);
        }
        return place;
    }

    [[nodiscard]] auto address(
        const ASTNode& node
    ) -> Expr
    {
        switch (node.getType())
        {
        case ASTNodeType::Id:
            return nameAddress(node);
        case ASTNodeType::DataMember:
            return indexAddress(nameAddress(*children(node)[0]), *children(node)[1]);
        case ASTNodeType::Dot: {
            const Expr object = evaluate(*children(node)[0]);
            return memberAddress(object, *children(node)[1]);
        }
        default:
            return evaluate(node);
        }
    }

    void internalError(
        const ASTNode& node, std::string_view what
    )
    {
        mlir::emitError(location(node), "internal error: ") << what;
        failed_ = true;
    }

    [[nodiscard]] auto typeOf(
        const ASTNode& node
    ) -> Type
    {
        const auto found = resolution_.types.find(&node);
        if (found == resolution_.types.end())
        {
            internalError(node, "expression without a type");
            return {.kind = Type::Kind::Int, .name = {}, .dimensions = {}};
        }
        Type type = ProgramModel::namedType(found->second.name);
        for (const int size : found->second.dimensions)
        {
            type.dimensions.push_back(size == 0 ? unsizedDimension : size);
        }
        return type;
    }

    [[nodiscard]] auto resolvedField(
        const ASTNode& node, std::string_view className
    ) -> const Field*
    {
        const auto found = resolution_.fields.find(&node);
        const Field* field = found == resolution_.fields.end()
                                 ? nullptr
                                 : ProgramModel::field(model_.classNamed(className), found->second);
        if (field == nullptr)
        {
            internalError(node, "field without a resolved owner");
        }
        return field;
    }

    [[nodiscard]] auto invalid() -> Expr
    {
        return Expr{
            .value = constant(0),
            .type = {.kind = Type::Kind::Int, .name = {}, .dimensions = {}},
            .reference = false,
            .runtimeDimensions = {},
        };
    }

    [[nodiscard]] auto evaluate(
        const ASTNode& node
    ) -> Expr
    {
        Expr value = compute(node);
        value.type = typeOf(node);
        return value;
    }

    [[nodiscard]] auto compute(
        const ASTNode& node
    ) -> Expr
    {
        switch (node.getType())
        {
        case ASTNodeType::IntLit: {
            int64_t value = 0;
            const std::string_view text = node.getData();
            std::from_chars(text.data(), text.data() + text.size(), value);
            return Expr{
                .value = constant(value),
                .type = {.kind = Type::Kind::Int, .name = {}, .dimensions = {}},
                .reference = false,
                .runtimeDimensions = {},
            };
        }
        case ASTNodeType::FloatLit: {
            double value = 0.0;
            const std::string_view text = node.getData();
            std::from_chars(text.data(), text.data() + text.size(), value);
            return Expr{
                .value = floatConstant(value),
                .type = {.kind = Type::Kind::Float, .name = {}, .dimensions = {}},
                .reference = false,
                .runtimeDimensions = {},
            };
        }
        case ASTNodeType::Id:
        case ASTNodeType::DataMember:
            return load(address(node));
        case ASTNodeType::Dot: {
            const Expr object = evaluate(*children(node)[0]);
            const ASTNode& member = *children(node)[1];
            if (member.getType() == ASTNodeType::FCall)
            {
                return call(member, &object);
            }
            return load(memberAddress(object, member));
        }
        case ASTNodeType::FCall:
            return call(node, nullptr);
        case ASTNodeType::AddOp:
        case ASTNodeType::MultOp:
        case ASTNodeType::RelOp:
            return binary(node);
        case ASTNodeType::LogicOp:
            return logical(node);
        case ASTNodeType::Not: {
            const mlir::Value isZero = mlir::arith::XOrIOp::create(
                builder_,
                here(),
                truth(evaluate(*children(node)[0])),
                mlir::arith::ConstantOp::create(builder_, here(), builder_.getBoolAttr(true))
            );
            return boolean(isZero);
        }
        case ASTNodeType::Sign: {
            Expr value = evaluate(*children(node)[0]);
            if (node.getOperator() != Operator::Minus)
            {
                return value;
            }
            const mlir::Value negated =
                value.type.kind == Type::Kind::Float
                    ? mlir::Value(mlir::arith::NegFOp::create(builder_, here(), value.value))
                    : mlir::Value(
                          mlir::arith::SubIOp::create(builder_, here(), constant(0), value.value)
                      );
            return Expr{
                .value = negated,
                .type = value.type,
                .reference = false,
                .runtimeDimensions = {},
            };
        }
        default:
            return invalid();
        }
    }

    [[nodiscard]] auto boolean(
        mlir::Value bit
    ) -> Expr
    {
        return Expr{
            .value = mlir::arith::ExtUIOp::create(builder_, here(), i64(), bit),
            .type = {.kind = Type::Kind::Int, .name = {}, .dimensions = {}},
            .reference = false,
            .runtimeDimensions = {},
        };
    }

    [[nodiscard]] auto logical(
        const ASTNode& node
    ) -> Expr
    {
        const bool conjunction = node.getOperator() == Operator::And;
        const mlir::Value left = truth(evaluate(*children(node)[0]));
        const mlir::Value decided =
            mlir::arith::ConstantOp::create(builder_, here(), builder_.getBoolAttr(!conjunction));
        mlir::Region* region = builder_.getInsertionBlock()->getParent();
        auto* rightBlock = new mlir::Block();
        auto* after = new mlir::Block();
        after->addArgument(i1(), here());
        region->push_back(rightBlock);
        region->push_back(after);
        if (conjunction)
        {
            mlir::cf::CondBranchOp::create(
                builder_,
                location(node),
                left,
                rightBlock,
                mlir::ValueRange{},
                after,
                mlir::ValueRange{decided}
            );
        }
        else
        {
            mlir::cf::CondBranchOp::create(
                builder_,
                location(node),
                left,
                after,
                mlir::ValueRange{decided},
                rightBlock,
                mlir::ValueRange{}
            );
        }
        builder_.setInsertionPointToStart(rightBlock);
        const mlir::Value right = truth(evaluate(*children(node)[1]));
        mlir::cf::BranchOp::create(builder_, here(), after, mlir::ValueRange{right});
        builder_.setInsertionPointToStart(after);
        return boolean(after->getArgument(0));
    }

    [[nodiscard]] auto binary(
        const ASTNode& node
    ) -> Expr
    {
        const bool relational = node.getType() == ASTNodeType::RelOp;
        const Expr left = evaluate(*children(node)[0]);
        const Expr right = evaluate(*children(node)[1]);

        const bool floating =
            left.type.kind == Type::Kind::Float || right.type.kind == Type::Kind::Float;
        const Type::Kind kind = floating ? Type::Kind::Float : Type::Kind::Int;
        const mlir::Value a = convert(left, kind);
        const mlir::Value b = convert(right, kind);
        const Type type{.kind = kind, .name = {}, .dimensions = {}};

        if (relational)
        {
            return boolean(compare(node.getOperator(), a, b, floating));
        }

        mlir::Value result;
        if (node.getType() == ASTNodeType::AddOp)
        {
            const bool plus = node.getOperator() == Operator::Plus;
            if (floating)
            {
                result = plus ? mlir::Value(mlir::arith::AddFOp::create(builder_, here(), a, b))
                              : mlir::Value(mlir::arith::SubFOp::create(builder_, here(), a, b));
            }
            else
            {
                result = plus ? mlir::Value(mlir::arith::AddIOp::create(builder_, here(), a, b))
                              : mlir::Value(mlir::arith::SubIOp::create(builder_, here(), a, b));
            }
        }
        else if (node.getOperator() == Operator::Times)
        {
            result = floating ? mlir::Value(mlir::arith::MulFOp::create(builder_, here(), a, b))
                              : mlir::Value(mlir::arith::MulIOp::create(builder_, here(), a, b));
        }
        else
        {
            const mlir::Value isZero =
                floating ? mlir::Value(
                               mlir::arith::CmpFOp::create(
                                   builder_,
                                   here(),
                                   mlir::arith::CmpFPredicate::OEQ,
                                   b,
                                   floatConstant(0.0)
                               )
                           )
                         : mlir::Value(
                               mlir::arith::CmpIOp::create(
                                   builder_, here(), mlir::arith::CmpIPredicate::eq, b, constant(0)
                               )
                           );
            trapIf(isZero, "tsl_division_error");
            result = floating ? mlir::Value(mlir::arith::DivFOp::create(builder_, here(), a, b))
                              : integerDivision(a, b);
        }
        return Expr{.value = result, .type = type, .reference = false, .runtimeDimensions = {}};
    }

    [[nodiscard]] auto integerDivision(
        mlir::Value dividend, mlir::Value divisor
    ) -> mlir::Value
    {
        const mlir::Value byMinusOne = mlir::arith::CmpIOp::create(
            builder_, here(), mlir::arith::CmpIPredicate::eq, divisor, constant(-1)
        );
        const mlir::Value safeDivisor =
            mlir::arith::SelectOp::create(builder_, here(), byMinusOne, constant(1), divisor);
        const mlir::Value quotient =
            mlir::arith::DivSIOp::create(builder_, here(), dividend, safeDivisor);
        const mlir::Value negated =
            mlir::arith::SubIOp::create(builder_, here(), constant(0), dividend);
        return mlir::arith::SelectOp::create(builder_, here(), byMinusOne, negated, quotient);
    }

    [[nodiscard]] auto compare(
        Operator op, mlir::Value a, mlir::Value b, bool floating
    ) -> mlir::Value
    {
        if (floating)
        {
            mlir::arith::CmpFPredicate predicate{};
            switch (op)
            {
            case Operator::Equal:
                predicate = mlir::arith::CmpFPredicate::OEQ;
                break;
            case Operator::NotEqual:
                predicate = mlir::arith::CmpFPredicate::UNE;
                break;
            case Operator::Less:
                predicate = mlir::arith::CmpFPredicate::OLT;
                break;
            case Operator::Greater:
                predicate = mlir::arith::CmpFPredicate::OGT;
                break;
            case Operator::LessEqual:
                predicate = mlir::arith::CmpFPredicate::OLE;
                break;
            default:
                predicate = mlir::arith::CmpFPredicate::OGE;
                break;
            }
            return mlir::arith::CmpFOp::create(builder_, here(), predicate, a, b);
        }
        mlir::arith::CmpIPredicate predicate{};
        switch (op)
        {
        case Operator::Equal:
            predicate = mlir::arith::CmpIPredicate::eq;
            break;
        case Operator::NotEqual:
            predicate = mlir::arith::CmpIPredicate::ne;
            break;
        case Operator::Less:
            predicate = mlir::arith::CmpIPredicate::slt;
            break;
        case Operator::Greater:
            predicate = mlir::arith::CmpIPredicate::sgt;
            break;
        case Operator::LessEqual:
            predicate = mlir::arith::CmpIPredicate::sle;
            break;
        default:
            predicate = mlir::arith::CmpIPredicate::sge;
            break;
        }
        return mlir::arith::CmpIOp::create(builder_, here(), predicate, a, b);
    }

    [[nodiscard]] auto call(
        const ASTNode& node, const Expr* receiver
    ) -> Expr
    {
        std::vector<Expr> arguments;
        for (const ASTNode* argument : children(*children(node)[0]))
        {
            arguments.push_back(evaluate(*argument));
        }

        const auto resolved = resolution_.calls.find(&node);
        const Function* target =
            resolved == resolution_.calls.end() ? nullptr : model_.function(resolved->second);
        if (target == nullptr)
        {
            internalError(node, "call without a resolved target");
            return invalid();
        }

        std::optional<Expr> object;
        if (receiver != nullptr)
        {
            object = *receiver;
        }
        else if (!target->owner.empty())
        {
            object = Expr{
                .value = self_,
                .type = {.kind = Type::Kind::Class, .name = current_->owner, .dimensions = {}},
                .reference = true,
                .runtimeDimensions = {},
            };
        }

        std::vector<mlir::Value> operands;
        mlir::Value resultSlot;
        if (target->result.isObject())
        {
            resultSlot = declareLocal("", target->result).address;
            initializeStorage(resultSlot, target->result);
        }
        if (resultSlot)
        {
            operands.push_back(resultSlot);
        }
        for (size_t i = 0; i < arguments.size(); ++i)
        {
            const Type& parameter = target->parameters[i].second;
            if (parameter.isScalar())
            {
                operands.push_back(convert(arguments[i], parameter.kind));
                continue;
            }
            operands.push_back(arguments[i].value);
            size_t next = 0;
            for (size_t d = 0; d < parameter.dimensions.size(); ++d)
            {
                if (parameter.dimensions[d] != unsizedDimension)
                {
                    continue;
                }
                const int64_t known = arguments[i].type.dimensions[d];
                operands.push_back(
                    known == unsizedDimension ? arguments[i].runtimeDimensions.at(next++)
                                              : constant(known)
                );
            }
        }

        std::vector<mlir::Type> results;
        if (target->result.isScalar())
        {
            results.push_back(storageType(target->result));
        }
        const mlir::func::FuncOp callee = declareFunction(*target);
        mlir::Value value;
        if (object && object->reference)
        {
            auto dispatch = tsl::DispatchOp::create(
                builder_,
                location(node),
                results.empty() ? mlir::Type() : results.front(),
                mlir::FlatSymbolRefAttr::get(&context_, object->type.name),
                builder_.getStringAttr(target->key),
                object->value,
                operands
            );
            if (!results.empty())
            {
                value = dispatch.getResult();
            }
        }
        else
        {
            std::vector<mlir::Value> all;
            if (object)
            {
                all.push_back(object->value);
            }
            all.insert(all.end(), operands.begin(), operands.end());
            auto op = mlir::func::CallOp::create(builder_, location(node), callee, all);
            if (!results.empty())
            {
                value = op.getResult(0);
            }
        }
        if (resultSlot)
        {
            return Expr{
                .value = resultSlot,
                .type = target->result,
                .reference = false,
                .runtimeDimensions = {},
            };
        }
        if (!value)
        {
            return Expr{
                .value = constant(0),
                .type = {.kind = Type::Kind::Void, .name = {}, .dimensions = {}},
                .reference = false,
                .runtimeDimensions = {},
            };
        }
        return Expr{
            .value = value,
            .type = target->result,
            .reference = false,
            .runtimeDimensions = {},
        };
    }
};

} // namespace

auto generateModule(
    mlir::MLIRContext& context,
    ASTNode& program,
    const Resolution& resolution,
    const SourceMap& sources,
    bool hasMain,
    bool debugInfo
) -> mlir::OwningOpRef<mlir::ModuleOp>
{
    loadDialects(context);
    const ProgramModel model(program);
    return Generator(context, model, resolution, sources, debugInfo).run(program, hasMain);
}

void loadDialects(
    mlir::MLIRContext& context
)
{
    context.loadDialect<
        mlir::arith::ArithDialect,
        mlir::cf::ControlFlowDialect,
        mlir::func::FuncDialect,
        mlir::LLVM::LLVMDialect,
        tsl::TslDialect>();
}

} // namespace tesselate
