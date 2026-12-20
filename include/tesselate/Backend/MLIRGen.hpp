#ifndef TESSELATE_BACKEND_MLIRGEN_HPP
#define TESSELATE_BACKEND_MLIRGEN_HPP

#include "tesselate/AST/ASTNode.hpp"

#include <mlir/IR/BuiltinOps.h>
#include <mlir/IR/MLIRContext.h>
#include <mlir/IR/OwningOpRef.h>
#include <string>
#include <string_view>
#include <unordered_map>

namespace tesselate
{

[[nodiscard]] auto generateModule(
    mlir::MLIRContext& context,
    ASTNode& program,
    const std::unordered_map<const ASTNode*, std::string>& callTargets,
    std::string_view fileName
) -> mlir::OwningOpRef<mlir::ModuleOp>;

} // namespace tesselate

#endif // TESSELATE_BACKEND_MLIRGEN_HPP
