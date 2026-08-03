# Compiler and Flags
CC      := gcc
CFLAGS  := -Wall -Wextra -std=c11 -Wpedantic -Wconversion -Wshadow -g -pthread

# Target Binaries
TARGETS := server

# Default Target (builds all binaries)
all: $(TARGETS)

server: server.c
	$(CC) $(CFLAGS) $< -o $@

client: client.c
	$(CC) $(CFLAGS) $< -o $@

# Clean target to remove compiled binaries
clean:
	rm -f $(TARGETS)

.PHONY: all clean
