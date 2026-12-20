#include "tesselate/Backend/Lowering.hpp"
#include "tesselate/Dialect/Tsl.hpp"

#include <mlir/Dialect/Arith/IR/Arith.h>
#include <mlir/Dialect/ControlFlow/IR/ControlFlow.h>
#include <mlir/Dialect/Func/IR/FuncOps.h>
#include <mlir/Dialect/LLVMIR/LLVMDialect.h>
#include <mlir/IR/DialectRegistry.h>
#include <mlir/Tools/mlir-opt/MlirOptMain.h>

auto main(
    int argc, char** argv
) -> int
{
    mlir::DialectRegistry registry;
    registry.insert<
        mlir::arith::ArithDialect,
        mlir::cf::ControlFlowDialect,
        mlir::func::FuncDialect,
        mlir::LLVM::LLVMDialect,
        tesselate::tsl::TslDialect>();
    tesselate::registerLowerTslPass();
    return mlir::asMainReturnCode(
        mlir::MlirOptMain(argc, argv, "Tesselate dialect tool", registry)
    );
}
