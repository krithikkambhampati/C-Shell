# Makefile for C Shell Assignment
# Follows POSIX compliance requirements from specification

CC = gcc
CFLAGS = -std=c99 \
	-D_POSIX_C_SOURCE=200809L \
	-D_XOPEN_SOURCE=700 \
	-Wall -Wextra -Werror \
	-Wno-unused-parameter \
	-fno-asm \
	-Iinclude

SRC_DIR = src
OBJ_DIR = obj
BIN = shell.out

# Find all .c files in src directory
SRC = $(wildcard $(SRC_DIR)/*.c)
OBJ = $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRC))

# Default target - must create shell.out as per specification
all: $(BIN)

# Link object files to create final executable
$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^

# Compile .c files to .o files
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Create object directory if it doesn't exist
$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

# Clean build artifacts
clean:
	rm -rf $(OBJ_DIR) $(BIN)

# Phony targets
.PHONY: all clean
