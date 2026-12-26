#include "support.h"

#include <stdio.h>
#include <stdlib.h>

#include "interpreter.h"
#include "source.h"

typedef struct {
    const char *id;
    const char *purpose;
    const char *source;
    const char *expected;
    unsigned long long max_steps;
} RunCase;

static const RunCase execution_cases[] = {
    {"RUN-01", "Arithmetic follows precedence and associativity",
     "print(2 + 3 * 4, (2 + 3) * 4, 20 - 5 - 3);",
     "14 20 12\n", 0},
    {"RUN-02", "Integral results print without trailing zeros",
     "print(7 / 2, 6 / 2, 0.5 + 0.5);",
     "3.5 3 1\n", 0},
    {"RUN-03", "Unary operators",
     "print(-5, +5, !0, !5, --2);",
     "-5 5 1 0 2\n", 0},
    {"RUN-04", "Comparison and equality yield 1 or 0",
     "print(1 < 2, 2 <= 1, 2 > 1, 1 >= 2, 1 == 1, 1 != 1);",
     "1 0 1 0 1 0\n", 0},
    {"RUN-05", "Only the selected if/else branch runs",
     "if (0) { print(\"then\"); } else { print(\"else\"); } if (2) { print(\"then\"); }",
     "else\nthen\n", 0},
    {"RUN-06", "While loop computes a factorial",
     "let n = 5; let f = 1; while (n > 1) { f = f * n; n = n - 1; } print(\"Factorial:\", f);",
     "Factorial: 120\n", 0},
    {"RUN-07", "While loop with a false condition never runs",
     "let z = 0; while (z > 0) { print(\"never\"); } print(\"done\");",
     "done\n", 0},
    {"RUN-08", "Nested loops",
     "let i = 1; let sum = 0; while (i <= 3) { let j = 1; while (j <= 3) { sum = sum + i * j; j = j + 1; } "
     "i = i + 1; } print(sum);",
     "36\n", 0},
    {"RUN-09", "Shadowing initializer reads the outer variable",
     "let x = 10; { let x = x + 10; print(x); } print(x);",
     "20\n10\n", 0},
    {"RUN-10", "Inner block updates the nearest outer variable",
     "let x = 10; { x = x + 5; } print(x);",
     "15\n", 0},
    {"RUN-11", "&& skips its right side when the left side is false",
     "let x = 0; print(x != 0 && 10 / x > 2);",
     "0\n", 0},
    {"RUN-12", "|| skips its right side when the left side is true",
     "let x = 0; print(x == 0 || 10 / x > 2);",
     "1\n", 0},
    {"RUN-13", "Runtime errors in unexecuted code are not reported",
     "if (0) { print(1 / 0); } print(\"ok\");",
     "ok\n", 0},
    {"RUN-14", "Empty program runs successfully",
     "",
     "", 0},
};

