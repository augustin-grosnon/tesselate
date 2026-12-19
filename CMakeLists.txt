cmake_minimum_required(VERSION 3.25)

project(
    Tesselate
    VERSION 0.1.0
    LANGUAGES CXX
)

find_program(CCACHE_PROGRAM ccache)

if (CCACHE_PROGRAM)
    set(CMAKE_CXX_TESSELATE_LAUNCHER "${CCACHE_PROGRAM}")
endif()

option(
    TESSELATE_ENABLE_SANITIZERS
    "Build with AddressSanitizer and UBSan"
    OFF
)

option(
    TESSELATE_ARENA_STATS
    "Collect arena allocation statistics"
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
    TesselateCore
    PUBLIC
        include
)

target_compile_features(
    TesselateCore
    PUBLIC
        cxx_std_23
)

find_package(Threads REQUIRED)

target_link_libraries(
    TesselateCore
    PUBLIC
        Threads::Threads
)

if (TESSELATE_ARENA_STATS)
    target_compile_definitions(TesselateCore PUBLIC ARENA_STATS)
endif()

if (TESSELATE_SYSTEM_ALLOC)
    target_compile_definitions(TesselateCore PUBLIC ARENA_STATS ARENA_USE_SYSTEM_ALLOC)
endif()

if (TESSELATE_STD_HASHTABLE)
    target_compile_definitions(TesselateCore PUBLIC HASHTABLE_USE_STD)
endif()

if (TESSELATE_ENABLE_SANITIZERS)
    target_compile_options(
        TesselateCore
        PUBLIC
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
    )
    target_link_options(
        TesselateCore
        PUBLIC
            -fsanitize=address,undefined
    )
endif()

if (MSVC)
    target_compile_options(
        TesselateCore
        PUBLIC
            /W4
    )
else()
    target_compile_options(
        TesselateCore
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
        TesselateCore
)

add_executable(
    LSPDriver
    src/LSPDriver.cpp
)

target_link_libraries(
    LSPDriver
    PRIVATE
        TesselateCore
)
