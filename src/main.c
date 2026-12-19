#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "error.h"
#include "interpreter.h"
#include "lexer.h"
#include "parser.h"
#include "source.h"
#include "token.h"

typedef enum {
    MODE_RUN = 0,
    MODE_TOKENS,
    MODE_AST,
    MODE_CHECK
} RunMode;

static void print_usage(const char *prog_name) {
    printf("Usage:\n");
    printf("  %s [options] <source.ml>\n\n", prog_name);
    printf("Options:\n");
    printf("  --tokens            Display tokens without executing the program\n");
    printf("  --ast               Display the abstract syntax tree without executing\n");
    printf("  --check             Check lexical and syntactic validity without executing\n");
    printf("  --max-steps <N>     Set maximum execution steps (default: %llu)\n",
           INTERPRETER_DEFAULT_MAX_STEPS);
    printf("  --help, -h          Display this help message\n");
}

static bool parse_positive_ull(const char *str, unsigned long long *out) {
    if (!str || str[0] == '\0' || str[0] == '-') {
        return false;
    }
    errno = 0;
    char *endptr = NULL;
    unsigned long long val = strtoull(str, &endptr, 10);
    if (errno == ERANGE || endptr == str || *endptr != '\0' || val == 0) {
        return false;
    }
    *out = val;
    return true;
}

int main(int argc, char **argv) {
    RunMode mode = MODE_RUN;
    bool mode_set = false;
    unsigned long long max_steps = INTERPRETER_DEFAULT_MAX_STEPS;
    const char *file_path = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--tokens") == 0) {
            if (mode_set) {
                fprintf(stderr, "Error: multiple mode flags specified.\n");
                return 1;
            }
            mode = MODE_TOKENS;
            mode_set = true;
        } else if (strcmp(argv[i], "--ast") == 0) {
            if (mode_set) {
                fprintf(stderr, "Error: multiple mode flags specified.\n");
                return 1;
            }
            mode = MODE_AST;
            mode_set = true;
        } else if (strcmp(argv[i], "--check") == 0) {
            if (mode_set) {
                fprintf(stderr, "Error: multiple mode flags specified.\n");
                return 1;
            }
            mode = MODE_CHECK;
            mode_set = true;
        } else if (strcmp(argv[i], "--max-steps") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --max-steps requires a positive integer argument.\n");
                return 1;
            }
            i++;
            if (!parse_positive_ull(argv[i], &max_steps)) {
                fprintf(stderr, "Error: invalid --max-steps value '%s'.\n", argv[i]);
                return 1;
            }
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "Error: unknown option '%s'. Use --help for usage.\n", argv[i]);
            return 1;
        } else {
            if (file_path != NULL) {
                fprintf(stderr, "Error: multiple source files specified.\n");
                return 1;
            }
            file_path = argv[i];
        }
    }

    if (file_path == NULL) {
        fprintf(stderr, "Error: missing source file.\n");
        print_usage(argv[0]);
        return 1;
    }

    Error err;
    error_init(&err);

    SourceFile src;
    memset(&src, 0, sizeof(src));
    if (!source_load(file_path, &src, &err)) {
        error_print(&err, file_path, NULL);
        source_free(&src);
        return 1;
    }

    TokenList tokens;
    if (!lexer_tokenize(&src, &tokens, &err)) {
        error_print(&err, file_path, src.data);
        source_free(&src);
        return 1;
    }

    if (mode == MODE_TOKENS) {
        token_list_print(&tokens);
        token_list_free(&tokens);
        source_free(&src);
        return 0;
    }

    Program program;
    bool parsed = parse_tokens(&tokens, &program, &err);
    token_list_free(&tokens);

    if (!parsed) {
        error_print(&err, file_path, src.data);
        source_free(&src);
        return 1;
    }

    if (mode == MODE_AST) {
        ast_program_print(&program);
        ast_program_free(&program);
        source_free(&src);
        return 0;
    }

    if (mode == MODE_CHECK) {
        printf("Syntax OK: %s\n", file_path);
        ast_program_free(&program);
        source_free(&src);
        return 0;
    }

    InterpreterConfig cfg;
    interpreter_config_init(&cfg);
    cfg.max_steps = max_steps;

    InterpreterStats stats;
    bool executed = interpreter_execute(&program, &cfg, &stats, &err);
    if (!executed) {
        error_print(&err, file_path, src.data);
        ast_program_free(&program);
        source_free(&src);
        return 1;
    }

    ast_program_free(&program);
    source_free(&src);
    return 0;
}