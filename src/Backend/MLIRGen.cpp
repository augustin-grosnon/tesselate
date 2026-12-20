#include "tesselate/Backend/MLIRGen.hpp"

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Dialect/Tsl.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/StringRef.h>
#include <llvm/Support/raw_ostream.h>
#include <map>
#include <mlir/Dialect/Arith/IR/Arith.h>
#include <mlir/Dialect/ControlFlow/IR/ControlFlow.h>
#include <mlir/Dialect/ControlFlow/IR/ControlFlowOps.h>
#include <mlir/Dialect/Func/IR/FuncOps.h>
#include <mlir/Dialect/LLVMIR/LLVMDialect.h>
#include <mlir/Dialect/LLVMIR/LLVMTypes.h>
#include <mlir/IR/Attributes.h>
#include <mlir/IR/Block.h>
#include <mlir/IR/Builders.h>
#include <mlir/IR/BuiltinAttributes.h>
#include <mlir/IR/BuiltinOps.h>
#include <mlir/IR/BuiltinTypes.h>
#include <mlir/IR/MLIRContext.h>
#include <mlir/IR/OpDefinition.h>
#include <mlir/IR/OwningOpRef.h>
#include <mlir/IR/Region.h>
#include <mlir/IR/Value.h>
#include <mlir/IR/Verifier.h>
#include <mlir/Support/LLVM.h>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tesselate
{

namespace
{

constexpr int64_t unsizedDimension = -1;

struct Type
{
    enum class Kind : uint8_t
    {
        Int,
        Float,
        Class,
        Void
    };

    Kind kind = Kind::Void;
    std::string_view name;
    std::vector<int64_t> dimensions;

    [[nodiscard]] auto isArray() const -> bool
    {
        return !dimensions.empty();
    }

    [[nodiscard]] auto isObject() const -> bool
    {
        return kind == Kind::Class && !isArray();
    }

    [[nodiscard]] auto isScalar() const -> bool
    {
        return (kind == Kind::Int || kind == Kind::Float) && !isArray();
    }

    [[nodiscard]] auto element() const -> Type
    {
        return {.kind = kind, .name = name, .dimensions = {}};
    }

    [[nodiscard]] auto token() const -> std::string
    {
        std::string text;
        switch (kind)
        {
        case Kind::Int:
            text = "int";
            break;
        case Kind::Float:
            text = "float";
            break;
        case Kind::Class:
            text = std::string(name);
            break;
        case Kind::Void:
            text = "void";
            break;
        }
        for (size_t i = 0; i < dimensions.size(); ++i)
        {
            text += "[]";
        }
        return text;
    }
};

struct Field
{
    std::string key;
    std::string_view name;
    Type type;
};

struct Function
{
    std::string_view name;
    std::string_view owner;
    Type result;
    std::vector<std::pair<std::string_view, Type>> parameters;
    ASTNode* body = nullptr;
    std::string key;
    std::string symbol;
};

struct Class
{
    std::string_view name;
    int64_t id = 0;
    std::vector<std::string_view> bases;
    std::vector<Field> ownFields;
    std::vector<Field> layout;
    std::vector<Function*> methods;
    std::set<std::string_view> ancestors;
    mlir::LLVM::LLVMStructType structType;
};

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
        mlir::MLIRContext& context, std::string_view fileName
    )
        : context_(context)
        , builder_(&context)
        , fileName_(fileName)
    {
    }

    auto run(
        ASTNode& program
    ) -> mlir::OwningOpRef<mlir::ModuleOp>
    {
        module_ = mlir::ModuleOp::create(location(program));
        builder_.setInsertionPointToEnd(module_->getBody());
        declareRuntime();
        collectClasses(program);
        collectFunctions(program);
        emitClasses();
        for (auto& function : functions_)
        {
            emitFunction(function);
        }
        emitMain(*children(program).back());
        if (mlir::failed(mlir::verify(*module_)))
        {
            module_->print(llvm::errs());
            return {};
        }
        return std::move(module_);
    }

private:

    mlir::MLIRContext& context_;
    mlir::OpBuilder builder_;
    std::string_view fileName_;
    mlir::OwningOpRef<mlir::ModuleOp> module_;
    std::map<std::string_view, Class, std::less<>> classes_;
    std::vector<std::string_view> classOrder_;
    std::vector<Function> functions_;
    std::unordered_map<ASTNode*, size_t> definitionIndex_;
    std::vector<std::map<std::string_view, Variable, std::less<>>> scopes_;
    const Function* current_ = nullptr;
    mlir::Value self_;
    mlir::Value resultSlot_;
    mlir::Block* entry_ = nullptr;
    std::set<std::string, std::less<>> helpers_;

    [[nodiscard]] auto location(
        const ASTNode& node
    ) -> mlir::Location
    {
        return mlir::FileLineColLoc::get(
            &context_,
            fileName_,
            static_cast<unsigned>(node.getLine()),
            static_cast<unsigned>(node.getColumn())
        );
    }

    [[nodiscard]] auto unknown() -> mlir::Location
    {
        return builder_.getUnknownLoc();
    }

    [[nodiscard]] auto i1() -> mlir::Type
    {
        return builder_.getI1Type();
    }

    [[nodiscard]] auto i8() -> mlir::Type
    {
        return builder_.getI8Type();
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
        return mlir::arith::ConstantOp::create(
            builder_, unknown(), builder_.getI64IntegerAttr(value)
        );
    }

    [[nodiscard]] auto floatConstant(
        double value
    ) -> mlir::Value
    {
        return mlir::arith::ConstantOp::create(
            builder_, unknown(), builder_.getF64FloatAttr(value)
        );
    }

    void declareRuntime()
    {
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToStart(module_->getBody());
        for (const char* name : {"tsl_index_error", "tsl_division_error"})
        {
            auto function = mlir::func::FuncOp::create(
                builder_, unknown(), name, builder_.getFunctionType({}, {})
            );
            function.setPrivate();
        }
    }

    [[nodiscard]] static auto parseType(
        const ASTNode* typeNode, const ASTNode* dimensions
    ) -> Type
    {
        Type type;
        const std::string_view name = typeNode != nullptr ? typeNode->getData() : "void";
        if (name == "int")
        {
            type.kind = Type::Kind::Int;
        }
        else if (name == "float")
        {
            type.kind = Type::Kind::Float;
        }
        else if (name == "void" || name.empty())
        {
            type.kind = Type::Kind::Void;
        }
        else
        {
            type.kind = Type::Kind::Class;
            type.name = name;
        }
        if (dimensions != nullptr)
        {
            for (const ASTNode* dimension : children(*dimensions))
            {
                int64_t size = unsizedDimension;
                const std::string_view text = dimension->getData();
                if (!text.empty())
                {
                    std::from_chars(text.data(), text.data() + text.size(), size);
                }
                type.dimensions.push_back(size);
            }
        }
        return type;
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
            element = classes_.at(type.name).structType;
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

    void collectClasses(
        ASTNode& program
    )
    {
        int64_t nextId = 1;
        for (ASTNode const* declaration : children(*children(program)[0]))
        {
            Class info;
            info.name = child(*declaration, ASTNodeType::Id)->getData();
            info.id = nextId++;
            if (const ASTNode* bases = child(*declaration, ASTNodeType::InherList))
            {
                for (const ASTNode* base : children(*bases))
                {
                    info.bases.push_back(base->getData());
                }
            }
            for (const ASTNode* member : children(*child(*declaration, ASTNodeType::MembList)))
            {
                const ASTNode* variable = child(*member, ASTNodeType::VarDecl);
                if (variable == nullptr)
                {
                    continue;
                }
                const std::string_view name = child(*variable, ASTNodeType::Id)->getData();
                info.ownFields.push_back(
                    Field{
                        .key = std::string(info.name) + "." + std::string(name),
                        .name = name,
                        .type = parseType(
                            child(*variable, ASTNodeType::Type),
                            child(*variable, ASTNodeType::DimList)
                        )}
                );
            }
            info.structType = mlir::LLVM::LLVMStructType::getIdentified(
                &context_, "class." + std::string(info.name)
            );
            classOrder_.push_back(info.name);
            classes_.emplace(info.name, std::move(info));
        }

        for (const std::string_view name : classOrder_)
        {
            computeLayout(classes_.at(name));
        }
        for (const std::string_view name : classOrder_)
        {
            Class& info = classes_.at(name);
            std::vector<mlir::Type> body{i64()};
            for (const Field& field : info.layout)
            {
                body.push_back(storageType(field.type));
            }
            static_cast<void>(info.structType.setBody(body, false));
        }
    }

    void computeLayout(
        Class& info
    )
    {
        if (!info.layout.empty() || !info.ancestors.empty())
        {
            return;
        }
        std::set<std::string, std::less<>> seen;
        for (const std::string_view baseName : info.bases)
        {
            auto found = classes_.find(baseName);
            if (found == classes_.end())
            {
                continue;
            }
            Class& base = found->second;
            computeLayout(base);
            info.ancestors.insert(base.name);
            info.ancestors.insert(base.ancestors.begin(), base.ancestors.end());
            for (const Field& field : base.layout)
            {
                if (seen.insert(field.key).second)
                {
                    info.layout.push_back(field);
                }
            }
        }
        for (const Field& field : info.ownFields)
        {
            info.layout.push_back(field);
        }
    }

    [[nodiscard]] static auto signatureKey(
        const Function& function
    ) -> std::string
    {
        std::string key = std::string(function.name) + "(";
        for (size_t i = 0; i < function.parameters.size(); ++i)
        {
            key += (i == 0 ? "" : ",") + function.parameters[i].second.token();
        }
        return key + ")";
    }

    void collectFunctions(
        ASTNode& program
    )
    {
        for (ASTNode const* definition : children(*children(program)[1]))
        {
            Function function;
            function.result = parseType(child(*definition, ASTNodeType::Type), nullptr);
            const ASTNode* scope = child(*definition, ASTNodeType::ScopeSpec);
            if (!children(*scope).empty())
            {
                function.owner = children(*scope)[0]->getData();
            }
            function.name = children(*definition)[2]->getData();
            for (const ASTNode* parameter : children(*child(*definition, ASTNodeType::FParamList)))
            {
                function.parameters.emplace_back(
                    child(*parameter, ASTNodeType::Id)->getData(),
                    parseType(
                        child(*parameter, ASTNodeType::Type),
                        child(*parameter, ASTNodeType::DimList)
                    )
                );
            }
            function.body = child(*definition, ASTNodeType::StatBlock);
            function.key = signatureKey(function);
            function.symbol = function.owner.empty()
                                  ? function.key
                                  : std::string(function.owner) + "." + function.key;
            functions_.push_back(std::move(function));
        }
        for (Function& function : functions_)
        {
            if (!function.owner.empty())
            {
                classes_.at(function.owner).methods.push_back(&function);
            }
        }
    }

    [[nodiscard]] auto resolveMethod(
        const Class& info, std::string_view key
    ) const -> const Function*
    {
        for (const Function* method : info.methods)
        {
            if (method->key == key)
            {
                return method;
            }
        }
        for (const std::string_view base : info.bases)
        {
            if (auto found = classes_.find(base); found != classes_.end())
            {
                if (const Function* method = resolveMethod(found->second, key))
                {
                    return method;
                }
            }
        }
        return nullptr;
    }

    void emitClasses()
    {
        std::set<std::string, std::less<>> keys;
        for (const Function& function : functions_)
        {
            if (!function.owner.empty())
            {
                keys.insert(function.key);
            }
        }
        for (const std::string_view name : classOrder_)
        {
            const Class& info = classes_.at(name);
            std::vector<mlir::Attribute> fields;
            fields.reserve(info.layout.size());
            for (const Field& field : info.layout)
            {
                fields.push_back(builder_.getStringAttr(field.key));
            }
            std::vector<mlir::NamedAttribute> methods;
            for (const std::string& key : keys)
            {
                if (const Function* method = resolveMethod(info, key))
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
                unknown(),
                builder_.getStringAttr(info.name),
                builder_.getI64IntegerAttr(info.id),
                mlir::TypeAttr::get(info.structType),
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
        if (auto existing = lookupFunction(function.symbol))
        {
            return existing;
        }
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToEnd(module_->getBody());
        return mlir::func::FuncOp::create(
            builder_, unknown(), function.symbol, functionType(function)
        );
    }

    auto declareLocal(
        std::string_view name, const Type& type
    ) -> Variable
    {
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToStart(entry_);
        const mlir::Value address = mlir::LLVM::AllocaOp::create(
            builder_, unknown(), pointer(), storageType(type), constant(1)
        );
        Variable variable{
            .address = address, .type = type, .reference = false, .runtimeDimensions = {}};
        scopes_.back()[name] = variable;
        return variable;
    }

    void initializeStorage(
        mlir::Value address, const Type& type
    )
    {
        const auto layout = mlir::DataLayout::closest(module_->getOperation());
        const auto bytes = static_cast<int64_t>(layout.getTypeSize(storageType(type)));
        mlir::LLVM::MemsetOp::create(
            builder_,
            unknown(),
            address,
            mlir::arith::ConstantOp::create(builder_, unknown(), builder_.getI8IntegerAttr(0)),
            constant(bytes),
            false
        );
        if (type.kind != Type::Kind::Class)
        {
            return;
        }
        const mlir::func::FuncOp initializer = objectInitializer(type.name);
        forEachElement(address, type, {}, [&](mlir::Value element) -> void {
            mlir::func::CallOp::create(builder_, unknown(), initializer, mlir::ValueRange{element});
        });
    }

    auto objectInitializer(
        std::string_view className
    ) -> mlir::func::FuncOp
    {
        const std::string symbol = "init." + std::string(className);
        if (auto existing = lookupFunction(symbol))
        {
            return existing;
        }
        const Class& info = classes_.at(className);
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToEnd(module_->getBody());
        auto function = mlir::func::FuncOp::create(
            builder_, unknown(), symbol, builder_.getFunctionType({pointer()}, {})
        );
        function.setPrivate();
        builder_.setInsertionPointToStart(function.addEntryBlock());
        const mlir::Value self = function.getArgument(0);
        mlir::LLVM::StoreOp::create(
            builder_, unknown(), constant(info.id), staticFieldAddress(self, info, 0)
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
                    mlir::func::CallOp::create(
                        builder_, unknown(), nested, mlir::ValueRange{element}
                    );
                }
            );
        }
        mlir::func::ReturnOp::create(builder_, unknown());
        return function;
    }

    [[nodiscard]] auto staticFieldAddress(
        mlir::Value object, const Class& info, size_t index
    ) -> mlir::Value
    {
        return mlir::LLVM::GEPOp::create(
            builder_,
            unknown(),
            pointer(),
            info.structType,
            object,
            llvm::ArrayRef<mlir::LLVM::GEPArg>{0, static_cast<int32_t>(index)}
        );
    }

    [[nodiscard]] auto findField(
        const Class& info, std::string_view name
    ) const -> const Field*
    {
        for (const Field& field : info.ownFields)
        {
            if (field.name == name)
            {
                return &field;
            }
        }
        for (const std::string_view base : info.bases)
        {
            if (auto found = classes_.find(base); found != classes_.end())
            {
                if (const Field* field = findField(found->second, name))
                {
                    return field;
                }
            }
        }
        return nullptr;
    }

    [[nodiscard]] auto fieldAddress(
        mlir::Value object, std::string_view className, const std::string& key, bool reference
    ) -> mlir::Value
    {
        const Class& info = classes_.at(className);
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
            unknown(),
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
        header->addArgument(i64(), unknown());
        region->push_back(header);
        region->push_back(bodyBlock);
        region->push_back(exit);

        mlir::cf::BranchOp::create(builder_, unknown(), header, mlir::ValueRange{constant(0)});
        builder_.setInsertionPointToStart(header);
        const mlir::Value index = header->getArgument(0);
        const mlir::Value more = mlir::arith::CmpIOp::create(
            builder_, unknown(), mlir::arith::CmpIPredicate::slt, index, count
        );
        mlir::cf::CondBranchOp::create(builder_, unknown(), more, bodyBlock, exit);

        builder_.setInsertionPointToStart(bodyBlock);
        body(index);
        const mlir::Value next =
            mlir::arith::AddIOp::create(builder_, unknown(), index, constant(1));
        mlir::cf::BranchOp::create(builder_, unknown(), header, mlir::ValueRange{next});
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
            count = mlir::arith::MulIOp::create(builder_, unknown(), count, dimension);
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
                    unknown(),
                    pointer(),
                    element,
                    address,
                    llvm::ArrayRef<mlir::LLVM::GEPArg>{index}
                )
            );
        });
    }

    void emitFunction(
        Function& function
    )
    {
        if (function.body == nullptr)
        {
            return;
        }
        mlir::func::FuncOp op = declareFunction(function);
        entry_ = op.addEntryBlock();
        builder_.setInsertionPointToStart(entry_);
        scopes_.assign(1, {});
        current_ = &function;
        self_ = {};
        resultSlot_ = {};

        unsigned argument = 0;
        if (!function.owner.empty())
        {
            self_ = op.getArgument(argument++);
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
                const Variable local = declareLocal(name, type);
                mlir::LLVM::StoreOp::create(builder_, unknown(), value, local.address);
                continue;
            }
            Variable variable{
                .address = value,
                .type = type,
                .reference = type.isObject(),
                .runtimeDimensions = {}};
            for (const int64_t size : type.dimensions)
            {
                if (size == unsizedDimension)
                {
                    variable.runtimeDimensions.push_back(op.getArgument(argument++));
                }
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
                mlir::arith::ConstantOp::create(builder_, unknown(), builder_.getI32IntegerAttr(0));
            mlir::func::ReturnOp::create(builder_, unknown(), mlir::ValueRange{zero});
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
            mlir::func::ReturnOp::create(builder_, unknown(), mlir::ValueRange{zero});
            return;
        }
        mlir::func::ReturnOp::create(builder_, unknown());
    }

    void emitBody(
        ASTNode& body
    )
    {
        for (ASTNode const* statement : children(body))
        {
            if (statement->getType() == ASTNodeType::VarDecl)
            {
                const Type type = parseType(
                    child(*statement, ASTNodeType::Type), child(*statement, ASTNodeType::DimList)
                );
                const Variable local =
                    declareLocal(child(*statement, ASTNodeType::Id)->getData(), type);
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
                builder_,
                unknown(),
                mlir::arith::CmpFPredicate::UNE,
                value.value,
                floatConstant(0.0)
            );
        }
        return mlir::arith::CmpIOp::create(
            builder_, unknown(), mlir::arith::CmpIPredicate::ne, value.value, constant(0)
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

        for (const auto& [block, body] :
             {std::pair{thenBlock, children(statement)[1]},
              std::pair{elseBlock, children(statement)[2]}})
        {
            builder_.setInsertionPointToStart(block);
            emitStatements(*body);
            if (!blockTerminated())
            {
                mlir::cf::BranchOp::create(builder_, unknown(), after);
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
        mlir::cf::CondBranchOp::create(builder_, unknown(), condition, body, after);

        builder_.setInsertionPointToStart(body);
        emitStatements(*children(statement)[1]);
        if (!blockTerminated())
        {
            mlir::cf::BranchOp::create(builder_, unknown(), header);
        }
        builder_.setInsertionPointToStart(after);
    }

    void emitReturn(
        ASTNode& statement
    )
    {
        const mlir::Location here = location(statement);
        std::optional<Expr> result;
        if (!children(statement).empty())
        {
            result = evaluate(*children(statement)[0]);
        }
        if (current_ == nullptr)
        {
            const mlir::Value zero =
                mlir::arith::ConstantOp::create(builder_, unknown(), builder_.getI32IntegerAttr(0));
            mlir::func::ReturnOp::create(builder_, here, mlir::ValueRange{zero});
        }
        else if (result && current_->result.isObject())
        {
            copyObject(resultSlot_, current_->result, *result);
            mlir::func::ReturnOp::create(builder_, here);
        }
        else if (result && current_->result.isScalar())
        {
            mlir::func::ReturnOp::create(
                builder_, here, mlir::ValueRange{convert(*result, current_->result.kind)}
            );
        }
        else
        {
            mlir::func::ReturnOp::create(builder_, here);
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
        mlir::LLVM::StoreOp::create(builder_, unknown(), value, place.value);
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
            return mlir::arith::SIToFPOp::create(builder_, unknown(), f64(), value.value);
        }
        return mlir::arith::FPToSIOp::create(builder_, unknown(), i64(), value.value);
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
        const auto layout = mlir::DataLayout::closest(module_->getOperation());
        const auto bytes = static_cast<int64_t>(layout.getTypeSize(storageType(type)));
        mlir::LLVM::MemcpyOp::create(
            builder_, unknown(), destination, source, constant(bytes), false
        );
    }

    void copyObject(
        mlir::Value destination,
        const Type& type,
        const Expr& source,
        bool destinationReference = false
    )
    {
        const Class& info = classes_.at(type.name);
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
                    mlir::LLVM::LoadOp::create(builder_, unknown(), storageType(field.type), from);
                mlir::LLVM::StoreOp::create(builder_, unknown(), value, to);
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
            tsl::WriteOp::create(builder_, unknown(), value.value);
            return;
        }
        if (value.type.isArray())
        {
            printArray(value.value, value.type, value.runtimeDimensions, 0);
            return;
        }
        mlir::func::CallOp::create(
            builder_, unknown(), objectPrinter(value.type.name), mlir::ValueRange{value.value}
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
        tsl::WriteTextOp::create(builder_, unknown(), builder_.getStringAttr("["));
        loop(sizes[dimension], [&](mlir::Value index) -> void {
            mlir::Region* region = builder_.getInsertionBlock()->getParent();
            auto* separator = new mlir::Block();
            auto* item = new mlir::Block();
            region->push_back(separator);
            region->push_back(item);
            const mlir::Value first = mlir::arith::CmpIOp::create(
                builder_, unknown(), mlir::arith::CmpIPredicate::eq, index, constant(0)
            );
            mlir::cf::CondBranchOp::create(builder_, unknown(), first, item, separator);
            builder_.setInsertionPointToStart(separator);
            tsl::WriteTextOp::create(builder_, unknown(), builder_.getStringAttr(", "));
            mlir::cf::BranchOp::create(builder_, unknown(), item);
            builder_.setInsertionPointToStart(item);

            const mlir::Value scaled =
                mlir::arith::MulIOp::create(builder_, unknown(), offset, sizes[dimension]);
            const mlir::Value position =
                mlir::arith::AddIOp::create(builder_, unknown(), scaled, index);
            if (dimension + 1 < sizes.size())
            {
                printDimension(base, type, sizes, dimension + 1, position);
                return;
            }
            const mlir::Value element = mlir::LLVM::GEPOp::create(
                builder_,
                unknown(),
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
                            builder_, unknown(), storageType(elementType), element
                        ),
                        .type = elementType,
                        .reference = false,
                        .runtimeDimensions = {}}
                );
            }
            else
            {
                emitPrint(
                    Expr{
                        .value = element,
                        .type = elementType,
                        .reference = false,
                        .runtimeDimensions = {}}
                );
            }
        });
        tsl::WriteTextOp::create(builder_, unknown(), builder_.getStringAttr("]"));
    }

    auto objectPrinter(
        std::string_view className
    ) -> mlir::func::FuncOp
    {
        const std::string symbol = "print." + std::string(className);
        if (auto existing = lookupFunction(symbol))
        {
            return existing;
        }
        const Class& info = classes_.at(className);
        const mlir::OpBuilder::InsertionGuard guard(builder_);
        builder_.setInsertionPointToEnd(module_->getBody());
        auto function = mlir::func::FuncOp::create(
            builder_, unknown(), symbol, builder_.getFunctionType({pointer()}, {})
        );
        function.setPrivate();
        builder_.setInsertionPointToStart(function.addEntryBlock());
        const mlir::Value self = function.getArgument(0);
        tsl::WriteTextOp::create(
            builder_, unknown(), builder_.getStringAttr(std::string(className) + "{")
        );
        for (size_t i = 0; i < info.layout.size(); ++i)
        {
            const Field& field = info.layout[i];
            const std::string label =
                std::string(i == 0 ? "" : ", ") + std::string(field.name) + "=";
            tsl::WriteTextOp::create(builder_, unknown(), builder_.getStringAttr(label));
            const mlir::Value place = fieldAddress(self, className, field.key, true);
            if (field.type.isScalar())
            {
                emitPrint(
                    Expr{
                        .value = mlir::LLVM::LoadOp::create(
                            builder_, unknown(), storageType(field.type), place
                        ),
                        .type = field.type,
                        .reference = false,
                        .runtimeDimensions = {}}
                );
            }
            else
            {
                emitPrint(
                    Expr{
                        .value = place,
                        .type = field.type,
                        .reference = false,
                        .runtimeDimensions = {}}
                );
            }
        }
        tsl::WriteTextOp::create(builder_, unknown(), builder_.getStringAttr("}"));
        mlir::func::ReturnOp::create(builder_, unknown());
        return function;
    }

    [[nodiscard]] auto lookupVariable(
        std::string_view name
    ) -> const Variable*
    {
        for (auto& scope : std::views::reverse(scopes_))
        {
            if (auto found = scope.find(name); found != scope.end())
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
            .value = mlir::LLVM::LoadOp::create(
                builder_, unknown(), storageType(place.type), place.value
            ),
            .type = place.type,
            .reference = false,
            .runtimeDimensions = {}};
    }

    [[nodiscard]] auto nameAddress(
        const ASTNode& id
    ) -> Expr
    {
        const std::string_view name = id.getData();
        if (const Variable* variable = lookupVariable(name))
        {
            return Expr{
                .value = variable->address,
                .type = variable->type,
                .reference = variable->reference,
                .runtimeDimensions = variable->runtimeDimensions};
        }
        const Field* field = findField(classes_.at(current_->owner), name);
        return Expr{
            .value = fieldAddress(self_, current_->owner, field->key, true),
            .type = field->type,
            .reference = false,
            .runtimeDimensions = {}};
    }

    void checkBounds(
        mlir::Value index, mlir::Value size
    )
    {
        const mlir::Value outside = mlir::arith::CmpIOp::create(
            builder_, unknown(), mlir::arith::CmpIPredicate::uge, index, size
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
        mlir::cf::CondBranchOp::create(builder_, unknown(), condition, failure, after);
        builder_.setInsertionPointToStart(failure);
        mlir::func::CallOp::create(
            builder_, unknown(), handler, mlir::TypeRange{}, mlir::ValueRange{}
        );
        mlir::LLVM::UnreachableOp::create(builder_, unknown());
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
            position = mlir::arith::MulIOp::create(builder_, unknown(), position, sizes[dimension]);
            position = mlir::arith::AddIOp::create(builder_, unknown(), position, value);
            ++dimension;
        }
        Type type = array.type;
        type.dimensions.erase(
            type.dimensions.begin(),
            type.dimensions.begin() + static_cast<std::ptrdiff_t>(dimension)
        );
        for (size_t rest = dimension; rest < sizes.size(); ++rest)
        {
            position = mlir::arith::MulIOp::create(builder_, unknown(), position, sizes[rest]);
        }
        const mlir::Value element = mlir::LLVM::GEPOp::create(
            builder_,
            unknown(),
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
            .value = element, .type = type, .reference = false, .runtimeDimensions = runtime};
    }

    [[nodiscard]] auto memberAddress(
        const Expr& object, const ASTNode& member
    ) -> Expr
    {
        const ASTNode& name =
            member.getType() == ASTNodeType::DataMember ? *children(member)[0] : member;
        const Field* field = findField(classes_.at(object.type.name), name.getData());
        Expr place{
            .value = fieldAddress(object.value, object.type.name, field->key, object.reference),
            .type = field->type,
            .reference = false,
            .runtimeDimensions = {}};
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

    [[nodiscard]] auto evaluate(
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
                .runtimeDimensions = {}};
        }
        case ASTNodeType::FloatLit: {
            double value = 0.0;
            const std::string_view text = node.getData();
            std::from_chars(text.data(), text.data() + text.size(), value);
            return Expr{
                .value = floatConstant(value),
                .type = {.kind = Type::Kind::Float, .name = {}, .dimensions = {}},
                .reference = false,
                .runtimeDimensions = {}};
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
                unknown(),
                truth(evaluate(*children(node)[0])),
                mlir::arith::ConstantOp::create(builder_, unknown(), builder_.getBoolAttr(true))
            );
            return boolean(isZero);
        }
        case ASTNodeType::Sign: {
            Expr value = evaluate(*children(node)[0]);
            if (node.getSign() != SignKind::Minus)
            {
                return value;
            }
            const mlir::Value negated =
                value.type.kind == Type::Kind::Float
                    ? mlir::Value(mlir::arith::NegFOp::create(builder_, unknown(), value.value))
                    : mlir::Value(
                          mlir::arith::SubIOp::create(builder_, unknown(), constant(0), value.value)
                      );
            return Expr{
                .value = negated, .type = value.type, .reference = false, .runtimeDimensions = {}};
        }
        default:
            return Expr{
                .value = constant(0),
                .type = {.kind = Type::Kind::Int, .name = {}, .dimensions = {}},
                .reference = false,
                .runtimeDimensions = {}};
        }
    }

    [[nodiscard]] auto boolean(
        mlir::Value bit
    ) -> Expr
    {
        return Expr{
            .value = mlir::arith::ExtUIOp::create(builder_, unknown(), i64(), bit),
            .type = {.kind = Type::Kind::Int, .name = {}, .dimensions = {}},
            .reference = false,
            .runtimeDimensions = {}};
    }

    [[nodiscard]] auto logical(
        const ASTNode& node
    ) -> Expr
    {
        const bool conjunction = node.getLogicOp() == LogicOpKind::And;
        const mlir::Value left = truth(evaluate(*children(node)[0]));
        const mlir::Value decided = mlir::arith::ConstantOp::create(
            builder_, unknown(), builder_.getBoolAttr(!conjunction)
        );
        mlir::Region* region = builder_.getInsertionBlock()->getParent();
        auto* rightBlock = new mlir::Block();
        auto* after = new mlir::Block();
        after->addArgument(i1(), unknown());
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
        mlir::cf::BranchOp::create(builder_, unknown(), after, mlir::ValueRange{right});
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
            return boolean(compare(node.getRelOp(), a, b, floating));
        }

        mlir::Value result;
        if (node.getType() == ASTNodeType::AddOp)
        {
            const bool plus = node.getAddOp() == AddOpKind::Plus;
            if (floating)
            {
                result = plus ? mlir::Value(mlir::arith::AddFOp::create(builder_, unknown(), a, b))
                              : mlir::Value(mlir::arith::SubFOp::create(builder_, unknown(), a, b));
            }
            else
            {
                result = plus ? mlir::Value(mlir::arith::AddIOp::create(builder_, unknown(), a, b))
                              : mlir::Value(mlir::arith::SubIOp::create(builder_, unknown(), a, b));
            }
        }
        else if (node.getMultOp() == MultOpKind::Mult)
        {
            result = floating ? mlir::Value(mlir::arith::MulFOp::create(builder_, unknown(), a, b))
                              : mlir::Value(mlir::arith::MulIOp::create(builder_, unknown(), a, b));
        }
        else
        {
            const mlir::Value isZero =
                floating
                    ? mlir::Value(
                          mlir::arith::CmpFOp::create(
                              builder_,
                              unknown(),
                              mlir::arith::CmpFPredicate::OEQ,
                              b,
                              floatConstant(0.0)
                          )
                      )
                    : mlir::Value(
                          mlir::arith::CmpIOp::create(
                              builder_, unknown(), mlir::arith::CmpIPredicate::eq, b, constant(0)
                          )
                      );
            trapIf(isZero, "tsl_division_error");
            result = floating
                         ? mlir::Value(mlir::arith::DivFOp::create(builder_, unknown(), a, b))
                         : mlir::Value(mlir::arith::DivSIOp::create(builder_, unknown(), a, b));
        }
        return Expr{.value = result, .type = type, .reference = false, .runtimeDimensions = {}};
    }

    [[nodiscard]] auto compare(
        RelOpKind op, mlir::Value a, mlir::Value b, bool floating
    ) -> mlir::Value
    {
        if (floating)
        {
            mlir::arith::CmpFPredicate predicate{};
            switch (op)
            {
            case RelOpKind::Eq:
                predicate = mlir::arith::CmpFPredicate::OEQ;
                break;
            case RelOpKind::NotEq:
                predicate = mlir::arith::CmpFPredicate::UNE;
                break;
            case RelOpKind::Lt:
                predicate = mlir::arith::CmpFPredicate::OLT;
                break;
            case RelOpKind::Gt:
                predicate = mlir::arith::CmpFPredicate::OGT;
                break;
            case RelOpKind::Leq:
                predicate = mlir::arith::CmpFPredicate::OLE;
                break;
            default:
                predicate = mlir::arith::CmpFPredicate::OGE;
                break;
            }
            return mlir::arith::CmpFOp::create(builder_, unknown(), predicate, a, b);
        }
        mlir::arith::CmpIPredicate predicate{};
        switch (op)
        {
        case RelOpKind::Eq:
            predicate = mlir::arith::CmpIPredicate::eq;
            break;
        case RelOpKind::NotEq:
            predicate = mlir::arith::CmpIPredicate::ne;
            break;
        case RelOpKind::Lt:
            predicate = mlir::arith::CmpIPredicate::slt;
            break;
        case RelOpKind::Gt:
            predicate = mlir::arith::CmpIPredicate::sgt;
            break;
        case RelOpKind::Leq:
            predicate = mlir::arith::CmpIPredicate::sle;
            break;
        default:
            predicate = mlir::arith::CmpIPredicate::sge;
            break;
        }
        return mlir::arith::CmpIOp::create(builder_, unknown(), predicate, a, b);
    }

    [[nodiscard]] auto assignable(
        const Type& parameter, const Expr& argument
    ) const -> int
    {
        if (parameter.dimensions.size() != argument.type.dimensions.size())
        {
            return -1;
        }
        if (parameter.kind == argument.type.kind && parameter.name == argument.type.name)
        {
            return 2;
        }
        if (parameter.kind == Type::Kind::Class && argument.type.kind == Type::Kind::Class &&
            !parameter.isArray())
        {
            return classes_.at(argument.type.name).ancestors.contains(parameter.name) ? 1 : -1;
        }
        if (parameter.isScalar() && argument.type.isScalar())
        {
            return 0;
        }
        return -1;
    }

    [[nodiscard]] auto pickOverload(
        const std::vector<const Function*>& candidates, const std::vector<Expr>& arguments
    ) const -> const Function*
    {
        const Function* best = nullptr;
        int bestScore = -1;
        for (const Function* candidate : candidates)
        {
            if (candidate->parameters.size() != arguments.size())
            {
                continue;
            }
            int score = 0;
            for (size_t i = 0; i < arguments.size() && score >= 0; ++i)
            {
                const int matched = assignable(candidate->parameters[i].second, arguments[i]);
                score = matched < 0 ? -1 : score + matched;
            }
            if (score > bestScore)
            {
                best = candidate;
                bestScore = score;
            }
        }
        return best;
    }

    void collectMethods(
        const Class& info,
        std::string_view name,
        std::vector<const Function*>& out,
        std::set<std::string, std::less<>>& keys
    ) const
    {
        for (const Function* method : info.methods)
        {
            if (method->name == name && keys.insert(method->key).second)
            {
                out.push_back(method);
            }
        }
        for (const std::string_view base : info.bases)
        {
            if (auto found = classes_.find(base); found != classes_.end())
            {
                collectMethods(found->second, name, out, keys);
            }
        }
    }

    [[nodiscard]] auto call(
        const ASTNode& node, const Expr* receiver
    ) -> Expr
    {
        const std::string_view name = children(node)[1]->getData();
        std::vector<Expr> arguments;
        for (const ASTNode* argument : children(*children(node)[0]))
        {
            arguments.push_back(evaluate(*argument));
        }

        std::optional<Expr> object;
        if (receiver != nullptr)
        {
            object = *receiver;
        }
        std::vector<const Function*> candidates;
        std::set<std::string, std::less<>> keys;
        if (object)
        {
            collectMethods(classes_.at(object->type.name), name, candidates, keys);
        }
        else if (current_ != nullptr && !current_->owner.empty())
        {
            collectMethods(classes_.at(current_->owner), name, candidates, keys);
            if (!candidates.empty())
            {
                object = Expr{
                    .value = self_,
                    .type = {.kind = Type::Kind::Class, .name = current_->owner, .dimensions = {}},
                    .reference = true,
                    .runtimeDimensions = {}};
            }
        }
        if (candidates.empty())
        {
            for (const Function& function : functions_)
            {
                if (function.owner.empty() && function.name == name)
                {
                    candidates.push_back(&function);
                }
            }
            object.reset();
        }
        const Function* target = pickOverload(candidates, arguments);
        if (target == nullptr)
        {
            return evaluate(*children(node)[1]);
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
                .runtimeDimensions = {}};
        }
        if (!value)
        {
            return Expr{
                .value = constant(0),
                .type = {.kind = Type::Kind::Void, .name = {}, .dimensions = {}},
                .reference = false,
                .runtimeDimensions = {}};
        }
        return Expr{
            .value = value, .type = target->result, .reference = false, .runtimeDimensions = {}};
    }
};

} // namespace

auto generateModule(
    mlir::MLIRContext& context, ASTNode& program, std::string_view fileName
) -> mlir::OwningOpRef<mlir::ModuleOp>
{
    context.loadDialect<
        mlir::arith::ArithDialect,
        mlir::cf::ControlFlowDialect,
        mlir::func::FuncDialect,
        mlir::LLVM::LLVMDialect,
        tsl::TslDialect>();
    return Generator(context, fileName).run(program);
}

} // namespace tesselate
