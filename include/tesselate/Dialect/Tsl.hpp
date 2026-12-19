#ifndef TESSELATE_DIALECT_TSL_HPP
#define TESSELATE_DIALECT_TSL_HPP

#include <mlir/Bytecode/BytecodeOpInterface.h>
#include <mlir/Dialect/LLVMIR/LLVMDialect.h>
#include <mlir/Dialect/LLVMIR/LLVMTypes.h>
#include <mlir/IR/BuiltinAttributes.h>
#include <mlir/IR/Dialect.h>
#include <mlir/IR/OpDefinition.h>
#include <mlir/IR/SymbolTable.h>
#include <mlir/Interfaces/SideEffectInterfaces.h>
#include <tesselate/Dialect/TslDialect.h.inc>

#define GET_OP_CLASSES
#include <tesselate/Dialect/TslOps.h.inc>

#endif // TESSELATE_DIALECT_TSL_HPP
