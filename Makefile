# CXX         = clang
CXX         = g++
CXXFLAGS    = -std=c++23 -O3 -flto -Wall -Wextra -march=native -funroll-loops -finline-functions -DNDEBUG -g3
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
				-Wuseless-cast \
				-Wduplicated-cond \
				-Wduplicated-branches \
				-Wlogical-op \
				-Wmisleading-indentation \
				-Wstrict-aliasing=2 \
				-Wredundant-decls \
				-Wdisabled-optimization \
				-Wduplicated-cond \
				-Wduplicated-branches \
				-Wlogical-op \
# 				-W-Weverything \
# 				-Wno-c++98-compat \
# 				-Wno-c++98-compat-pedantic

CXXFLAGS    += -g3 -fno-omit-frame-pointer
CXXFLAGS    += $(ARENA_FLAGS)
LDFLAGS     += -pthread

INCLUDE_DIRS := Include Include/Lexer Include/Parser Include/Memory Include/Utils Include/AST
SRC_DIRS     := Src Src/Lexer Src/Parser Src/Memory Src/Utils Src/AST
BUILDDIR     = build

INCLUDES := $(addprefix -I,$(INCLUDE_DIRS))
SOURCES  := $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.cpp))
OBJECTS  := $(patsubst %.cpp,$(BUILDDIR)/%.o,$(SOURCES))

PARSER_SOURCES := $(filter-out Src/Driver.cpp Src/LSPDriver.cpp,$(SOURCES))
PARSER_OBJECTS := $(patsubst %.cpp,$(BUILDDIR)/%.o,$(PARSER_SOURCES))

NAME = ASTDriver
ADDITIONAL_NAME = ASTdriver
LSP_DRIVER_NAME = LSPDriver

GREEN  = \033[0;32m
BLUE   = \033[0;34m
YELLOW = \033[1;33m
RED    = \033[0;31m
RESET  = \033[0m

all: dirs $(NAME) $(ADDITIONAL_NAME) $(LSP_DRIVER_NAME)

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

$(ADDITIONAL_NAME): $(NAME)
	@echo -e "$(GREEN)[COPY]$(RESET) Creating $(ADDITIONAL_NAME)"
	@cp $(NAME) $(ADDITIONAL_NAME)

$(LSP_DRIVER_NAME): $(BUILDDIR)/Src/LSPDriver.o $(PARSER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $(LSP_DRIVER_NAME)"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	@echo -e "$(RED)[CLEAN]$(RESET) Removing build directories"
	@rm -rf $(BUILDDIR)

fclean: clean
	@echo -e "$(RED)[FCLEAN]$(RESET) Removing binaries $(NAME), $(ADDITIONAL_NAME), and $(LSP_DRIVER_NAME)"
	@rm -f $(NAME) $(ADDITIONAL_NAME) $(LSP_DRIVER_NAME)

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
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS" NAME="ASTDriver-arena" ADDITIONAL_NAME="ASTdriver-arena" -s
	@$(MAKE) clean -s
	@echo -e "$(YELLOW)[BENCH]$(RESET) Building system-alloc variant..."
	@$(MAKE) ARENA_FLAGS="-DARENA_STATS -DARENA_USE_SYSTEM_ALLOC" NAME="ASTDriver-sysalloc" ADDITIONAL_NAME="ASTdriver-sysalloc" -s
	@echo -e "$(GREEN)[BENCH]$(RESET) === Arena allocator ==="
	@./ASTDriver-arena
	@echo -e "$(GREEN)[BENCH]$(RESET) === System allocator ==="
	@./ASTDriver-sysalloc

.PHONY: all clean fclean re dirs debug arena-stats arena-log arena-sysalloc arena-bench
