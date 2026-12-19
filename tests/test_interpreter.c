#include <assert.h>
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

#define OUTPUT_BUF_SIZE 4096

static bool run_program_text(const char *path,
                             const char *code,
                             unsigned long long max_steps,
                             char *out_buf,
                             size_t out_buf_size,
                             InterpreterStats *stats,
                             Error *err) {
    if (out_buf && out_buf_size > 0) {
        out_buf[0] = '\0';
    }

    FILE *fp = fopen(path, "wb");
    assert(fp != NULL);
    size_t len = strlen(code);
    if (len > 0) {
        assert(fwrite(code, 1u, len, fp) == len);
    }
    fclose(fp);

    SourceFile src;
    memset(&src, 0, sizeof(src));
    error_init(err);

    bool ok = source_load(path, &src, err);
    remove(path);
    if (!ok) {
        source_free(&src);
        return false;
    }

    TokenList tokens;
    ok = lexer_tokenize(&src, &tokens, err);
    source_free(&src);
    if (!ok) {
        return false;
    }

    Program prog;
    ok = parse_tokens(&tokens, &prog, err);
    token_list_free(&tokens);
    if (!ok) {
        return false;
    }

    FILE *out_stream = tmpfile();
    assert(out_stream != NULL);

    InterpreterConfig cfg;
    interpreter_config_init(&cfg);
    cfg.max_steps = max_steps;
    cfg.output = out_stream;

    ok = interpreter_execute(&prog, &cfg, stats, err);
    ast_program_free(&prog);

    if (out_buf && out_buf_size > 0) {
        rewind(out_stream);
        size_t n = fread(out_buf, 1u, out_buf_size - 1u, out_stream);
        out_buf[n] = '\0';
    }

    fclose(out_stream);
    return ok;
}

static void test_arithmetic_precedence_and_unary(void) {
    const char *code =
        "print(2 + 3 * 4);\n"
        "print((2 + 3) * 4);\n"
        "print(20 - 5 - 3);\n"
        "print(7 / 2);\n"
        "print(-5, +5, !0, !5);\n";

    char out[OUTPUT_BUF_SIZE];
    Error err;
    assert(run_program_text("tests/_tmp_r1.ml", code, 0, out, sizeof(out), NULL, &err));
    assert(strcmp(out, "14\n20\n12\n3.5\n-5 5 1 0\n") == 0);
}

static void test_conditionals_and_loops(void) {
    const char *code =
        "let n = 5;\n"
        "let fact = 1;\n"
        "while (n > 1) {\n"
        "    fact = fact * n;\n"
        "    n = n - 1;\n"
        "}\n"
        "print(\"Factorial:\", fact);\n"
        "let z = 0;\n"
        "while (z > 0) {\n"
        "    print(\"Never\");\n"
        "}\n"
        "if (fact == 120) {\n"
        "    print(\"OK\");\n"
        "} else {\n"
        "    print(\"FAIL\");\n"
        "}\n";

    char out[OUTPUT_BUF_SIZE];
    Error err;
    assert(run_program_text("tests/_tmp_r2.ml", code, 0, out, sizeof(out), NULL, &err));
    assert(strcmp(out, "Factorial: 120\nOK\n") == 0);
}

static void test_nested_loops(void) {
    const char *code =
        "let i = 1;\n"
        "let sum = 0;\n"
        "while (i <= 3) {\n"
        "    let j = 1;\n"
        "    while (j <= 3) {\n"
        "        sum = sum + i * j;\n"
        "        j = j + 1;\n"
        "    }\n"
        "    i = i + 1;\n"
        "}\n"
        "print(sum);\n";

    char out[OUTPUT_BUF_SIZE];
    Error err;
    assert(run_program_text("tests/_tmp_r3.ml", code, 0, out, sizeof(out), NULL, &err));
    assert(strcmp(out, "36\n") == 0);
}

