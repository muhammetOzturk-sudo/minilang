#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ast.h"
#include "error.h"
#include "interpreter.h"
#include "lexer.h"
#include "parser.h"
#include "source.h"
#include "token.h"

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static bool parse_positive_int(const char *s, int *out) {
    if (!s || s[0] == '\0' || s[0] == '-') {
        return false;
    }
    errno = 0;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0' || v <= 0) {
        return false;
    }
    *out = (int)v;
    return true;
}

static bool parse_positive_ull(const char *s, unsigned long long *out) {
    if (!s || s[0] == '\0' || s[0] == '-') {
        return false;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0' || v == 0) {
        return false;
    }
    *out = v;
    return true;
}

static void print_usage(const char *prog) {
    fprintf(stderr,
            "Usage: %s [--batch <K>] [--max-steps <N>] <source.ml>\n"
            "Output CSV fields:\n"
            "  lex_ms,parse_ms,exec_ms,tokens,ast_nodes,steps\n",
            prog);
}

int main(int argc, char **argv) {
    int batch = 1;
    unsigned long long max_steps = 10000000ULL;
    const char *file_path = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--batch") == 0 && i + 1 < argc) {
            if (!parse_positive_int(argv[++i], &batch)) {
                fprintf(stderr, "Error: invalid --batch value.\n");
                return 1;
            }
        } else if (strcmp(argv[i], "--max-steps") == 0 && i + 1 < argc) {
            if (!parse_positive_ull(argv[++i], &max_steps)) {
                fprintf(stderr, "Error: invalid --max-steps value.\n");
                return 1;
            }
        } else if (argv[i][0] == '-') {
            print_usage(argv[0]);
            return 1;
        } else {
            file_path = argv[i];
        }
    }

    if (!file_path) {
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

    double lex_total_ms = 0.0;
    size_t token_count = 0;
    TokenList tokens;
    token_list_init(&tokens);

    for (int b = 0; b < batch; b++) {
        TokenList tmp_tokens;
        double t0 = now_ms();
        bool ok = lexer_tokenize(&src, &tmp_tokens, &err);
        double t1 = now_ms();
        if (!ok) {
            error_print(&err, file_path, src.data);
            source_free(&src);
            return 1;
        }
        lex_total_ms += (t1 - t0);
        if (b == batch - 1) {
            tokens = tmp_tokens;
            token_count = tokens.count;
        } else {
            token_list_free(&tmp_tokens);
        }
    }

    double parse_total_ms = 0.0;
    size_t ast_nodes = 0;
    Program program;
    ast_program_init(&program);

    for (int b = 0; b < batch; b++) {
        Program tmp_prog;
        double t0 = now_ms();
        bool ok = parse_tokens(&tokens, &tmp_prog, &err);
        double t1 = now_ms();
        if (!ok) {
            error_print(&err, file_path, src.data);
            token_list_free(&tokens);
            source_free(&src);
            return 1;
        }
        parse_total_ms += (t1 - t0);
        if (b == batch - 1) {
            program = tmp_prog;
            ast_nodes = ast_program_node_count(&program);
        } else {
            ast_program_free(&tmp_prog);
        }
    }
    token_list_free(&tokens);

    FILE *sink = fopen("/dev/null", "wb");
    if (!sink) {
        sink = tmpfile();
    }
    if (!sink) {
        fprintf(stderr, "Error: failed to open output sink.\n");
        ast_program_free(&program);
        source_free(&src);
        return 1;
    }

    InterpreterConfig cfg;
    interpreter_config_init(&cfg);
    cfg.max_steps = max_steps;
    cfg.output = sink;

    double exec_total_ms = 0.0;
    unsigned long long steps_executed = 0;

    for (int b = 0; b < batch; b++) {
        InterpreterStats stats;
        double t0 = now_ms();
        bool ok = interpreter_execute(&program, &cfg, &stats, &err);
        double t1 = now_ms();
        if (!ok) {
            error_print(&err, file_path, src.data);
            fclose(sink);
            ast_program_free(&program);
            source_free(&src);
            return 1;
        }
        exec_total_ms += (t1 - t0);
        steps_executed = stats.steps_executed;
    }

    fclose(sink);
    ast_program_free(&program);
    source_free(&src);

    printf("%.6f,%.6f,%.6f,%zu,%zu,%llu\n",
           lex_total_ms / (double)batch,
           parse_total_ms / (double)batch,
           exec_total_ms / (double)batch,
           token_count,
           ast_nodes,
           steps_executed);

    return 0;
}