CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -g -Iinclude
LDFLAGS := -lm

BUILD_DIR := build
TARGET := $(BUILD_DIR)/minilang
TEST_LEXER_BIN := $(BUILD_DIR)/test_lexer
TEST_PARSER_BIN := $(BUILD_DIR)/test_parser

CORE_SRCS := \
	src/error.c \
	src/source.c \
	src/token.c \
	src/lexer.c \
	src/ast.c \
	src/parser.c

ALL_SRCS := $(CORE_SRCS)
ALL_OBJS := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(ALL_SRCS))

TEST_LEXER_SRCS := tests/test_lexer.c $(CORE_SRCS)
TEST_LEXER_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(TEST_LEXER_SRCS))

TEST_PARSER_SRCS := tests/test_parser.c $(CORE_SRCS)
TEST_PARSER_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(TEST_PARSER_SRCS))

.PHONY: all test-lexer test-parser clean

all: $(TARGET)

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(ALL_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

test-lexer: $(TEST_LEXER_OBJS)
	$(CC) $(CFLAGS) $^ -o $(TEST_LEXER_BIN) $(LDFLAGS)
	./$(TEST_LEXER_BIN)

test-parser: $(TEST_PARSER_OBJS)
	$(CC) $(CFLAGS) $^ -o $(TEST_PARSER_BIN) $(LDFLAGS)
	./$(TEST_PARSER_BIN)

clean:
	rm -rf $(BUILD_DIR)
  