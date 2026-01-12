CXX         = g++
CXXFLAGS    = -std=c++23 -O3 -flto -Wall -Wextra -march=native -funroll-loops
DEBUG_FLAGS = -std=c++23 -O0 -Wall -Wextra -g -fsanitize=address -fsanitize=undefined

INCLUDE_DIRS := Include Include/Lexer Include/Memory
SRC_DIRS     := Src Src/Lexer Src/Memory
BUILDDIR     = build

INCLUDES := $(addprefix -I,$(INCLUDE_DIRS))
SOURCES  := $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.cpp))
OBJECTS  := $(patsubst %.cpp,$(BUILDDIR)/%.o,$(SOURCES))

NAME = LexerDriver

GREEN  = \033[0;32m
BLUE   = \033[0;34m
YELLOW = \033[1;33m
RED    = \033[0;31m
RESET  = \033[0m

all: dirs $(NAME)

dirs:
	@echo -e "$(BLUE)[DIRS]$(RESET) Creating build directories..."
	@mkdir -p $(BUILDDIR)
	@for dir in $(SRC_DIRS); do mkdir -p $(BUILDDIR)/$$dir; done

$(BUILDDIR)/%.o: %.cpp
	@echo -e "$(YELLOW)[CXX]$(RESET) Compiling $<"
	@$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(NAME): $(OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $(NAME)"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	@echo -e "$(RED)[CLEAN]$(RESET) Removing build directory"
	@rm -rf $(BUILDDIR)

fclean: clean
	@echo -e "$(RED)[FCLEAN]$(RESET) Removing binary $(NAME)"
	@rm -f $(NAME)

re: fclean all

debug: fclean
	@echo -e "$(YELLOW)[DEBUG]$(RESET) Building in debug mode"
	@$(MAKE) CXXFLAGS="$(DEBUG_FLAGS)" -s

.PHONY: all clean fclean re dirs
