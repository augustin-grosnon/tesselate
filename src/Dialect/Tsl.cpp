#include "tesselate/Dialect/Tsl.hpp"

#include <mlir/Dialect/LLVMIR/LLVMTypes.h>
#include <mlir/IR/Attributes.h>
#include <mlir/IR/BuiltinAttributes.h>
#include <mlir/IR/Operation.h>
#include <mlir/IR/SymbolTable.h>
#include <mlir/Support/LLVM.h>
#include <tesselate/Dialect/TslDialect.cpp.inc>

#define GET_OP_CLASSES
#include <tesselate/Dialect/TslOps.cpp.inc>

namespace tesselate::tsl
{

void TslDialect::initialize()
{
    addOperations<
#define GET_OP_LIST
#include <tesselate/Dialect/TslOps.cpp.inc>
        >();
}

namespace
{

auto lookupClass(
    mlir::Operation* user, mlir::SymbolTableCollection& symbolTable, mlir::FlatSymbolRefAttr name
) -> ClassOp
{
    auto found = symbolTable.lookupNearestSymbolFrom<ClassOp>(user, name);
    if (!found)
    {
        user->emitOpError() << "refers to unknown class " << name;
    }
    return found;
}

} // namespace

auto ClassOp::verify() -> mlir::LogicalResult
{
    const auto layout = mlir::dyn_cast<mlir::LLVM::LLVMStructType>(getLayout());
    if (!layout)
    {
        return emitOpError("layout must be an LLVM struct");
    }
    const auto elements = layout.getBody();
    if (elements.size() != getFields().size() + 1)
    {
        return emitOpError("layout has ") << elements.size() << " elements for "
                                          << getFields().size() << " fields and the class id";
    }
    if (!elements.front().isInteger(64))
    {
        return emitOpError("layout must start with the i64 class id");
    }
    return mlir::success();
}

auto ClassIdOp::verifySymbolUses(
    mlir::SymbolTableCollection& symbolTable
) -> mlir::LogicalResult
{
    return mlir::success(static_cast<bool>(lookupClass(*this, symbolTable, getClassNameAttr())));
}

auto FieldAddrOp::verifySymbolUses(
    mlir::SymbolTableCollection& symbolTable
) -> mlir::LogicalResult
{
    ClassOp owner = lookupClass(*this, symbolTable, getClassNameAttr());
    if (!owner)
    {
        return mlir::failure();
    }
    for (const mlir::Attribute field : owner.getFields())
    {
        if (mlir::cast<mlir::StringAttr>(field).getValue() == getField())
        {
            return mlir::success();
        }
    }
    return emitOpError("class ") << getClassName() << " has no field " << getField();
}

auto DispatchOp::verifySymbolUses(
    mlir::SymbolTableCollection& symbolTable
) -> mlir::LogicalResult
{
    ClassOp owner = lookupClass(*this, symbolTable, getClassNameAttr());
    if (!owner)
    {
        return mlir::failure();
    }
    if (!owner.getMethods().contains(getMethod()))
    {
        return emitOpError("class ") << getClassName() << " has no method " << getMethod();
    }
    return mlir::success();
}

} // namespace tesselate::tsl
