CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -g -Iinclude
LDFLAGS := -lm

BUILD_DIR := build
TARGET := $(BUILD_DIR)/minilang
TEST_LEXER_BIN := $(BUILD_DIR)/test_lexer

CORE_SRCS := \
src/error.c \
src/source.c \
src/token.c \
src/lexer.c

# Add src/main.c, src/ast.c, src/parser.c, src/environment.c, src/interpreter.c
# to ALL_SRCS as other modules are completed.
ALL_SRCS := $(CORE_SRCS)
ALL_OBJS := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(ALL_SRCS))

TEST_LEXER_SRCS := tests/test_lexer.c $(CORE_SRCS)
TEST_LEXER_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(TEST_LEXER_SRCS))

.PHONY: all test-lexer clean

all: $(TARGET)

$(BUILD_DIR)/%.o: %.c
  @mkdir -p $(dir $@)  
  $(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(ALL_OBJS)
  $(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

test-lexer: $(TEST_LEXER_OBJS)
  $(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)
  ./$(TEST_LEXER_BIN)

clean:
  rm -rf $(BUILD_DIR)