static const RunCase error_cases[] = {
    {"ERR-01", "Division by zero",
     "print(1);\nlet a = 10 / 0;",
     "1\nRuntime error at 2:12: division by zero.", 0},
    {"ERR-02", "Reading an undeclared variable",
     "print(ghost);",
     "Runtime error at 1:7: undeclared variable 'ghost'.", 0},
    {"ERR-03", "Block variable is unavailable after the block",
     "{ let inner = 42; }\nprint(inner);",
     "Runtime error at 2:7: undeclared variable 'inner'.", 0},
    {"ERR-04", "Assigning to an undeclared variable",
     "ghost = 5;",
     "Runtime error at 1:1: assignment to undeclared variable 'ghost'.", 0},
    {"ERR-05", "Duplicate declaration in the same scope",
     "let a = 1;\nlet a = 2;",
     "Runtime error at 2:1: variable 'a' is already declared in this scope.", 0},
    {"ERR-06", "Non-finite result",
     "let x = 10;\nwhile (1) { x = x * x; }",
     "Runtime error at 2:19: numeric operation produced a non-finite result.", 0},
    {"ERR-07", "Syntax error prevents all earlier output",
     "print(\"hidden\");\nlet x = 5",
     "Syntax error at 2:10: expected ';' after variable declaration.", 0},
    {"ERR-08", "Lexical error prevents all earlier output",
     "print(\"hidden\");\nlet x = #;",
     "Lexical error at 2:9: Unexpected character '#' (0x23)", 0},
    {"ERR-09", "Step limit stops an infinite loop with an empty body",
     "while (1) {}",
     "Resource-limit error at 1:11: execution step limit (500) exceeded. steps=501", 500},
    {"ERR-10", "Step limit stops an infinite loop with a body",
     "let i = 0;\nwhile (1) {\n  i = i + 1;\n}",
     "Resource-limit error at 3:3: execution step limit (100) exceeded. steps=101", 100},
    {"ERR-11", "Program that needs exactly the step limit completes",
     "let a = 1; print(a); print(a);",
     "1\n1\nsteps=3", 3},
    {"ERR-12", "Program that needs one step more than the limit stops",
     "let a = 1; print(a); print(a);",
     "1\nResource-limit error at 1:22: execution step limit (2) exceeded. steps=3", 2},
};

static void execute_text(const char *source, unsigned long long max_steps, Text *out) {
    Program program;
    Error err;
    if (!parse_text(source, &program, &err)) {
        text_append_error(out, &err);
        return;
    }

    InterpreterConfig config;
    InterpreterStats stats;
    interpreter_config_init(&config);
    config.max_steps = max_steps;
    config.output = fopen(TEST_OUTPUT_PATH, "wb");
    if (!config.output) {
        fprintf(stderr, "Cannot write %s.\n", TEST_OUTPUT_PATH);
        exit(EXIT_FAILURE);
    }

    bool ok = interpreter_execute(&program, &config, &stats, &err);
    fclose(config.output);
    ast_program_free(&program);

    read_output(out);
    if (!ok) {
        text_append_error(out, &err);
    }
    if (max_steps > 0) {
        text_append(out, "%ssteps=%llu", ok ? "" : " ", stats.steps_executed);
    }
}

static void run_cases(const RunCase *cases, size_t count) {
    for (size_t i = 0; i < count; i++) {
        Text actual;
        text_init(&actual);
        execute_text(cases[i].source, cases[i].max_steps, &actual);
        report_result(cases[i].id, cases[i].purpose, cases[i].expected, actual.data);
    }
}

static void test_missing_file(void) {
    SourceFile src;
    Error err;
    Text actual;
    text_init(&actual);
    error_init(&err);
    if (source_load("build/missing.ml", &src, &err)) {
        text_append(&actual, "loaded");
        source_free(&src);
    } else {
        text_append(&actual, "%s", error_category_name(err.category));
    }
    report_result("ERR-13", "Missing source file", "File error", actual.data);
}

static void test_exit_status(void) {
    Text actual;
    text_init(&actual);
    write_input("print(1);");
    int success = system("./build/minilang " TEST_INPUT_PATH " > " TEST_OUTPUT_PATH);
    write_input("print(1 / 0);");
    int failure = system("./build/minilang " TEST_INPUT_PATH " > " TEST_OUTPUT_PATH " 2>&1");
    remove(TEST_INPUT_PATH);
    remove(TEST_OUTPUT_PATH);
    text_append(&actual, "success=%s failure=%s",
                success == 0 ? "zero" : "nonzero", failure == 0 ? "zero" : "nonzero");
    report_result("ERR-14", "Exit status is zero on success and nonzero on error",
                  "success=zero failure=nonzero", actual.data);
}

void run_execution_tests(void) {
    suite_begin("Correct execution");
    run_cases(execution_cases, sizeof(execution_cases) / sizeof(execution_cases[0]));
}

void run_error_tests(void) {
    suite_begin("Errors and limits");
    run_cases(error_cases, sizeof(error_cases) / sizeof(error_cases[0]));
    test_missing_file();
    test_exit_status();
}
