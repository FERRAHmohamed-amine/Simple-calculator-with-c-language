# Scientific Calculator - build rules
#
# Usage:
#   make          Build bin/calc
#   make test     Build and run the smoke test suite
#   make clean    Remove build/ and bin/

CC       = gcc
CFLAGS   ?= -std=c11 -Wall -Wextra -Werror -O2
CPPFLAGS ?= -Isrc
LDFLAGS  ?=
LDLIBS   ?= -lm

TARGET   := bin/calc
BUILD    := build
SOURCES  := src/main.c src/lexer.c src/parser.c src/math_ops.c src/memory.c
OBJECTS  := $(SOURCES:src/%.c=$(BUILD)/%.o)
DEPS     := $(OBJECTS:.o=.d)

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJECTS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(OBJECTS) -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/%.o: src/%.c
	@mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

test: $(TARGET)
	./tests/run_tests.sh

clean:
	rm -rf $(BUILD) bin

-include $(DEPS)
