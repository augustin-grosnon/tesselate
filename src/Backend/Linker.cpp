#include "tesselate/Backend/Linker.hpp"

#include "tesselate/Dialect/Tsl.hpp"

#include <filesystem>
#include <format>
#include <functional>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/StringRef.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <map>
#include <mlir/Bytecode/BytecodeWriter.h>
#include <mlir/Dialect/Func/IR/FuncOps.h>
#include <mlir/IR/Attributes.h>
#include <mlir/IR/BuiltinAttributes.h>
#include <mlir/IR/BuiltinOps.h>
#include <mlir/IR/Location.h>
#include <mlir/IR/MLIRContext.h>
#include <mlir/IR/Operation.h>
#include <mlir/IR/OwningOpRef.h>
#include <mlir/IR/SymbolTable.h>
#include <mlir/Parser/Parser.h>
#include <mlir/Support/LLVM.h>
#include <set>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace tesselate
{

namespace
{

[[nodiscard]] auto moduleName(
    mlir::ModuleOp module
) -> std::string
{
    if (const auto source = module->getAttrOfType<mlir::StringAttr>(sourceAttribute))
    {
        std::error_code ignored;
        const std::filesystem::path path(source.str());
        const std::filesystem::path relative =
            path.lexically_relative(std::filesystem::current_path(ignored));
        return relative.empty() || *relative.begin() == ".." ? path.string() : relative.string();
    }
    return "an unnamed module";
}

class Linker
{
public:

    Linker(
        mlir::MLIRContext& context, std::vector<std::string>& errors
    )
        : result_(mlir::ModuleOp::create(mlir::UnknownLoc::get(&context)))
        , symbols_(*result_)
        , errors_(errors)
    {
    }

    void add(
        mlir::ModuleOp module
    )
    {
        const std::string name = moduleName(module);
        for (mlir::Operation& op : llvm::make_early_inc_range(module.getBody()->getOperations()))
        {
            if (auto declaration = mlir::dyn_cast<tsl::ClassOp>(op))
            {
                addClass(declaration, name);
            }
            else if (auto function = mlir::dyn_cast<mlir::func::FuncOp>(op))
            {
                addFunction(function, name);
            }
            else
            {
                op.remove();
                symbols_.insert(&op);
            }
        }
    }

    auto finish() -> mlir::OwningOpRef<mlir::ModuleOp>
    {
        for (auto function : result_->getOps<mlir::func::FuncOp>())
        {
            if (function.isExternal() && !function.getSymName().starts_with("tsl_"))
            {
                undefined(function.getSymName());
            }
        }
        for (auto declaration : result_->getOps<tsl::ClassOp>())
        {
            for (const mlir::NamedAttribute method : declaration.getMethods())
            {
                const llvm::StringRef target =
                    mlir::cast<mlir::FlatSymbolRefAttr>(method.getValue()).getValue();
                if (symbols_.lookup<mlir::func::FuncOp>(target) == nullptr)
                {
                    undefined(target);
                }
            }
        }
        if (!errors_.empty())
        {
            return {};
        }
        if (symbols_.lookup<mlir::func::FuncOp>("main") != nullptr)
        {
            for (auto function : result_->getOps<mlir::func::FuncOp>())
            {
                if (!function.isExternal() && function.getSymName() != "main")
                {
                    function.setPrivate();
                }
            }
        }
        return std::move(result_);
    }

private:

    mlir::OwningOpRef<mlir::ModuleOp> result_;
    mlir::SymbolTable symbols_;
    std::vector<std::string>& errors_;
    std::map<std::string, std::string, std::less<>> origins_;
    std::set<std::string, std::less<>> reported_;

    void take(
        mlir::Operation& op, llvm::StringRef symbol, const std::string& module
    )
    {
        op.remove();
        symbols_.insert(&op);
        origins_.insert_or_assign(symbol.str(), module);
    }

    void addClass(
        tsl::ClassOp declaration, const std::string& module
    )
    {
        auto existing = symbols_.lookup<tsl::ClassOp>(declaration.getSymName());
        if (!existing)
        {
            take(*declaration, declaration.getSymName(), module);
            return;
        }
        if (existing->getAttrDictionary() != declaration->getAttrDictionary())
        {
            errors_.push_back(
                std::format(
                    "class {} has different definitions in {} and {}",
                    declaration.getSymName().str(),
                    origins_.at(declaration.getSymName().str()),
                    module
                )
            );
        }
    }

    void addFunction(
        mlir::func::FuncOp function, const std::string& module
    )
    {
        const llvm::StringRef symbol = function.getSymName();
        auto existing = symbols_.lookup<mlir::func::FuncOp>(symbol);
        if (!existing)
        {
            take(*function, symbol, module);
            return;
        }
        if (existing.getFunctionType() != function.getFunctionType())
        {
            errors_.push_back(
                std::format(
                    "function {} has different signatures in {} and {}",
                    symbol.str(),
                    origins_.at(symbol.str()),
                    module
                )
            );
            return;
        }
        if (function.isExternal())
        {
            return;
        }
        if (existing.isExternal())
        {
            symbols_.erase(existing);
            take(*function, symbol, module);
            return;
        }
        if (!function.isPrivate())
        {
            errors_.push_back(
                std::format(
                    "function {} is defined in both {} and {}",
                    symbol.str(),
                    origins_.at(symbol.str()),
                    module
                )
            );
        }
    }

    void undefined(
        llvm::StringRef symbol
    )
    {
        if (reported_.insert(symbol.str()).second)
        {
            errors_.push_back(
                std::format("function {} is not defined in any module", symbol.str())
            );
        }
    }
};

} // namespace

auto readModule(
    mlir::MLIRContext& context, const std::filesystem::path& path, std::string& error
) -> mlir::OwningOpRef<mlir::ModuleOp>
{
    if (!std::filesystem::is_regular_file(path))
    {
        error = std::format("cannot open '{}'", path.string());
        return {};
    }
    mlir::OwningOpRef<mlir::ModuleOp> module =
        mlir::parseSourceFile<mlir::ModuleOp>(path.string(), &context);
    if (!module)
    {
        error = std::format("'{}' is not a Tesselate module", path.string());
    }
    return module;
}

auto writeModule(
    mlir::ModuleOp module, const std::filesystem::path& path, std::string& error
) -> bool
{
    std::error_code code;
    llvm::raw_fd_ostream stream(path.string(), code, llvm::sys::fs::OF_None);
    if (code)
    {
        error = std::format("cannot write '{}': {}", path.string(), code.message());
        return false;
    }
    if (mlir::failed(mlir::writeBytecodeToFile(module, stream)))
    {
        error = std::format("cannot write '{}'", path.string());
        return false;
    }
    return true;
}

auto linkModules(
    mlir::MLIRContext& context,
    std::span<const mlir::OwningOpRef<mlir::ModuleOp>> modules,
    std::vector<std::string>& errors
) -> mlir::OwningOpRef<mlir::ModuleOp>
{
    Linker linker(context, errors);
    for (const mlir::OwningOpRef<mlir::ModuleOp>& module : modules)
    {
        linker.add(*module);
    }
    return linker.finish();
}

} // namespace tesselate
