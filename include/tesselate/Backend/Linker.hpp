#ifndef TESSELATE_BACKEND_LINKER_HPP
#define TESSELATE_BACKEND_LINKER_HPP

#include <filesystem>
#include <llvm/ADT/StringRef.h>
#include <mlir/IR/BuiltinOps.h>
#include <mlir/IR/MLIRContext.h>
#include <mlir/IR/OwningOpRef.h>
#include <span>
#include <string>
#include <vector>

namespace tesselate
{

inline constexpr llvm::StringLiteral sourceAttribute = "tsl.source";

[[nodiscard]] auto
readModule(mlir::MLIRContext& context, const std::filesystem::path& path, std::string& error)
    -> mlir::OwningOpRef<mlir::ModuleOp>;

[[nodiscard]] auto
writeModule(mlir::ModuleOp module, const std::filesystem::path& path, std::string& error) -> bool;

[[nodiscard]] auto linkModules(
    mlir::MLIRContext& context,
    std::span<const mlir::OwningOpRef<mlir::ModuleOp>> modules,
    std::vector<std::string>& errors
) -> mlir::OwningOpRef<mlir::ModuleOp>;

} // namespace tesselate

#endif // TESSELATE_BACKEND_LINKER_HPP
