#include "tesselate/Backend/Lowering.hpp"

#include "tesselate/Dialect/Tsl.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <llvm/ADT/APInt.h>
#include <llvm/ADT/StringRef.h>
#include <map>
#include <memory>
#include <mlir/Conversion/ArithToLLVM/ArithToLLVM.h>
#include <mlir/Conversion/ControlFlowToLLVM/ControlFlowToLLVM.h>
#include <mlir/Conversion/FuncToLLVM/ConvertFuncToLLVMPass.h>
#include <mlir/Conversion/ReconcileUnrealizedCasts/ReconcileUnrealizedCasts.h>
#include <mlir/Dialect/Arith/IR/Arith.h>
#include <mlir/Dialect/ControlFlow/IR/ControlFlow.h>
#include <mlir/Dialect/ControlFlow/IR/ControlFlowOps.h>
#include <mlir/Dialect/Func/IR/FuncOps.h>
#include <mlir/Dialect/LLVMIR/LLVMAttrs.h>
#include <mlir/Dialect/LLVMIR/LLVMDialect.h>
#include <mlir/Dialect/LLVMIR/LLVMTypes.h>
#include <mlir/Dialect/LLVMIR/Transforms/Passes.h>
#include <mlir/IR/Attributes.h>
#include <mlir/IR/Block.h>
#include <mlir/IR/Builders.h>
#include <mlir/IR/BuiltinAttributes.h>
#include <mlir/IR/BuiltinOps.h>
#include <mlir/IR/DialectRegistry.h>
#include <mlir/IR/Location.h>
#include <mlir/IR/PatternMatch.h>
#include <mlir/IR/Value.h>
#include <mlir/IR/ValueRange.h>
#include <mlir/Pass/Pass.h>
#include <mlir/Pass/PassManager.h>
#include <mlir/Pass/PassRegistry.h>
#include <mlir/Support/LLVM.h>
#include <mlir/Support/LogicalResult.h>
#include <mlir/Transforms/GreedyPatternRewriteDriver.h>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tesselate
{

namespace
{

constexpr llvm::StringLiteral dispatcherAttribute = "tsl.dispatcher";

struct ClassInfo
{
    std::string name;
    int64_t id = 0;
    mlir::Type layout;
    std::vector<std::string> fields;
    std::map<std::string, std::string, std::less<>> methods;
    std::vector<std::string> ancestors;
};

using Classes = std::map<std::string, ClassInfo, std::less<>>;

[[nodiscard]] auto descendants(
    const Classes& classes, llvm::StringRef root
) -> std::vector<const ClassInfo*>
{
    std::vector<const ClassInfo*> found;
    for (const auto& [name, info] : classes)
    {
        if (name == root || std::ranges::contains(info.ancestors, root.str()))
        {
            found.push_back(&info);
        }
    }
    return found;
}

[[nodiscard]] auto fieldIndex(
    const ClassInfo& info, llvm::StringRef field
) -> std::optional<int32_t>
{
    for (size_t i = 0; i < info.fields.size(); ++i)
    {
        if (info.fields[i] == field)
        {
            return static_cast<int32_t>(i + 1);
        }
    }
    return std::nullopt;
}

auto runtimeFunction(
    mlir::PatternRewriter& rewriter,
    mlir::Operation* from,
    llvm::StringRef name,
    mlir::Type result,
    llvm::ArrayRef<mlir::Type> parameters
) -> mlir::LLVM::LLVMFuncOp
{
    auto module = from->getParentOfType<mlir::ModuleOp>();
    if (auto existing = module.lookupSymbol<mlir::LLVM::LLVMFuncOp>(name))
    {
        return existing;
    }
    const mlir::OpBuilder::InsertionGuard guard(rewriter);
    rewriter.setInsertionPointToStart(module.getBody());
    return mlir::LLVM::LLVMFuncOp::create(
        rewriter, from->getLoc(), name, mlir::LLVM::LLVMFunctionType::get(result, parameters)
    );
}

[[nodiscard]] auto voidType(
    mlir::MLIRContext* context
) -> mlir::Type
{
    return mlir::LLVM::LLVMVoidType::get(context);
}

struct LowerWrite : mlir::OpRewritePattern<tsl::WriteOp>
{
    using OpRewritePattern::OpRewritePattern;

    auto matchAndRewrite(
        tsl::WriteOp op, mlir::PatternRewriter& rewriter
    ) const -> mlir::LogicalResult override
    {
        const mlir::Type type = op.getValue().getType();
        const llvm::StringRef name = type.isF64() ? "tsl_write_float" : "tsl_write_int";
        const auto function = runtimeFunction(rewriter, op, name, voidType(getContext()), {type});
        rewriter.replaceOpWithNewOp<mlir::LLVM::CallOp>(
            op, function, mlir::ValueRange{op.getValue()}
        );
        return mlir::success();
    }
};

struct LowerWriteText : mlir::OpRewritePattern<tsl::WriteTextOp>
{
    using OpRewritePattern::OpRewritePattern;

    auto matchAndRewrite(
        tsl::WriteTextOp op, mlir::PatternRewriter& rewriter
    ) const -> mlir::LogicalResult override
    {
        const auto pointer = mlir::LLVM::LLVMPointerType::get(getContext());
        const auto function =
            runtimeFunction(rewriter, op, "tsl_write_text", voidType(getContext()), {pointer});
        const std::string text = op.getText().str();
        const std::string name = "text." + std::to_string(std::hash<std::string>{}(text));
        auto module = op->getParentOfType<mlir::ModuleOp>();
        mlir::Value address;
        if (auto global = module.lookupSymbol<mlir::LLVM::GlobalOp>(name))
        {
            address = mlir::LLVM::AddressOfOp::create(rewriter, op.getLoc(), global);
        }
        else
        {
            address = mlir::LLVM::createGlobalString(
                op.getLoc(), rewriter, name, std::string(text) + '\0', mlir::LLVM::Linkage::Internal
            );
        }
        rewriter.replaceOpWithNewOp<mlir::LLVM::CallOp>(op, function, mlir::ValueRange{address});
        return mlir::success();
    }
};

struct LowerNewline : mlir::OpRewritePattern<tsl::NewlineOp>
{
    using OpRewritePattern::OpRewritePattern;

    auto matchAndRewrite(
        tsl::NewlineOp op, mlir::PatternRewriter& rewriter
    ) const -> mlir::LogicalResult override
    {
        const auto function =
            runtimeFunction(rewriter, op, "tsl_write_newline", voidType(getContext()), {});
        rewriter.replaceOpWithNewOp<mlir::LLVM::CallOp>(op, function, mlir::ValueRange{});
        return mlir::success();
    }
};

struct LowerRead : mlir::OpRewritePattern<tsl::ReadOp>
{
    using OpRewritePattern::OpRewritePattern;

    auto matchAndRewrite(
        tsl::ReadOp op, mlir::PatternRewriter& rewriter
    ) const -> mlir::LogicalResult override
    {
        const mlir::Type type = op.getType();
        const llvm::StringRef name = type.isF64() ? "tsl_read_float" : "tsl_read_int";
        const auto function = runtimeFunction(rewriter, op, name, type, {});
        rewriter.replaceOpWithNewOp<mlir::LLVM::CallOp>(op, function, mlir::ValueRange{});
        return mlir::success();
    }
};

struct LowerClassId : mlir::OpRewritePattern<tsl::ClassIdOp>
{
    LowerClassId(
        mlir::MLIRContext* context, const Classes& classes
    )
        : OpRewritePattern(context)
        , classes_(classes)
    {
    }

    auto matchAndRewrite(
        tsl::ClassIdOp op, mlir::PatternRewriter& rewriter
    ) const -> mlir::LogicalResult override
    {
        rewriter.replaceOpWithNewOp<mlir::arith::ConstantOp>(
            op, rewriter.getI64IntegerAttr(classes_.at(op.getClassName().str()).id)
        );
        return mlir::success();
    }

private:

    const Classes& classes_;
};

struct LowerFieldAddr : mlir::OpRewritePattern<tsl::FieldAddrOp>
{
    LowerFieldAddr(
        mlir::MLIRContext* context, const Classes& classes
    )
        : OpRewritePattern(context)
        , classes_(classes)
    {
    }

    auto matchAndRewrite(
        tsl::FieldAddrOp op, mlir::PatternRewriter& rewriter
    ) const -> mlir::LogicalResult override
    {
        const ClassInfo& root = classes_.at(op.getClassName().str());
        auto pointer = mlir::LLVM::LLVMPointerType::get(getContext());
        const auto address = [&](const ClassInfo& info, int32_t index) -> mlir::Value {
            return mlir::LLVM::GEPOp::create(
                rewriter,
                op.getLoc(),
                pointer,
                info.layout,
                op.getObject(),
                llvm::ArrayRef<mlir::LLVM::GEPArg>{0, index}
            );
        };

        const std::optional<int32_t> rootIndex = fieldIndex(root, op.getField());
        if (!rootIndex)
        {
            return mlir::failure();
        }
        mlir::Value result = address(root, *rootIndex);
        mlir::Value id;
        for (const ClassInfo* info : descendants(classes_, root.name))
        {
            const std::optional<int32_t> index = fieldIndex(*info, op.getField());
            if (!index || *index == *rootIndex)
            {
                continue;
            }
            if (!id)
            {
                id = mlir::LLVM::LoadOp::create(
                    rewriter, op.getLoc(), rewriter.getI64Type(), op.getObject()
                );
            }
            const mlir::Value expected = mlir::arith::ConstantOp::create(
                rewriter, op.getLoc(), rewriter.getI64IntegerAttr(info->id)
            );
            const mlir::Value matches = mlir::arith::CmpIOp::create(
                rewriter, op.getLoc(), mlir::arith::CmpIPredicate::eq, id, expected
            );
            result = mlir::arith::SelectOp::create(
                rewriter, op.getLoc(), matches, address(*info, *index), result
            );
        }
        rewriter.replaceOp(op, result);
        return mlir::success();
    }

private:

    const Classes& classes_;
};

struct LowerDispatch : mlir::OpRewritePattern<tsl::DispatchOp>
{
    LowerDispatch(
        mlir::MLIRContext* context, const Classes& classes
    )
        : OpRewritePattern(context)
        , classes_(classes)
    {
    }

    auto matchAndRewrite(
        tsl::DispatchOp op, mlir::PatternRewriter& rewriter
    ) const -> mlir::LogicalResult override
    {
        auto module = op->getParentOfType<mlir::ModuleOp>();
        const std::string name = "dispatch." + op.getClassName().str() + "." + op.getMethod().str();
        auto dispatcher = module.lookupSymbol<mlir::func::FuncOp>(name);
        if (!dispatcher)
        {
            dispatcher = createDispatcher(op, rewriter, module, name);
        }
        std::vector<mlir::Value> operands{op.getReceiver()};
        operands.insert(operands.end(), op.getArguments().begin(), op.getArguments().end());
        rewriter.replaceOpWithNewOp<mlir::func::CallOp>(op, dispatcher, operands);
        return mlir::success();
    }

private:

    const Classes& classes_;

    auto createDispatcher(
        tsl::DispatchOp op,
        mlir::PatternRewriter& rewriter,
        mlir::ModuleOp module,
        const std::string& name
    ) const -> mlir::func::FuncOp
    {
        const ClassInfo& root = classes_.at(op.getClassName().str());
        const std::string method = op.getMethod().str();
        std::vector<mlir::Type> inputs{op.getReceiver().getType()};
        for (mlir::Value const argument : op.getArguments())
        {
            inputs.push_back(argument.getType());
        }
        std::vector<mlir::Type> results;
        if (op.getResult())
        {
            results.push_back(op.getResult().getType());
        }

        const mlir::OpBuilder::InsertionGuard guard(rewriter);
        rewriter.setInsertionPointToEnd(module.getBody());
        auto function = mlir::func::FuncOp::create(
            rewriter, op.getLoc(), name, rewriter.getFunctionType(inputs, results)
        );
        function.setPrivate();
        function->setAttr(generatedAttribute, rewriter.getUnitAttr());
        function->setAttr(dispatcherAttribute, rewriter.getUnitAttr());
        mlir::Block* entry = function.addEntryBlock();

        const auto callInto = [&](mlir::Block* block, const std::string& target) -> void {
            rewriter.setInsertionPointToStart(block);
            auto call = mlir::func::CallOp::create(
                rewriter, op.getLoc(), target, results, entry->getArguments()
            );
            mlir::func::ReturnOp::create(rewriter, op.getLoc(), call.getResults());
        };

        auto* fallback = new mlir::Block();
        function.getBody().push_back(fallback);
        callInto(fallback, root.methods.at(method));

        std::vector<llvm::APInt> values;
        std::vector<mlir::Block*> targets;
        for (const ClassInfo* info : descendants(classes_, root.name))
        {
            const auto found = info->methods.find(method);
            if (found == info->methods.end() || found->second == root.methods.at(method))
            {
                continue;
            }
            auto* block = new mlir::Block();
            function.getBody().push_back(block);
            callInto(block, found->second);
            values.emplace_back(64, static_cast<uint64_t>(info->id));
            targets.push_back(block);
        }

        rewriter.setInsertionPointToStart(entry);
        const mlir::Value id = mlir::LLVM::LoadOp::create(
            rewriter, op.getLoc(), rewriter.getI64Type(), entry->getArgument(0)
        );
        const std::vector<mlir::ValueRange> empty(targets.size(), mlir::ValueRange{});
        mlir::cf::SwitchOp::create(
            rewriter, op.getLoc(), id, fallback, mlir::ValueRange{}, values, targets, empty
        );
        return function;
    }
};

class LowerTslPass : public mlir::PassWrapper<LowerTslPass, mlir::OperationPass<mlir::ModuleOp>>
{
public:

    [[nodiscard]] auto getArgument() const -> llvm::StringRef override
    {
        return "lower-tsl";
    }

    [[nodiscard]] auto getDescription() const -> llvm::StringRef override
    {
        return "Lower the tsl dialect to the LLVM dialect and runtime calls";
    }

    void getDependentDialects(
        mlir::DialectRegistry& registry
    ) const override
    {
        registry.insert<
            mlir::arith::ArithDialect,
            mlir::cf::ControlFlowDialect,
            mlir::func::FuncDialect,
            mlir::LLVM::LLVMDialect>();
    }

protected:

    void runOnOperation() override
    {
        mlir::ModuleOp module = getOperation();
        Classes classes;
        std::vector<tsl::ClassOp> declarations;
        module.walk([&](tsl::ClassOp op) -> void {
            ClassInfo info;
            info.name = op.getSymName().str();
            info.layout = op.getLayout();
            for (mlir::Attribute field : op.getFields())
            {
                info.fields.push_back(mlir::cast<mlir::StringAttr>(field).str());
            }
            for (mlir::NamedAttribute const method : op.getMethods())
            {
                info.methods.emplace(
                    method.getName().str(),
                    mlir::cast<mlir::FlatSymbolRefAttr>(method.getValue()).getValue().str()
                );
            }
            for (mlir::Attribute ancestor : op.getAncestors())
            {
                info.ancestors.push_back(
                    mlir::cast<mlir::SymbolRefAttr>(ancestor).getRootReference().str()
                );
            }
            classes.emplace(info.name, std::move(info));
            declarations.push_back(op);
        });
        int64_t nextId = 1;
        for (auto& [name, info] : classes)
        {
            info.id = nextId++;
        }

        mlir::RewritePatternSet patterns(&getContext());
        patterns.add<LowerWrite, LowerWriteText, LowerNewline, LowerRead>(&getContext());
        patterns.add<LowerClassId, LowerFieldAddr, LowerDispatch>(&getContext(), classes);
        if (mlir::failed(mlir::applyPatternsGreedily(module, std::move(patterns))))
        {
            signalPassFailure();
            return;
        }
        for (tsl::ClassOp declaration : declarations)
        {
            declaration.erase();
        }
    }
};

} // namespace

auto createLowerTslPass() -> std::unique_ptr<mlir::Pass>
{
    return std::make_unique<LowerTslPass>();
}

void registerLowerTslPass()
{
    mlir::PassRegistration<LowerTslPass>();
}

auto lowerToLLVMDialect(
    mlir::ModuleOp module, bool debugInfo
) -> mlir::LogicalResult
{
    mlir::PassManager passes(module.getContext());
    passes.addPass(createLowerTslPass());
    passes.addPass(mlir::createArithToLLVMConversionPass());
    passes.addPass(mlir::createConvertControlFlowToLLVMPass());
    passes.addPass(mlir::createConvertFuncToLLVMPass());
    passes.addPass(mlir::createReconcileUnrealizedCastsPass());
    if (mlir::failed(passes.run(module)))
    {
        return mlir::failure();
    }
    if (!debugInfo)
    {
        module.walk([](mlir::Operation* operation) -> void {
            if (mlir::isa<mlir::LLVM::DbgDeclareOp>(operation))
            {
                operation->erase();
                return;
            }
            if (auto fused = mlir::dyn_cast<mlir::FusedLoc>(operation->getLoc());
                fused && fused.getMetadata())
            {
                operation->setLoc(fused.getLocations().front());
            }
        });
    }
    else
    {
        module.walk([](mlir::LLVM::LLVMFuncOp function) -> void {
            if (function.isExternal())
            {
                function->setLoc(mlir::UnknownLoc::get(function.getContext()));
                return;
            }
            function.setFramePointerAttr(
                mlir::LLVM::FramePointerKindAttr::get(
                    function.getContext(), mlir::LLVM::framePointerKind::FramePointerKind::All
                )
            );
            mlir::Location setup = function.getLoc();
            if (auto place = function.getLoc()->findInstanceOf<mlir::FileLineColLoc>())
            {
                setup = mlir::FileLineColLoc::get(place.getFilename(), 0, 0);
            }
            function.walk([&](mlir::Operation* operation) -> void {
                if (mlir::isa<mlir::UnknownLoc>(operation->getLoc()))
                {
                    operation->setLoc(setup);
                }
            });
        });
        mlir::PassManager scopes(module.getContext());
        scopes.addPass(mlir::LLVM::createDIScopeForLLVMFuncOpPass());
        if (mlir::failed(scopes.run(module)))
        {
            return mlir::failure();
        }
        module.walk([](mlir::LLVM::LLVMFuncOp function) -> void {
            if (!function->hasAttr(generatedAttribute))
            {
                return;
            }
            const mlir::Location unknown = mlir::UnknownLoc::get(function.getContext());
            function.walk([&](mlir::Operation* operation) -> void { operation->setLoc(unknown); });
            function.setAlwaysInline(function->hasAttr(dispatcherAttribute));
        });
    }
    module.walk([](mlir::LLVM::LLVMFuncOp function) -> void {
        function->removeAttr(generatedAttribute);
        function->removeAttr(dispatcherAttribute);
    });
    module.walk([](mlir::LLVM::LLVMFuncOp function) -> void {
        if (function.isPrivate() && !function.isExternal())
        {
            function.setLinkage(mlir::LLVM::Linkage::Internal);
        }
    });
    return mlir::success();
}

} // namespace tesselate
