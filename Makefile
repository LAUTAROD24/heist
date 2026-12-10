CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude -IC:/msys64/ucrt64/include
LDFLAGS = -LC:/msys64/ucrt64/lib -lraylib -lopengl32 -lgdi32 -lwinmm

# Directorios
SRC_CORE = $(wildcard src/core/*.c)
SRC_UI   = $(wildcard src/ui/*.c)
SRC_MAIN = src/main.c
SRC_TEST = $(wildcard tests/*.c)

BUILD_DIR = build
TARGET    = $(BUILD_DIR)/tactical_heist.exe
TEST_BIN  = $(BUILD_DIR)/run_tests.exe

.PHONY: all clean run test dirs

all: dirs $(TARGET)

dirs:
	@if not exist $(BUILD_DIR) mkdir $(BUILD_DIR)

$(TARGET): $(SRC_CORE) $(SRC_UI) $(SRC_MAIN)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

run: all
	./$(TARGET)

test: dirs $(SRC_CORE) $(SRC_TEST)
	$(CC) $(CFLAGS) $(SRC_CORE) $(SRC_TEST) -o $(TEST_BIN) -lm
	./$(TEST_BIN)

clean:
	@if exist $(BUILD_DIR) rmdir /s /q $(BUILD_DIR)