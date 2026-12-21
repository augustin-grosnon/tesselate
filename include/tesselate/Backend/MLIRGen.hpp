#ifndef TESSELATE_BACKEND_MLIRGEN_HPP
#define TESSELATE_BACKEND_MLIRGEN_HPP

#include "tesselate/AST/ASTNode.hpp"
#include "tesselate/Frontend/SourceMap.hpp"
#include "tesselate/Semantic/Resolution.hpp"

#include <mlir/IR/BuiltinOps.h>
#include <mlir/IR/MLIRContext.h>
#include <mlir/IR/OwningOpRef.h>

namespace tesselate
{

[[nodiscard]] auto generateModule(
    mlir::MLIRContext& context,
    ASTNode& program,
    const Resolution& resolution,
    const SourceMap& sources,
    bool hasMain,
    bool debugInfo
) -> mlir::OwningOpRef<mlir::ModuleOp>;

void loadDialects(mlir::MLIRContext& context);

} // namespace tesselate

#endif // TESSELATE_BACKEND_MLIRGEN_HPP
