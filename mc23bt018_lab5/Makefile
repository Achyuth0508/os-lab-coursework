# ===== Compiler & Flags =====
CXX       = g++
CXXFLAGS  = -std=c++17 -Wall -g -O2
LDFLAGS   = -lpthread -lrt

# ===== Defaults for network runs (override on the command line) =====
IP    ?= 127.0.0.1
PORT  ?= 12345

# ===== Common sources/objects =====
COMMON_SRC = src/common/ppm.cpp src/common/sharpen.cpp
COMMON_OBJ = $(COMMON_SRC:.cpp=.o)

# ===== Phony targets =====
.PHONY: all build clean help \
        part1_build part1 \
        part2_1_build part2_1 \
        part2_2_build part2_2 \
        part2_3_build part2_3 \
        part3_1_build part3_1_A_build part3_1_B_build run_part3_1_A run_part3_1_B \
        part3_2_build part3_2_A_build part3_2_B_build run_part3_2_A run_part3_2_B

# ===== Default =====
all: build
build: part1_build part2_1_build part2_2_build part2_3_build part3_1_build part3_2_build

# ===== Compile common objects =====
$(COMMON_OBJ): %.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# ===== Part 1: Baseline (single process) =====
part1_build: $(COMMON_OBJ) src/part1/main_part1.cpp
	$(CXX) $(CXXFLAGS) src/part1/main_part1.cpp $(COMMON_OBJ) -o part1 $(LDFLAGS)

part1: part1_build
	./part1

# ===== Part 2.1: Processes + Pipes (streaming tiles) =====
part2_1_build: $(COMMON_OBJ) src/part2_1_pipes/main_part2_1.cpp
	$(CXX) $(CXXFLAGS) src/part2_1_pipes/main_part2_1.cpp $(COMMON_OBJ) -o part2_1 $(LDFLAGS)

part2_1: part2_1_build
	./part2_1

# ===== Part 2.2: Processes + Shared Memory + Atomics (streaming tiles) =====
part2_2_build: $(COMMON_OBJ) src/part2_2_procs_atomics/main_part2_2.cpp
	$(CXX) $(CXXFLAGS) src/part2_2_procs_atomics/main_part2_2.cpp $(COMMON_OBJ) -o part2_2 $(LDFLAGS)

part2_2: part2_2_build
	./part2_2

# ===== Part 2.3: Threads + Semaphores (streaming tiles) =====
part2_3_build: $(COMMON_OBJ) src/part2_3_threads_semaphores/main_part2_3.cpp
	$(CXX) $(CXXFLAGS) src/part2_3_threads_semaphores/main_part2_3.cpp $(COMMON_OBJ) -o part2_3 $(LDFLAGS)

part2_3: part2_3_build
	./part2_3

# ===== Part 3.1: Sockets — (S1+S2) on A -> (S3) on B =====
part3_1_build: $(COMMON_OBJ) src/part3_1/part3_1_A.cpp src/part3_1/part3_1_B.cpp
	$(CXX) $(CXXFLAGS) src/part3_1/part3_1_A.cpp $(COMMON_OBJ) -o part3_1_A $(LDFLAGS)
	$(CXX) $(CXXFLAGS) src/part3_1/part3_1_B.cpp $(COMMON_OBJ) -o part3_1_B $(LDFLAGS)

part3_1_A_build: part3_1_build
	@echo "Part 3.1 Server built -> ./part3_1_A $(IP) $(PORT)"

part3_1_B_build: part3_1_build
	@echo "Part 3.1 Client built -> ./part3_1_B $(IP) $(PORT)"

run_part3_1_A: part3_1_A_build
	./part3_1_A $(IP) $(PORT)

run_part3_1_B: part3_1_B_build
	./part3_1_B $(IP) $(PORT)

# ===== Part 3.2: Sockets — (S1) on A -> (S2+S3) on B =====
part3_2_build: $(COMMON_OBJ) src/part3_2/part3_2_A.cpp src/part3_2/part3_2_B.cpp
	$(CXX) $(CXXFLAGS) src/part3_2/part3_2_A.cpp $(COMMON_OBJ) -o part3_2_A $(LDFLAGS)
	$(CXX) $(CXXFLAGS) src/part3_2/part3_2_B.cpp $(COMMON_OBJ) -o part3_2_B $(LDFLAGS)

part3_2_A_build: part3_2_build
	@echo "Part 3.2 Server built -> ./part3_2_A $(IP) $(PORT)"

part3_2_B_build: part3_2_build
	@echo "Part 3.2 Client built -> ./part3_2_B $(IP) $(PORT)"

run_part3_2_A: part3_2_A_build
	./part3_2_A $(IP) $(PORT)

run_part3_2_B: part3_2_B_build
	./part3_2_B $(IP) $(PORT)

# ===== Utilities =====
help:
	@echo "Targets:"
	@echo "  make part1             # build+run Part 1 (baseline)"
	@echo "  make part2_1           # build+run Part 2.1 (pipes)"
	@echo "  make part2_2           # build+run Part 2.2 (shm+atomics)"
	@echo "  make part2_3           # build+run Part 2.3 (threads+sems)"
	@echo "  make part3_1_A_build   # build server (S1+S2) only"
	@echo "  make part3_1_B_build   # build client (S3) only"
	@echo "  make run_part3_1_A IP=... PORT=...   # run server"
	@echo "  make run_part3_1_B IP=... PORT=...   # run client"
	@echo "  make part3_2_A_build   # build server (S1)"
	@echo "  make part3_2_B_build   # build client (S2+S3)"
	@echo "  make run_part3_2_A IP=... PORT=...   # run server"
	@echo "  make run_part3_2_B IP=... PORT=...   # run client"
	@echo "Defaults: IP=$(IP), PORT=$(PORT)"

clean:
	rm -f $(COMMON_OBJ) part1 part2_1 part2_2 part2_3 part3_1_A part3_1_B part3_2_A part3_2_B
	rm -f output_*.ppm
