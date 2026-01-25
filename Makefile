CXX         = g++
# CXXFLAGS    = -std=c++23 -O3 -flto -Wall -Wextra -march=native -funroll-loops -finline-functions -ffast-math -DNDEBUG
CXXFLAGS    = -std=c++23 -O3 -flto -Wall -Wextra -march=native -funroll-loops -finline-functions -ffast-math -DNDEBUG -fno-omit-frame-pointer -g
# CXXFLAGS    = -std=c++23 -O3 -flto -Wall -Wextra -march=native -funroll-loops -finline-functions -ffast-math -DNDEBUG -fno-omit-frame-pointer -g -fprofile-generate
# CXXFLAGS    = -std=c++23 -O3 -flto -Wall -Wextra -march=native -funroll-loops -finline-functions -ffast-math -DNDEBUG -fprofile-use
DEBUG_FLAGS = -std=c++23 -O0 -Wall -Wextra -g -fsanitize=address -fsanitize=undefined

INCLUDE_DIRS := Include Include/Lexer Include/Memory
SRC_DIRS     := Src Src/Lexer Src/Memory
BUILDDIR     = build

INCLUDES := $(addprefix -I,$(INCLUDE_DIRS))
SOURCES  := $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.cpp))
OBJECTS  := $(patsubst %.cpp,$(BUILDDIR)/%.o,$(SOURCES))

LEXER_SOURCES := $(filter-out Src/Driver.cpp Src/LexerJSON.cpp,$(SOURCES))
LEXER_OBJECTS := $(patsubst %.cpp,$(BUILDDIR)/%.o,$(LEXER_SOURCES))

NAME = LexerDriver
JSONNAME = LexerJSON

GREEN  = \033[0;32m
BLUE   = \033[0;34m
YELLOW = \033[1;33m
RED    = \033[0;31m
RESET  = \033[0m

all: dirs $(NAME) $(JSONNAME)

dirs:
	@echo -e "$(BLUE)[DIRS]$(RESET) Creating build directories..."
	@mkdir -p $(BUILDDIR)
	@for dir in $(SRC_DIRS); do mkdir -p $(BUILDDIR)/$$dir; done

$(BUILDDIR)/%.o: %.cpp
	@echo -e "$(YELLOW)[CXX]$(RESET) Compiling $<"
	@$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(NAME): $(BUILDDIR)/Src/Driver.o $(LEXER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $(NAME)"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(JSONNAME): $(BUILDDIR)/Src/LexerJSON.o $(LEXER_OBJECTS)
	@echo -e "$(GREEN)[LINK]$(RESET) Linking $(JSONNAME)"
	@$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	@echo -e "$(RED)[CLEAN]$(RESET) Removing build directories"
	@rm -rf $(BUILDDIR)

fclean: clean
	@echo -e "$(RED)[FCLEAN]$(RESET) Removing binaries $(NAME) and $(JSONNAME)"
	@rm -f $(NAME) $(JSONNAME)

re: fclean all

debug: fclean
	@echo -e "$(YELLOW)[DEBUG]$(RESET) Building in debug mode"
	@$(MAKE) CXXFLAGS="$(DEBUG_FLAGS)" -s

.PHONY: all clean fclean re dirs
