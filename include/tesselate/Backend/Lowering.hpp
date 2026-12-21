#ifndef TESSELATE_BACKEND_LOWERING_HPP
#define TESSELATE_BACKEND_LOWERING_HPP

#include <llvm/ADT/StringRef.h>
#include <memory>
#include <mlir/IR/BuiltinOps.h>
#include <mlir/Pass/Pass.h>
#include <mlir/Support/LogicalResult.h>

namespace tesselate
{

inline constexpr llvm::StringLiteral generatedAttribute = "tsl.generated";

[[nodiscard]] auto createLowerTslPass() -> std::unique_ptr<mlir::Pass>;

void registerLowerTslPass();

[[nodiscard]] auto lowerToLLVMDialect(mlir::ModuleOp module, bool debugInfo) -> mlir::LogicalResult;

} // namespace tesselate

#endif // TESSELATE_BACKEND_LOWERING_HPP
