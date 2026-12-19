cmake_minimum_required(VERSION 3.25)

project(
    Compiler
    VERSION 0.1.0
    LANGUAGES CXX
)

find_program(CCACHE_PROGRAM ccache)

if (CCACHE_PROGRAM)
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

option(
    COMPILER_ENABLE_SANITIZERS
    "Build with AddressSanitizer and UBSan"
    OFF
)

option(
    COMPILER_ARENA_STATS
    "Collect arena allocation statistics"
    OFF
)

option(
    COMPILER_SYSTEM_ALLOC
    "Allocate with the system allocator instead of the arena"
    OFF
)

option(
    COMPILER_STD_HASHTABLE
    "Use std::unordered_map instead of the custom hash table"
    OFF
)

add_library(
    CompilerCore
    STATIC
)

target_sources(
    CompilerCore
    PRIVATE
        src/AST/ASTNode.cpp
        src/AST/ASTVisitor.cpp
        src/AST/DotASTWriter.cpp
        src/AST/JsonASTWriter.cpp
        src/AST/TextASTWriter.cpp

        src/Codegen/BuiltinEmitter.cpp
        src/Codegen/CodeGenerator.cpp
        src/Codegen/CodegenError.cpp
        src/Codegen/CodeGenVisitor.cpp

        src/Lexer/Lexer.cpp

        src/Memory/Arena.cpp
        src/Memory/StringInterner.cpp

        src/Parser/Parser.cpp

        src/Semantic/SemanticAnalyzer.cpp
        src/Semantic/SemanticError.cpp
        src/Semantic/SymbolTable.cpp
        src/Semantic/SymbolTableWriter.cpp
        src/Semantic/TypeChecker.cpp

        src/Utils/Concurrency/ThreadPool.cpp
        src/Utils/Diagnostics/StatsAccumulator.cpp
        src/Utils/IO/FileWriter.cpp
        src/Utils/IO/MappedFile.cpp
        src/Utils/IO/TokenWriter.cpp
)

target_include_directories(
    CompilerCore
    PUBLIC
        include
)

target_compile_features(
    CompilerCore
    PUBLIC
        cxx_std_23
)

find_package(Threads REQUIRED)

target_link_libraries(
    CompilerCore
    PUBLIC
        Threads::Threads
)

if (COMPILER_ARENA_STATS)
    target_compile_definitions(CompilerCore PUBLIC ARENA_STATS)
endif()

if (COMPILER_SYSTEM_ALLOC)
    target_compile_definitions(CompilerCore PUBLIC ARENA_STATS ARENA_USE_SYSTEM_ALLOC)
endif()

if (COMPILER_STD_HASHTABLE)
    target_compile_definitions(CompilerCore PUBLIC HASHTABLE_USE_STD)
endif()

if (COMPILER_ENABLE_SANITIZERS)
    target_compile_options(
        CompilerCore
        PUBLIC
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
    )
    target_link_options(
        CompilerCore
        PUBLIC
            -fsanitize=address,undefined
    )
endif()

if (MSVC)
    target_compile_options(
        CompilerCore
        PUBLIC
            /W4
    )
else()
    target_compile_options(
        CompilerCore
        PUBLIC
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

add_executable(
    CodeGenerationDriver
    src/Driver.cpp
)

target_link_libraries(
    CodeGenerationDriver
    PRIVATE
        CompilerCore
)

add_executable(
    LSPDriver
    src/LSPDriver.cpp
)

target_link_libraries(
    LSPDriver
    PRIVATE
        CompilerCore
)
