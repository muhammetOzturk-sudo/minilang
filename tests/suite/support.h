#ifndef SUITE_SUPPORT_H
#define SUITE_SUPPORT_H

#include <stdbool.h>
#include <stddef.h>

#include "ast.h"
#include "error.h"
#include "token.h"

#define TEST_INPUT_PATH "build/test_input.ml"
#define TEST_OUTPUT_PATH "build/test_output.txt"

typedef struct {
    char data[4096];
    size_t length;
} Text;

void text_init(Text *text);
void text_append(Text *text, const char *fmt, ...);
void text_append_error(Text *text, const Error *err);

void write_input(const char *content);
void read_output(Text *text);

bool tokenize_text(const char *content, TokenList *tokens, Error *err);
bool parse_text(const char *content, Program *program, Error *err);

void suite_begin(const char *name);
void report_result(const char *id, const char *purpose, const char *expected, const char *actual);
int print_summary(void);

void run_lexer_tests(void);
void run_parser_tests(void);
void run_execution_tests(void);
void run_error_tests(void);

#endif
