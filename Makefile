CXX      = clang++

BUILD ?= release

STD = -std=c++23

ARENA_FLAGS ?=

WARN += -Wall -Wextra -Wpedantic \
        -Wshadow \
        -Wconversion -Wsign-conversion \
        -Wno-null-dereference \
        -Wdouble-promotion \
        -Wformat=2 \
        -Wimplicit-fallthrough \
        -Wcast-align \
        -Wcast-qual \
        -Wundef \
        -Wnon-virtual-dtor \
        -Woverloaded-virtual \
        -Wold-style-cast \
        -Wmisleading-indentation \
        -Wstrict-aliasing=2 \
        -Wredundant-decls \
        -Wdisabled-optimization \
        -Wno-c++98-compat \
        -Wno-c++98-compat-pedantic
# 		-Weverything

OPT = -O3 -flto -march=native -DNDEBUG
OPT += -funroll-loops -finline-functions

DBG = -O0 -g3 -fsanitize=address,undefined -fno-omit-frame-pointer
# DBG += -fanalyzer

COMMON = $(STD) $(WARN) -pthread

ifeq ($(BUILD),debug)
CXXFLAGS = $(COMMON) $(DBG) $(ARENA_FLAGS)
BUILD_STR = DEBUG
BUILD_DIR = build/debug
else
CXXFLAGS = $(COMMON) $(OPT) $(ARENA_FLAGS)
BUILD_STR = RELEASE
BUILD_DIR = build/release
endif

LDFLAGS = -flto -pthread

INCLUDE_DIRS := Include
SRC_DIRS     := Src Src/Lexer Src/Parser Src/Memory Src/Utils Src/Utils/IO \
                Src/Utils/Concurrency Src/Utils/Diagnostics Src/AST \
                Src/Semantic Src/Codegen

BUILDDIR = build
BENCHDIR = bench

INCLUDES = $(addprefix -I,$(INCLUDE_DIRS))

SOURCES = $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.cpp))
OBJECTS = $(patsubst %.cpp,$(BUILDDIR)/%.o,$(SOURCES))

NONDRIVER_SOURCES = $(filter-out Src/Driver.cpp Src/LSPDriver.cpp,$(SOURCES))
NONDRIVER_OBJECTS = $(patsubst %.cpp,$(BUILDDIR)/%.o,$(NONDRIVER_SOURCES))

DEPFILES = $(OBJECTS:.o=.d)

DRIVER_NAME := CodeGenerationDriver
LSP_DRIVER_NAME := LSPDriver
DRIVER_NAMES := $(DRIVER_NAME) $(LSP_DRIVER_NAME)

ARENA_VARIANTS     := arena sysalloc
HASHTABLE_VARIANTS := hashtable-custom hashtable-std

BENCH_BINS := $(foreach var,$(ARENA_VARIANTS),$(BENCHDIR)/$(DRIVER_NAME)-$(var)) \
              $(foreach var,$(HASHTABLE_VARIANTS),$(BENCHDIR)/$(DRIVER_NAME)-$(var))

GREEN  = \033[0;32m
BLUE   = \033[0;34m
YELLOW = \033[1;33m
RED    = \033[0;31m
RESET  = \033[0m

all: dirs $(DRIVER_NAMES)

dirs:
	@echo -e "$(BLUE)[DIRS]$(RESET) Creating build directories..."
	@mkdir -p $(BUILDDIR)
	@mkdir -p $(BENCHDIR)
	@$(foreach dir,$(SRC_DIRS),mkdir -p $(BUILDDIR)/$(dir);)

$(BUILDDIR)/%.o: %.cpp
	@echo -e "$(YELLOW)[CXX]$(RESET) Compiling $<"
	@$(CXX) $(CXXFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

$(DRIVER_NAME): $(BUILDDIR)/Src/Driver.o $(NONDRIVER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $@"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(LSP_DRIVER_NAME): $(BUILDDIR)/Src/LSPDriver.o $(NONDRIVER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $@"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(BENCHDIR)/%: dirs $(NONDRIVER_OBJECTS) $(BUILDDIR)/Src/Driver.o
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $@"
	@flags=
	@if echo $@ | grep -q "arena"; then flags="-DARENA_STATS"; fi
	@if echo $@ | grep -q "sysalloc"; then flags="-DARENA_STATS -DARENA_USE_SYSTEM_ALLOC"; fi
	@if echo $@ | grep -q "hashtable-std"; then flags="-DHASHTABLE_USE_STD"; fi
	@$(CXX) $(CXXFLAGS) $$flags $(NONDRIVER_OBJECTS) $(BUILDDIR)/Src/Driver.o -o $@ $(LDFLAGS)

-include $(DEPFILES)

clean:
	@echo -e "$(RED)[CLEAN]$(RESET) Removing build directories"
	@rm -rf $(BUILDDIR)

fclean: clean
	@echo -e "$(RED)[FCLEAN]$(RESET) Removing binaries"
	@rm -f $(DRIVER_NAMES) $(BENCH_BINS)

re: fclean all

debug: fclean
	@echo -e "$(YELLOW)[DEBUG]$(RESET) Building in debug mode"
	@$(MAKE) BUILD=debug all

arena-stats: fclean
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS" all

arena-log: fclean
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS -DARENA_LOG" all

arena-sysalloc: fclean
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS -DARENA_USE_SYSTEM_ALLOC" all

.PHONY: all clean fclean re dirs debug arena-stats arena-log arena-sysalloc
