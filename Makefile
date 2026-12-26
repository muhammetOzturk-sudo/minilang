CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -g -Iinclude
LDFLAGS := -lm

BUILD_DIR := build
TARGET := $(BUILD_DIR)/minilang
TEST_LEXER_BIN := $(BUILD_DIR)/test_lexer
TEST_PARSER_BIN := $(BUILD_DIR)/test_parser
TEST_INTERPRETER_BIN := $(BUILD_DIR)/test_interpreter

CORE_SRCS := \
	src/error.c \
	src/source.c \
	src/token.c \
	src/lexer.c \
	src/ast.c \
	src/parser.c \
	src/environment.c \
	src/interpreter.c

ALL_SRCS := src/main.c $(CORE_SRCS)
ALL_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(ALL_SRCS))

TEST_LEXER_SRCS := tests/test_lexer.c $(CORE_SRCS)
TEST_LEXER_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(TEST_LEXER_SRCS))

TEST_PARSER_SRCS := tests/test_parser.c $(CORE_SRCS)
TEST_PARSER_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(TEST_PARSER_SRCS))

TEST_INTERPRETER_SRCS := tests/test_interpreter.c $(CORE_SRCS)
TEST_INTERPRETER_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(TEST_INTERPRETER_SRCS))

TEST_SUITE_BIN := $(BUILD_DIR)/test_suite
TEST_SUITE_SRCS := $(wildcard tests/suite/*.c) $(CORE_SRCS)
TEST_SUITE_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(TEST_SUITE_SRCS))

BENCHMARK_BIN := $(BUILD_DIR)/benchmark
BENCHMARK_SRCS := experiments/benchmark.c $(CORE_SRCS)
BENCHMARK_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(BENCHMARK_SRCS))

.PHONY: all test-lexer test-parser test-interpreter test-all test benchmark clean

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

test-interpreter: $(TEST_INTERPRETER_OBJS)
	$(CC) $(CFLAGS) $^ -o $(TEST_INTERPRETER_BIN) $(LDFLAGS)
	./$(TEST_INTERPRETER_BIN)

test-all: test-lexer test-parser test-interpreter

test: $(TARGET) $(TEST_SUITE_OBJS)
	$(CC) $(CFLAGS) $(TEST_SUITE_OBJS) -o $(TEST_SUITE_BIN) $(LDFLAGS)
	./$(TEST_SUITE_BIN)

benchmark: $(BENCHMARK_OBJS)
	$(CC) $(CFLAGS) $^ -o $(BENCHMARK_BIN) $(LDFLAGS)

clean:
	rm -rf $(BUILD_DIR)