#include "support.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lexer.h"
#include "parser.h"
#include "source.h"

#define MAX_SUITES 8

typedef struct {
    const char *name;
    int passed;
    int failed;
} Suite;

static Suite suites[MAX_SUITES];
static int suite_count = 0;

void text_init(Text *text) {
    text->data[0] = '\0';
    text->length = 0;
}

void text_append(Text *text, const char *fmt, ...) {
    size_t space = sizeof(text->data) - text->length;
    va_list args;
    va_start(args, fmt);
    int written = vsnprintf(text->data + text->length, space, fmt, args);
    va_end(args);
    if (written < 0 || (size_t)written >= space) {
        fprintf(stderr, "Test output exceeds the %zu byte buffer.\n", sizeof(text->data));
        exit(EXIT_FAILURE);
    }
    text->length += (size_t)written;
}

void text_append_error(Text *text, const Error *err) {
    text_append(text, "%s", error_category_name(err->category));
    if (err->line > 0) {
        text_append(text, " at %d:%d", err->line, err->column);
    }
    text_append(text, ": %s", err->message);
}

void write_input(const char *content) {
    FILE *fp = fopen(TEST_INPUT_PATH, "wb");
    size_t length = strlen(content);
    if (!fp || fwrite(content, 1u, length, fp) != length) {
        fprintf(stderr, "Cannot write %s. Run the tests from the repository root.\n", TEST_INPUT_PATH);
        exit(EXIT_FAILURE);
    }
    fclose(fp);
}

void read_output(Text *text) {
    char buffer[sizeof(text->data)];
    FILE *fp = fopen(TEST_OUTPUT_PATH, "rb");
    if (!fp) {
        fprintf(stderr, "Cannot read %s.\n", TEST_OUTPUT_PATH);
        exit(EXIT_FAILURE);
    }
    size_t length = fread(buffer, 1u, sizeof(buffer) - 1u, fp);
    buffer[length] = '\0';
    fclose(fp);
    remove(TEST_OUTPUT_PATH);
    text_append(text, "%s", buffer);
}

bool tokenize_text(const char *content, TokenList *tokens, Error *err) {
    SourceFile src;
    error_init(err);
    write_input(content);
    bool ok = source_load(TEST_INPUT_PATH, &src, err);
    remove(TEST_INPUT_PATH);
    if (!ok) {
        return false;
    }
    ok = lexer_tokenize(&src, tokens, err);
    source_free(&src);
    return ok;
}

bool parse_text(const char *content, Program *program, Error *err) {
    TokenList tokens;
    ast_program_init(program);
    if (!tokenize_text(content, &tokens, err)) {
        return false;
    }
    bool ok = parse_tokens(&tokens, program, err);
    token_list_free(&tokens);
    return ok;
}

static void print_field(const char *label, const char *value) {
    printf("       %-9s ", label);
    if (value[0] == '\0') {
        printf("(empty)");
    }
    for (const char *p = value; *p != '\0'; p++) {
        switch (*p) {
            case '\n': printf("\\n"); break;
            case '\t': printf("\\t"); break;
            case '\\': printf("\\\\"); break;
            default: putchar(*p); break;
        }
    }
    putchar('\n');
}

void suite_begin(const char *name) {
    if (suite_count >= MAX_SUITES) {
        fprintf(stderr, "Too many test suites.\n");
        exit(EXIT_FAILURE);
    }
    suites[suite_count].name = name;
    suites[suite_count].passed = 0;
    suites[suite_count].failed = 0;
    suite_count++;
    printf("\n== %s ==\n", name);
}

void report_result(const char *id, const char *purpose, const char *expected, const char *actual) {
    Suite *suite = &suites[suite_count - 1];
    bool passed = strcmp(expected, actual) == 0;
    if (passed) {
        suite->passed++;
    } else {
        suite->failed++;
    }
    printf("[%s] %s  %s\n", passed ? "PASS" : "FAIL", id, purpose);
    print_field("Expected:", expected);
    print_field("Actual:", actual);
}

int print_summary(void) {
    int passed = 0;
    int failed = 0;
    printf("\n== Summary ==\n");
    printf("%-24s %6s %6s %6s\n", "Suite", "Tests", "Pass", "Fail");
    for (int i = 0; i < suite_count; i++) {
        printf("%-24s %6d %6d %6d\n", suites[i].name,
               suites[i].passed + suites[i].failed, suites[i].passed, suites[i].failed);
        passed += suites[i].passed;
        failed += suites[i].failed;
    }
    printf("%-24s %6d %6d %6d\n", "Total", passed + failed, passed, failed);
    printf("\nResult: %s\n", failed == 0 ? "PASS" : "FAIL");
    return failed;
}
