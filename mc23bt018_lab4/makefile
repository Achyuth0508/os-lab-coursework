CXX         := g++
CXXFLAGS    := -std=c++17 -Wall -O2
INCLUDES    := -Iinclude
SRC_DIR     := src
OBJ_DIR     := obj
BIN         := simulator

SRCS        := $(SRC_DIR)/main.cpp $(SRC_DIR)/PageTable.cpp $(SRC_DIR)/FrameTable.cpp
OBJS        := $(OBJ_DIR)/main.o $(OBJ_DIR)/PageTable.o $(OBJ_DIR)/FrameTable.o

FRAMES       := 1024
PAGE_SIZE    := 4096
TRACE_FILE   := traces/combined.trace

all: $(BIN) run-all

$(BIN): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp | $(OBJ_DIR)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

clean:
	rm -rf $(OBJ_DIR) $(BIN)

run-all: $(BIN)
	@echo "=============== RUNNING GLOBAL ALLOCATION ==============="
	@$(MAKE) --no-print-directory run-fifo ALLOC_POLICY=Global
	@$(MAKE) --no-print-directory run-lru ALLOC_POLICY=Global
	@$(MAKE) --no-print-directory run-random ALLOC_POLICY=Global
	@$(MAKE) --no-print-directory run-optimal ALLOC_POLICY=Global
	@echo "=============== RUNNING LOCAL ALLOCATION ==============="
	@$(MAKE) --no-print-directory run-fifo ALLOC_POLICY=Local
	@$(MAKE) --no-print-directory run-lru ALLOC_POLICY=Local
	@$(MAKE) --no-print-directory run-random ALLOC_POLICY=Local
	@$(MAKE) --no-print-directory run-optimal ALLOC_POLICY=Local
	@echo "========================================================"

run-fifo: $(BIN)
	@echo "\n--- [FIFO Policy | $(ALLOC_POLICY)] ---"
	./$(BIN) -p $(PAGE_SIZE) -n $(FRAMES) -r FIFO -a $(ALLOC_POLICY) $(TRACE_FILE)

run-lru: $(BIN)
	@echo "\n--- [LRU Policy | $(ALLOC_POLICY)] ---"
	./$(BIN) -p $(PAGE_SIZE) -n $(FRAMES) -r LRU -a $(ALLOC_POLICY) $(TRACE_FILE)

run-random: $(BIN)
	@echo "\n--- [Random Policy | $(ALLOC_POLICY)] ---"
	./$(BIN) -p $(PAGE_SIZE) -n $(FRAMES) -r Random -a $(ALLOC_POLICY) $(TRACE_FILE)

run-optimal: $(BIN)
	@echo "\n--- [Optimal Policy | $(ALLOC_POLICY)] ---"
	./$(BIN) -p $(PAGE_SIZE) -n $(FRAMES) -r Optimal -a $(ALLOC_POLICY) $(TRACE_FILE)

.PHONY: all clean run-all run-fifo run-lru run-random run-optimal
