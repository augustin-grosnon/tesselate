#ifndef TESSELATE_DIALECT_TSLOPS_TD
#define TESSELATE_DIALECT_TSLOPS_TD

include "mlir/IR/OpBase.td"
include "mlir/IR/SymbolInterfaces.td"
include "mlir/Interfaces/SideEffectInterfaces.td"
include "mlir/Dialect/LLVMIR/LLVMTypes.td"

def Tsl_Dialect : Dialect {
  let name = "tsl";
  let summary = "Tesselate classes, dispatch and input/output above the LLVM dialect";
  let cppNamespace = "::tesselate::tsl";
  let dependentDialects = ["::mlir::LLVM::LLVMDialect"];
}

class Tsl_Op<string mnemonic, list<Trait> traits = []>
    : Op<Tsl_Dialect, mnemonic, traits>;

def Tsl_Scalar : AnyTypeOf<[I64, F64]>;

def Tsl_ClassOp : Tsl_Op<"class", [Symbol]> {
  let summary = "Describes the layout, fields and methods of a class";
  let description = [{
    Element 0 of `layout` holds the class id, which lowering assigns once the
    whole program is known. Element `i + 1` holds the field
    named `fields[i]`, written `Owner.name`. `methods` maps each method key to
    the function that runs it for this class, inherited ones included.
    `ancestors` lists every class this one derives from.
  }];
  let arguments = (ins
    SymbolNameAttr:$sym_name,
    TypeAttr:$layout,
    StrArrayAttr:$fields,
    DictionaryAttr:$methods,
    SymbolRefArrayAttr:$ancestors
  );
  let assemblyFormat = "$sym_name attr-dict";
  let hasVerifier = 1;
}

def Tsl_ClassIdOp : Tsl_Op<"class_id",
    [Pure, DeclareOpInterfaceMethods<SymbolUserOpInterface>]> {
  let summary = "The id that objects of a class hold in their header";
  let arguments = (ins FlatSymbolRefAttr:$class_name);
  let results = (outs I64:$id);
  let assemblyFormat = "$class_name attr-dict";
}

def Tsl_FieldAddrOp : Tsl_Op<"field_addr",
    [Pure, DeclareOpInterfaceMethods<SymbolUserOpInterface>]> {
  let summary = "Address of a field through a reference to a class or a subclass";
  let arguments = (ins
    LLVM_AnyPointer:$object,
    FlatSymbolRefAttr:$class_name,
    StrAttr:$field
  );
  let results = (outs LLVM_AnyPointer:$address);
  let assemblyFormat = "$object `,` $class_name `,` $field attr-dict `:` type($object) `->` type($address)";
}

def Tsl_DispatchOp : Tsl_Op<"dispatch",
    [DeclareOpInterfaceMethods<SymbolUserOpInterface>]> {
  let summary = "Calls the method that the runtime class of the receiver defines";
  let arguments = (ins
    FlatSymbolRefAttr:$class_name,
    StrAttr:$method,
    LLVM_AnyPointer:$receiver,
    Variadic<AnyType>:$arguments
  );
  let results = (outs Optional<AnyType>:$result);
  let assemblyFormat = [{
    $class_name `,` $method `(` $receiver (`,` $arguments^)? `)` attr-dict `:`
    functional-type(operands, results)
  }];
}

def Tsl_WriteOp : Tsl_Op<"write"> {
  let summary = "Writes a number without a newline";
  let arguments = (ins Tsl_Scalar:$value);
  let assemblyFormat = "$value attr-dict `:` type($value)";
}

def Tsl_WriteTextOp : Tsl_Op<"write_text"> {
  let summary = "Writes constant text";
  let arguments = (ins StrAttr:$text);
  let assemblyFormat = "$text attr-dict";
}

def Tsl_NewlineOp : Tsl_Op<"newline"> {
  let summary = "Ends the current output line";
  let assemblyFormat = "attr-dict";
}

def Tsl_ReadOp : Tsl_Op<"read"> {
  let summary = "Reads a number from the standard input";
  let results = (outs Tsl_Scalar:$value);
  let assemblyFormat = "attr-dict `:` type($value)";
}

#endif // TESSELATE_DIALECT_TSLOPS_TD
