# Makefile
# Builds libstrutils.a (task 10) then links the main binary.

CC       = gcc
CFLAGS   = -Wall -Iinclude -Ilib -Werror
# CFLAGS   = -Wall -Iinclude -Ilib

SRC      = $(wildcard src/*.c)
OBJ      = $(SRC:.c=.o)

LIB_SRC  = lib/strutils.c
LIB_OBJ  = lib/strutils.o
LIB      = lib/libstrutils.a

all: $(LIB) link
	@echo "Build complete"

# ── Static library (task 10) ──────────────────────────────────
$(LIB): $(LIB_OBJ)
	@echo "Archiving $@..."
	ar rcs $@ $^

$(LIB_OBJ): $(LIB_SRC)
	@echo "Compiling library $<..."
	$(CC) $(CFLAGS) -c $< -o $@

# ── Main binary ───────────────────────────────────────────────
link: $(OBJ)
	@echo "Linking..."
	$(CC) $(CFLAGS) -o main $(OBJ) -Llib -lstrutils

$(OBJ): %.o: %.c
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) -c $< -o $@

# ── Cleanup ───────────────────────────────────────────────────
clean:
	rm -f src/*.o lib/*.o $(LIB) main
	@echo "Cleaned"
