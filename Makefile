CXX         = clang++
CXXFLAGS    = -std=c++23 -O3 -flto -march=native -funroll-loops -finline-functions -DNDEBUG
# CXXFLAGS    = -std=c++23 -O3 -flto -Wall -Wextra -march=native -funroll-loops -finline-functions -ffast-math -DNDEBUG -fno-omit-frame-pointer -g
DEBUG_FLAGS = -std=c++23 -O0 -Wall -Wextra -g -fsanitize=address,undefined
# DEBUG_FLAGS = -std=c++23 -O0 -Wall -Wextra -g -fsanitize=address,undefined -fanalyzer

ARENA_FLAGS ?=

CXXFLAGS	+= -Wall -Wextra -Wpedantic \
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
# 				-Weverything

CXXFLAGS    += -g3 -fno-omit-frame-pointer
CXXFLAGS    += $(ARENA_FLAGS)
LDFLAGS     += -pthread

INCLUDE_DIRS := Include
SRC_DIRS     := Src Src/Lexer Src/Parser Src/Memory Src/Utils Src/Utils/IO Src/Utils/Concurrency Src/Utils/Diagnostics Src/AST Src/Semantic
BUILDDIR     = build

INCLUDES := $(addprefix -I,$(INCLUDE_DIRS))
SOURCES  := $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.cpp))
OBJECTS  := $(patsubst %.cpp,$(BUILDDIR)/%.o,$(SOURCES))

PARSER_SOURCES := $(filter-out Src/Driver.cpp Src/LSPDriver.cpp,$(SOURCES))
PARSER_OBJECTS := $(patsubst %.cpp,$(BUILDDIR)/%.o,$(PARSER_SOURCES))

NAME = SemanticalAnalyzerDriver
LSP_DRIVER_NAME = LSPDriver

GREEN  = \033[0;32m
BLUE   = \033[0;34m
YELLOW = \033[1;33m
RED    = \033[0;31m
RESET  = \033[0m

all: dirs $(NAME) $(LSP_DRIVER_NAME)

dirs:
	@echo -e "$(BLUE)[DIRS]$(RESET) Creating build directories..."
	@mkdir -p $(BUILDDIR)
	@for dir in $(SRC_DIRS); do mkdir -p $(BUILDDIR)/$$dir; done

$(BUILDDIR)/%.o: %.cpp
	@echo -e "$(YELLOW)[CXX]$(RESET) Compiling $<"
	@$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(NAME): $(BUILDDIR)/Src/Driver.o $(PARSER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $(NAME)"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(LSP_DRIVER_NAME): $(BUILDDIR)/Src/LSPDriver.o $(PARSER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $(LSP_DRIVER_NAME)"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	@echo -e "$(RED)[CLEAN]$(RESET) Removing build directories"
	@rm -rf $(BUILDDIR)

fclean: clean
	@echo -e "$(RED)[FCLEAN]$(RESET) Removing binaries"
	@rm -f $(NAME) $(LSP_DRIVER_NAME) SemanticalAnalyzerDriver-arena SRCdriver-arena SemanticalAnalyzerDriver-sysalloc SRCdriver-sysalloc SemanticalAnalyzerDriver-hashtable-custom SRCdriver-hashtable-custom LSPDriver-hashtable-custom SemanticalAnalyzerDriver-hashtable-std SRCdriver-hashtable-std LSPDriver-hashtable-std

re: fclean all

debug: fclean
	@echo -e "$(YELLOW)[DEBUG]$(RESET) Building in debug mode"
	@$(MAKE) CXXFLAGS="$(DEBUG_FLAGS)" -s

arena-stats: fclean
	@echo -e "$(YELLOW)[ARENA]$(RESET) Building with ARENA_STATS"
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS" -s

arena-log: fclean
	@echo -e "$(YELLOW)[ARENA]$(RESET) Building with ARENA_STATS + ARENA_LOG"
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS -DARENA_LOG" -s

arena-sysalloc: fclean
	@echo -e "$(YELLOW)[ARENA]$(RESET) Building with ARENA_STATS + ARENA_USE_SYSTEM_ALLOC"
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS -DARENA_USE_SYSTEM_ALLOC" -s

arena-bench: fclean
	@echo -e "$(YELLOW)[BENCH]$(RESET) Building arena variant..."
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS" NAME="SemanticalAnalyzerDriver-arena" ADDITIONAL_NAME="SRCdriver-arena" -s
	@$(MAKE) clean -s
	@echo -e "$(YELLOW)[BENCH]$(RESET) Building system-alloc variant..."
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS -DARENA_USE_SYSTEM_ALLOC" NAME="SemanticalAnalyzerDriver-sysalloc" ADDITIONAL_NAME="SRCdriver-sysalloc" -s
	@echo -e "$(GREEN)[BENCH]$(RESET) === Arena allocator ==="
	@./SemanticalAnalyzerDriver-arena
	@echo -e "$(GREEN)[BENCH]$(RESET) === System allocator ==="
	@./SemanticalAnalyzerDriver-sysalloc

hashtable-bench: fclean
	@echo -e "$(YELLOW)[BENCH]$(RESET) Building custom hash table variant..."
	@$(MAKE) NAME="SemanticalAnalyzerDriver-hashtable-custom" ADDITIONAL_NAME="SRCdriver-hashtable-custom" LSP_DRIVER_NAME="LSPDriver-hashtable-custom" -s
	@$(MAKE) clean -s
	@echo -e "$(YELLOW)[BENCH]$(RESET) Building std::unordered_map variant..."
	@$(MAKE) CXXFLAGS+="-DHASHTABLE_USE_STD" NAME="SemanticalAnalyzerDriver-hashtable-std" ADDITIONAL_NAME="SRCdriver-hashtable-std" LSP_DRIVER_NAME="LSPDriver-hashtable-std" -s
	@echo -e "$(GREEN)[BENCH]$(RESET) === Custom hash table ==="
	@./SemanticalAnalyzerDriver-hashtable-custom Test/Src/Valid/semantic_coverage.src
	@echo -e "$(GREEN)[BENCH]$(RESET) === std::unordered_map ==="
	@./SemanticalAnalyzerDriver-hashtable-std Test/Src/Valid/semantic_coverage.src

.PHONY: all clean fclean re dirs debug arena-stats arena-log arena-sysalloc arena-bench hashtable-bench