static void test_scoping_shadowing_and_outer_assign(void) {
    const char *code =
        "let x = 10;\n"
        "{\n"
        "    let x = x + 10;\n"
        "    print(x);\n"
        "}\n"
        "print(x);\n"
        "{\n"
        "    x = x + 5;\n"
        "}\n"
        "print(x);\n";

    char out[OUTPUT_BUF_SIZE];
    Error err;
    assert(run_program_text("tests/_tmp_r4.ml", code, 0, out, sizeof(out), NULL, &err));
    assert(strcmp(out, "20\n10\n15\n") == 0);
}

static void test_short_circuit_and_or(void) {
    const char *code =
        "let x = 0;\n"
        "if (x != 0 && 10 / x > 2) {\n"
        "    print(\"Bad\");\n"
        "} else {\n"
        "    print(\"AND avoided\");\n"
        "}\n"
        "if (x == 0 || 10 / x > 2) {\n"
        "    print(\"OR avoided\");\n"
        "}\n";

    char out[OUTPUT_BUF_SIZE];
    Error err;
    assert(run_program_text("tests/_tmp_r5.ml", code, 0, out, sizeof(out), NULL, &err));
    assert(strcmp(out, "AND avoided\nOR avoided\n") == 0);
}

static void test_block_variable_unavailable_after_exit(void) {
    const char *code =
        "{\n"
        "    let inner = 42;\n"
        "}\n"
        "print(inner);\n";

    char out[OUTPUT_BUF_SIZE];
    Error err;
    assert(!run_program_text("tests/_tmp_r6.ml", code, 0, out, sizeof(out), NULL, &err));
    assert(err.category == ERR_RUNTIME);
}

static void test_duplicate_declaration_and_undeclared_assign(void) {
    char out[OUTPUT_BUF_SIZE];
    Error err;

    assert(!run_program_text("tests/_tmp_r7.ml", "let a = 1;\nlet a = 2;\n", 0, out, sizeof(out), NULL, &err));
    assert(err.category == ERR_RUNTIME);

    assert(!run_program_text("tests/_tmp_r8.ml", "ghost = 5;\n", 0, out, sizeof(out), NULL, &err));
    assert(err.category == ERR_RUNTIME);
}

static void test_division_by_zero(void) {
    char out[OUTPUT_BUF_SIZE];
    Error err;

    assert(!run_program_text("tests/_tmp_r9.ml", "let a = 10 / 0;\n", 0, out, sizeof(out), NULL, &err));
    assert(err.category == ERR_RUNTIME);
}

static void test_infinite_loop_protection(void) {
    char out[OUTPUT_BUF_SIZE];
    InterpreterStats stats;
    Error err;

    assert(!run_program_text("tests/_tmp_r10.ml", "while (1) {}\n", 500, out, sizeof(out), &stats, &err));
    assert(err.category == ERR_RESOURCE_LIMIT);
    assert(stats.steps_executed > 500);
}

static void test_syntax_error_prevents_earlier_print(void) {
    const char *code =
        "print(\"Must not appear\");\n"
        "let x = 5\n";

    char out[OUTPUT_BUF_SIZE];
    Error err;
    assert(!run_program_text("tests/_tmp_r11.ml", code, 0, out, sizeof(out), NULL, &err));
    assert(err.category == ERR_SYNTAX);
    assert(out[0] == '\0');
}

static void test_empty_program_execution(void) {
    char out[OUTPUT_BUF_SIZE];
    Error err;
    assert(run_program_text("tests/_tmp_r12.ml", "", 0, out, sizeof(out), NULL, &err));
    assert(out[0] == '\0');
}

int main(void) {
    test_arithmetic_precedence_and_unary();
    test_conditionals_and_loops();
    test_nested_loops();
    test_scoping_shadowing_and_outer_assign();
    test_short_circuit_and_or();
    test_block_variable_unavailable_after_exit();
    test_duplicate_declaration_and_undeclared_assign();
    test_division_by_zero();
    test_infinite_loop_protection();
    test_syntax_error_prevents_earlier_print();
    test_empty_program_execution();

    printf("All 11 interpreter & runtime tests passed.\n");
    return 0;
}