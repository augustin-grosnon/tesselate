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
#       -Weverything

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

INCLUDE_DIRS := include
SRC_DIRS     := src src/Lexer src/Parser src/Memory src/Utils src/Utils/IO \
                src/Utils/Concurrency src/Utils/Diagnostics src/AST \
                src/Semantic src/Codegen

BUILDDIR = build
BENCHDIR = bench

INCLUDES = $(addprefix -I,$(INCLUDE_DIRS))

SOURCES = $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.cpp))
OBJECTS = $(patsubst %.cpp,$(BUILDDIR)/%.o,$(SOURCES))

NONDRIVER_SOURCES = $(filter-out src/Driver.cpp src/LSPDriver.cpp,$(SOURCES))
NONDRIVER_OBJECTS = $(patsubst %.cpp,$(BUILDDIR)/%.o,$(NONDRIVER_SOURCES))

DEPFILES = $(OBJECTS:.o=.d)

DRIVER_NAME := CodeGenerationDriver
LSP_DRIVER_NAME := LSPDriver
DRIVER_NAMES := $(DRIVER_NAME) $(LSP_DRIVER_NAME)

ARENA_VARIANTS     := arena sysalloc
HASHTABLE_VARIANTS := hashtable-custom hashtable-std

BENCH_BINS := $(foreach var,$(ARENA_VARIANTS) $(HASHTABLE_VARIANTS),$(BENCHDIR)/$(DRIVER_NAME)-$(var))

GREEN  = \033[0;32m
BLUE   = \033[0;34m
YELLOW = \033[1;33m
RED    = \033[0;31m
RESET  = \033[0m

all: dirs $(DRIVER_NAMES)

dirs:
	@echo -e "$(BLUE)[DIRS]$(RESET) Creating build directories..."
	@mkdir -p $(BUILDDIR) $(BENCHDIR)
	@$(foreach dir,$(SRC_DIRS),mkdir -p $(BUILDDIR)/$(dir);)

$(BUILDDIR)/%.o: %.cpp dirs
	@echo -e "$(YELLOW)[CXX]$(RESET) Compiling $<"
	@$(CXX) $(CXXFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

$(DRIVER_NAME): $(BUILDDIR)/src/Driver.o $(NONDRIVER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $@"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(LSP_DRIVER_NAME): $(BUILDDIR)/src/LSPDriver.o $(NONDRIVER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $@"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(BENCHDIR)/%: $(BUILDDIR)/src/Driver.o $(NONDRIVER_OBJECTS) dirs
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $@"
	@variant=$$(basename $@ | sed 's/$(DRIVER_NAME)-//'); \
	BENCH_OBJDIR=$(BUILDDIR)/bench-$$variant; \
	mkdir -p $$BENCH_OBJDIR; \
	for src in $(NONDRIVER_SOURCES); do \
		obj=$$BENCH_OBJDIR/$$(basename $$src .cpp).o; \
		flags=""; \
		if [ "$$variant" = "arena" ]; then flags="-DARENA_STATS"; fi; \
		if [ "$$variant" = "sysalloc" ]; then flags="-DARENA_STATS -DARENA_USE_SYSTEM_ALLOC"; fi; \
		if [ "$$variant" = "hashtable-std" ]; then flags="-DHASHTABLE_USE_STD"; fi; \
		$(CXX) $(CXXFLAGS) $(INCLUDES) $$flags -MMD -MP -c $$src -o $$obj; \
	done; \
	OBJ_FILES=$$(find $$BENCH_OBJDIR -name '*.o'); \
	flags=""; \
	if [ "$$variant" = "arena" ]; then flags="-DARENA_STATS"; fi; \
	if [ "$$variant" = "sysalloc" ]; then flags="-DARENA_STATS -DARENA_USE_SYSTEM_ALLOC"; fi; \
	if [ "$$variant" = "hashtable-std" ]; then flags="-DHASHTABLE_USE_STD"; fi; \
	$(CXX) $(CXXFLAGS) $$flags $$OBJ_FILES $(BUILDDIR)/src/Driver.o -o $@ $(LDFLAGS)

bench: $(BENCH_BINS)

-include $(DEPFILES)

clean:
	@echo -e "$(RED)[CLEAN]$(RESET) Removing build directories"
	@rm -rf $(BUILDDIR) $(BENCHDIR)

fclean: clean
	@echo -e "$(RED)[FCLEAN]$(RESET) Removing binaries"
	@rm -f $(DRIVER_NAMES) $(BENCH_BINS)

re: fclean all

debug: fclean
	@echo -e "$(YELLOW)[DEBUG]$(RESET) Building in debug mode"
	@$(MAKE) BUILD=debug all

.PHONY: all clean fclean re dirs debug bench
