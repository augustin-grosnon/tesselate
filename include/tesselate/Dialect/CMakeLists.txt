include_directories(SYSTEM ${MLIR_INCLUDE_DIRS})

set(LLVM_TARGET_DEFINITIONS TslOps.td)
mlir_tablegen(TslOps.h.inc -gen-op-decls)
mlir_tablegen(TslOps.cpp.inc -gen-op-defs)
mlir_tablegen(TslDialect.h.inc -gen-dialect-decls -dialect=tsl)
mlir_tablegen(TslDialect.cpp.inc -gen-dialect-defs -dialect=tsl)
add_public_tablegen_target(TesselateTslIncGen)
