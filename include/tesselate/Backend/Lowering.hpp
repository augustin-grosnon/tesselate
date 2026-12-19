#ifndef TESSELATE_BACKEND_LOWERING_HPP
#define TESSELATE_BACKEND_LOWERING_HPP

#include <mlir/IR/BuiltinOps.h>
#include <mlir/Support/LogicalResult.h>

namespace tesselate
{

[[nodiscard]] auto lowerToLLVMDialect(mlir::ModuleOp module) -> mlir::LogicalResult;

} // namespace tesselate

#endif // TESSELATE_BACKEND_LOWERING_HPP
