cmake_minimum_required(VERSION 3.25)

project(
    Tesselate
    VERSION 0.1.0
    LANGUAGES C CXX
)

find_program(CCACHE_PROGRAM ccache)

if (CCACHE_PROGRAM)
    set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

option(
    TESSELATE_ENABLE_SANITIZERS
    "Build with AddressSanitizer and UBSan"
    OFF
)

option(
    TESSELATE_SYSTEM_ALLOC
    "Allocate with the system allocator instead of the arena"
    OFF
)

option(
    TESSELATE_STD_HASHTABLE
    "Use std::unordered_map instead of the custom hash table"
    OFF
)

find_package(MLIR REQUIRED CONFIG)

list(
    APPEND
    CMAKE_MODULE_PATH
    "${MLIR_CMAKE_DIR}"
    "${LLVM_CMAKE_DIR}"
)

include(TableGen)
include(AddLLVM)
include(AddMLIR)

add_subdirectory(include/tesselate/Dialect)

add_library(
    TesselateOptions
    INTERFACE
)

target_compile_features(
    TesselateOptions
    INTERFACE
        cxx_std_23
)

if (MSVC)
    target_compile_options(
        TesselateOptions
        INTERFACE
            /W4
    )
else()
    target_compile_options(
        TesselateOptions
        INTERFACE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            -Wconversion
            -Wsign-conversion
            -Wold-style-cast
            -Woverloaded-virtual
            -Wnon-virtual-dtor
            -Wimplicit-fallthrough
    )
endif()

if (TESSELATE_ENABLE_SANITIZERS)
    target_compile_options(
        TesselateOptions
        INTERFACE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
    )
    target_link_options(
        TesselateOptions
        INTERFACE
            -fsanitize=address,undefined
    )
endif()

add_library(
    TesselateCore
    STATIC
)

target_sources(
    TesselateCore
    PRIVATE
        src/AST/ASTNode.cpp
        src/AST/ASTVisitor.cpp
        src/AST/DotASTWriter.cpp
        src/AST/TextASTWriter.cpp

        src/Frontend/Frontend.cpp

        src/Lexer/Lexer.cpp

        src/Memory/Arena.cpp
        src/Memory/StringInterner.cpp

        src/Parser/Parser.cpp

        src/Semantic/SemanticAnalyzer.cpp
        src/Semantic/SemanticError.cpp
        src/Semantic/SymbolTable.cpp
        src/Semantic/SymbolTableWriter.cpp
        src/Semantic/TypeChecker.cpp

        src/Utils/IO/FileWriter.cpp
)

target_include_directories(
    TesselateCore
    PUBLIC
        include
)

find_package(Threads REQUIRED)

target_link_libraries(
    TesselateCore
    PUBLIC
        Threads::Threads
    PRIVATE
        TesselateOptions
)

if (TESSELATE_SYSTEM_ALLOC)
    target_compile_definitions(TesselateCore PUBLIC ARENA_USE_SYSTEM_ALLOC)
endif()

if (TESSELATE_STD_HASHTABLE)
    target_compile_definitions(TesselateCore PUBLIC HASHTABLE_USE_STD)
endif()

add_library(
    TesselateDialect
    STATIC
        src/Dialect/Tsl.cpp
)

add_dependencies(
    TesselateDialect
    TesselateTslIncGen
)

target_include_directories(
    TesselateDialect
    PUBLIC
        include
)

target_include_directories(
    TesselateDialect
    SYSTEM
    PUBLIC
        ${CMAKE_BINARY_DIR}/include
        ${MLIR_INCLUDE_DIRS}
        ${LLVM_INCLUDE_DIRS}
)

target_link_libraries(
    TesselateDialect
    PUBLIC
        MLIR
        LLVM
    PRIVATE
        TesselateOptions
)

add_executable(
    tesselate-lsp
    src/lsp.cpp
    src/Server/Analysis.cpp
    src/Server/Server.cpp
    src/Server/Transport.cpp
)

target_include_directories(
    tesselate-lsp
    SYSTEM
    PRIVATE
        ${LLVM_INCLUDE_DIRS}
)

target_link_libraries(
    tesselate-lsp
    PRIVATE
        TesselateCore
        TesselateOptions
        LLVM
)

add_library(
    tesselate_runtime
    STATIC
        runtime/runtime.c
)

target_compile_features(
    tesselate_runtime
    PRIVATE
        c_std_11
)

target_compile_options(
    tesselate_runtime
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_library(
    TesselateBackend
    STATIC
        src/Backend/Emitter.cpp
        src/Backend/Linker.cpp
        src/Backend/Lowering.cpp
        src/Backend/MLIRGen.cpp
        src/Backend/ProgramModel.cpp
)

target_link_libraries(
    TesselateBackend
    PUBLIC
        TesselateCore
        TesselateDialect
    PRIVATE
        TesselateOptions
)

add_dependencies(
    TesselateBackend
    tesselate_runtime
)

add_executable(
    tesselate
    src/main.cpp
)

target_link_libraries(
    tesselate
    PRIVATE
        TesselateBackend
        TesselateOptions
)

add_executable(
    tsl-opt
    tools/tsl-opt.cpp
)

target_link_libraries(
    tsl-opt
    PRIVATE
        TesselateBackend
        TesselateOptions
)

install(
    TARGETS
        tesselate
        tesselate-lsp
    RUNTIME DESTINATION bin
)

install(
    TARGETS
        tesselate_runtime
    ARCHIVE DESTINATION lib
)

enable_testing()

find_package(
    Python3
    REQUIRED
    COMPONENTS
        Interpreter
)

add_test(
    NAME programs
    COMMAND
        Python3::Interpreter
        ${CMAKE_SOURCE_DIR}/tests/run.py
        $<TARGET_FILE:tesselate>
        ${CMAKE_SOURCE_DIR}/tests/programs
)

add_test(
    NAME language-server
    COMMAND
        Python3::Interpreter
        ${CMAKE_SOURCE_DIR}/tests/lsp.py
        $<TARGET_FILE:tesselate-lsp>
        ${CMAKE_SOURCE_DIR}/tests
)

find_program(NPM_PROGRAM npm)

if (NPM_PROGRAM AND EXISTS ${CMAKE_SOURCE_DIR}/editors/vscode/node_modules)
    add_test(
        NAME editor
        COMMAND ${NPM_PROGRAM} run compile
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/editors/vscode
    )
endif()

add_test(
    NAME dialect-verifier
    COMMAND
        tsl-opt
        --verify-diagnostics
        --split-input-file
        ${CMAKE_SOURCE_DIR}/tests/dialect/invalid.mlir
)

find_program(FILECHECK_PROGRAM NAMES FileCheck FileCheck-22)

if (FILECHECK_PROGRAM)
    add_test(
        NAME dialect-lowering
        COMMAND
            sh -c "$<TARGET_FILE:tsl-opt> --lower-tsl $0 | ${FILECHECK_PROGRAM} $0"
            ${CMAKE_SOURCE_DIR}/tests/dialect/lowering.mlir
    )
endif()
