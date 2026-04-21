CC := gcc
CFLAGS := -O3 -fopenmp -std=c11 -Wall -Wextra -Iinclude
LDFLAGS := -fopenmp

BIN_DIR := bin
OBJ_DIR := build

COMMON_OBJS := \
	$(OBJ_DIR)/timer.o \
	$(OBJ_DIR)/csv.o \
	$(OBJ_DIR)/util.o \
	$(OBJ_DIR)/amdahl.o

TARGETS := \
	$(BIN_DIR)/compute_bound \
	$(BIN_DIR)/memory_bound \
	$(BIN_DIR)/sync_heavy

.PHONY: all clean dirs

all: dirs $(TARGETS)

dirs:
	mkdir -p $(BIN_DIR) $(OBJ_DIR)

$(OBJ_DIR)/timer.o: src/common/timer.c include/timer.h
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/csv.o: src/common/csv.c include/csv.h
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/util.o: src/common/util.c include/util.h
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/amdahl.o: src/amdahl.c include/amdahl.h
	$(CC) $(CFLAGS) -c $< -o $@

$(BIN_DIR)/compute_bound: src/compute_bound.c $(COMMON_OBJS) include/csv.h include/timer.h include/util.h
	$(CC) $(CFLAGS) $< $(COMMON_OBJS) -o $@ $(LDFLAGS)

$(BIN_DIR)/memory_bound: src/memory_bound.c $(COMMON_OBJS) include/csv.h include/timer.h include/util.h
	$(CC) $(CFLAGS) $< $(COMMON_OBJS) -o $@ $(LDFLAGS)

$(BIN_DIR)/sync_heavy: src/sync_heavy.c $(COMMON_OBJS) include/csv.h include/timer.h include/util.h
	$(CC) $(CFLAGS) $< $(COMMON_OBJS) -o $@ $(LDFLAGS)

clean:
	rm -rf $(OBJ_DIR)
	rm -f $(BIN_DIR)/compute_bound $(BIN_DIR)/memory_bound $(BIN_DIR)/sync_heavy
	rmdir $(BIN_DIR) 2>/dev/null || true
