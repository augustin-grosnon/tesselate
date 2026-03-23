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
		-Wno-c++98-compat-pedantic \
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

INCLUDES = $(addprefix -I,$(INCLUDE_DIRS))

SOURCES = $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.cpp))
OBJECTS = $(patsubst %.cpp,$(BUILDDIR)/%.o,$(SOURCES))

NONDRIVER_SOURCES = $(filter-out Src/Driver.cpp Src/LSPDriver.cpp,$(SOURCES))
NONDRIVER_OBJECTS = $(patsubst %.cpp,$(BUILDDIR)/%.o,$(NONDRIVER_SOURCES))

DEPFILES = $(OBJECTS:.o=.d)

DRIVERS = Driver LSPDriver
ARENA_VARIANTS = arena sysalloc
HASHTABLE_VARIANTS = hashtable-custom hashtable-std

BINARIES = $(addprefix $(BUILDDIR)/,$(DRIVERS)) \
           $(addprefix $(BUILDDIR)/,$(foreach v,$(ARENA_VARIANTS),CodeGenerationDriver-$(v))) \
           $(addprefix $(BUILDDIR)/,$(foreach v,$(HASHTABLE_VARIANTS),CodeGenerationDriver-$(v))) \
           $(addprefix $(BUILDDIR)/,$(foreach v,$(HASHTABLE_VARIANTS),LSPDriver-$(v)))

DRIVERS = CodeGenerationDriver LSPDriver
ARENA_VARIANTS = arena sysalloc
HASHTABLE_VARIANTS = hashtable-custom hashtable-std

GREEN  = \033[0;32m
BLUE   = \033[0;34m
YELLOW = \033[1;33m
RED    = \033[0;31m
RESET  = \033[0m

all: dirs $(addprefix $(BUILDDIR)/,$(DRIVERS))

dirs:
	@echo -e "$(BLUE)[DIRS]$(RESET) Creating build directories..."
	@mkdir -p $(BUILDDIR)
	@$(foreach dir,$(SRC_DIRS),mkdir -p $(BUILDDIR)/$(dir);)

$(BUILDDIR)/%.o: %.cpp
	@echo -e "$(YELLOW)[CXX]$(RESET) Compiling $<"
	@$(CXX) $(CXXFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

$(BUILDDIR)/CodeGenerationDriver: $(BUILDDIR)/Src/Driver.o $(NONDRIVER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking CodeGenerationDriver"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(BUILDDIR)/LSPDriver: $(BUILDDIR)/Src/LSPDriver.o $(NONDRIVER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking LSPDriver"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

bench/%: dirs $(NONDRIVER_OBJECTS) $(BUILDDIR)/Src/Driver.o
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $@"
	@$(CXX) $(CXXFLAGS) $(filter %.o,$^) $(filter %.o,$^) $(LDFLAGS) -o $@

-include $(DEPFILES)

clean:
	@echo -e "$(RED)[CLEAN]$(RESET) Removing build directories"
	@rm -rf $(BUILDDIR)

fclean: clean
	@echo -e "$(RED)[FCLEAN]$(RESET) Removing binaries"
	@rm -f $(addprefix $(BUILDDIR)/,$(DRIVERS))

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

arena-bench: fclean
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS" $(BUILDDIR)/bench/CodeGenerationDriver-arena
	@./$(BUILDDIR)/bench/CodeGenerationDriver-arena
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS -DARENA_USE_SYSTEM_ALLOC" $(BUILDDIR)/bench/CodeGenerationDriver-sysalloc
	@./$(BUILDDIR)/bench/CodeGenerationDriver-sysalloc

hashtable-bench: fclean
	@$(MAKE) $(BUILDDIR)/bench/CodeGenerationDriver-hashtable-custom
	@./$(BUILDDIR)/bench/CodeGenerationDriver-hashtable-custom Test/Src/Valid/semantic_coverage.src
	@$(MAKE) CXXFLAGS+="-DHASHTABLE_USE_STD" $(BUILDDIR)/bench/CodeGenerationDriver-hashtable-std
	@./$(BUILDDIR)/bench/CodeGenerationDriver-hashtable-std Test/Src/Valid/semantic_coverage.src

.PHONY: all clean fclean re dirs debug arena-stats arena-log arena-sysalloc arena-bench hashtable-bench
