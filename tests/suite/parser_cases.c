#include "support.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "parser.h"

typedef enum {
    SHOW_TREE,
    SHOW_POSITIONS,
    SHOW_NODE_COUNT
} View;

typedef struct {
    const char *id;
    const char *purpose;
    View view;
    const char *source;
    const char *expected;
} ParserCase;

static const ParserCase cases[] = {
    {"AST-01", "Multiplication binds tighter than addition", SHOW_TREE,
     "let a = 2 + 3 * 4;",
     "(let a (+ 2 (* 3 4)))"},
    {"AST-02", "Subtraction and division are left-associative", SHOW_TREE,
     "let a = 20 - 5 - 3; let b = 8 / 4 / 2;",
     "(let a (- (- 20 5) 3)) (let b (/ (/ 8 4) 2))"},
    {"AST-03", "Parentheses override precedence", SHOW_TREE,
     "let a = (2 + 3) * 4;",
     "(let a (* (+ 2 3) 4))"},
    {"AST-04", "Unary operators are right-associative and bind tighter than binary ones", SHOW_TREE,
     "let a = !-+1 * -b;",
     "(let a (* (! (- (+ 1))) (- b)))"},
    {"AST-05", "All precedence levels nest in the specified order", SHOW_TREE,
     "let a = 1 || 0 && 1 == 1 < 2 + 3 * -4;",
     "(let a (|| 1 (&& 0 (== 1 (< 1 (+ 2 (* 3 (- 4))))))))"},
    {"AST-06", "Comparison, equality and logical operators are left-associative", SHOW_TREE,
     "let a = 1 <= 2 > 3; let b = 1 == 2 != 3; let c = 1 || 0 || 1; let d = 1 && 0 && 1;",
     "(let a (> (<= 1 2) 3)) (let b (!= (== 1 2) 3)) (let c (|| (|| 1 0) 1)) (let d (&& (&& 1 0) 1))"},
    {"AST-07", "Assignment and print with mixed items", SHOW_TREE,
     "x = x + 1; print(\"x:\", x, x * 2);",
     "(assign x (+ x 1)) (print \"x:\" x (* x 2))"},
    {"AST-08", "Nested if/else, while and block statements", SHOW_TREE,
     "if (n >= 5) { while (n > 0) { n = n - 1; } } else { { print(n); } }",
     "(if (>= n 5) (block (while (> n 0) (block (assign n (- n 1))))) (block (block (print n))))"},
    {"AST-09", "Nodes keep the line and column of their token", SHOW_POSITIONS,
     "let a = 1 +\n  b;\nprint(-a);",
     "(let a (+ 1@1:9 b@2:3)@1:11)@1:1 (print (- a@3:8)@3:7)@3:1"},
    {"AST-10", "Empty program contains only the root node", SHOW_NODE_COUNT,
     "",
     "statements=0 nodes=1"},
    {"AST-11", "Node count covers statements and expressions", SHOW_NODE_COUNT,
     "let a = 2 + 3; if (a) { print(\"yes\", a); }",
     "statements=2 nodes=11"},
    {"AST-12", "Missing initializer is a syntax error", SHOW_TREE,
     "let x;",
     "Syntax error at 1:6: expected '=' after variable name in declaration."},
    {"AST-13", "Missing semicolon is reported at the next token", SHOW_TREE,
     "print(1);\nlet x = 10\nlet y = 20;",
     "Syntax error at 3:1: expected ';' after variable declaration."},
    {"AST-14", "Unclosed block is a syntax error", SHOW_TREE,
     "if (1) { let a = 1;",
     "Syntax error at 1:20: expected '}' after block."},
    {"AST-15", "Missing operand is a syntax error", SHOW_TREE,
     "let a = 1 + ;",
     "Syntax error at 1:13: expected expression, found ';'."},
};

static const char *unary_symbol(UnaryOp op) {
    static const char *const symbols[] = {"-", "+", "!"};
    return symbols[op];
}

static const char *binary_symbol(BinaryOp op) {
    static const char *const symbols[] = {"+", "-", "*", "/", "<", "<=", ">", ">=", "==", "!=", "&&", "||"};
    return symbols[op];
}

static void describe_position(int line, int column, bool positions, Text *out) {
    if (positions) {
        text_append(out, "@%d:%d", line, column);
    }
}

static void describe_expr(const Expr *expr, bool positions, Text *out) {
    switch (expr->type) {
        case EXPR_NUMBER:
            text_append(out, "%.15g", expr->as.number);
            break;
        case EXPR_VARIABLE:
            text_append(out, "%s", expr->as.var_name);
            break;
        case EXPR_UNARY:
            text_append(out, "(%s ", unary_symbol(expr->as.unary.op));
            describe_expr(expr->as.unary.operand, positions, out);
            text_append(out, ")");
            break;
        case EXPR_BINARY:
            text_append(out, "(%s ", binary_symbol(expr->as.binary.op));
            describe_expr(expr->as.binary.left, positions, out);
            text_append(out, " ");
            describe_expr(expr->as.binary.right, positions, out);
            text_append(out, ")");
            break;
    }
    describe_position(expr->line, expr->column, positions, out);
}

static void describe_stmt(const Stmt *stmt, bool positions, Text *out) {
    switch (stmt->type) {
        case STMT_LET:
            text_append(out, "(let %s ", stmt->as.let_stmt.name);
            describe_expr(stmt->as.let_stmt.initializer, positions, out);
            break;
        case STMT_ASSIGN:
            text_append(out, "(assign %s ", stmt->as.assign_stmt.name);
            describe_expr(stmt->as.assign_stmt.value, positions, out);
            break;
        case STMT_PRINT:
            text_append(out, "(print");
            for (size_t i = 0; i < stmt->as.print_stmt.item_count; i++) {
                const PrintItem *item = &stmt->as.print_stmt.items[i];
                text_append(out, " ");
                if (item->type == PRINT_STRING) {
                    text_append(out, "\"%s\"", item->as.string_value);
                } else {
                    describe_expr(item->as.expr, positions, out);
                }
            }
            break;
        case STMT_IF:
            text_append(out, "(if ");
            describe_expr(stmt->as.if_stmt.condition, positions, out);
            text_append(out, " ");
            describe_stmt(stmt->as.if_stmt.then_branch, positions, out);
            if (stmt->as.if_stmt.else_branch) {
                text_append(out, " ");
                describe_stmt(stmt->as.if_stmt.else_branch, positions, out);
            }
            break;
        case STMT_WHILE:
            text_append(out, "(while ");
            describe_expr(stmt->as.while_stmt.condition, positions, out);
            text_append(out, " ");
            describe_stmt(stmt->as.while_stmt.body, positions, out);
            break;
        case STMT_BLOCK:
            text_append(out, "(block");
            for (size_t i = 0; i < stmt->as.block_stmt.count; i++) {
                text_append(out, " ");
                describe_stmt(stmt->as.block_stmt.statements[i], positions, out);
            }
            break;
    }
    text_append(out, ")");
    describe_position(stmt->line, stmt->column, positions, out);
}

static void describe_program(const Program *program, View view, Text *out) {
    if (view == SHOW_NODE_COUNT) {
        text_append(out, "statements=%zu nodes=%zu", program->count, ast_program_node_count(program));
        return;
    }
    for (size_t i = 0; i < program->count; i++) {
        text_append(out, "%s", i > 0 ? " " : "");
        describe_stmt(program->statements[i], view == SHOW_POSITIONS, out);
    }
}

static void describe_failure(const Program *program, const Error *err, Text *out) {
    text_append_error(out, err);
    if (program->count != 0 || program->statements != NULL) {
        text_append(out, " [partial AST not released]");
    }
}

static void test_ast_mode_output(void) {
    static const char expected[] =
        "Program\n"
        "  LetStmt(a)\n"
        "    BinaryExpr(+)\n"
        "      NumberLiteral(2)\n"
        "      BinaryExpr(*)\n"
        "        NumberLiteral(3)\n"
        "        NumberLiteral(4)\n"
        "  WhileStmt\n"
        "    Condition\n"
        "      Variable(a)\n"
        "    Body\n"
        "      BlockStmt\n"
        "        PrintStmt\n"
        "          StringLiteral(\"a\\n\\\"b\\\"\")\n";
    Text actual;
    text_init(&actual);
    write_input("let a = 2 + 3 * 4; while (a) { print(\"a\\n\\\"b\\\"\"); }");
    if (system("./build/minilang --ast " TEST_INPUT_PATH " > " TEST_OUTPUT_PATH) != 0) {
        text_append(&actual, "minilang --ast failed\n");
    }
    remove(TEST_INPUT_PATH);
    read_output(&actual);
    report_result("AST-16", "The --ast mode prints an indented tree without executing", expected, actual.data);
}

static void test_nesting(const char *id, const char *purpose, int depth, const char *expected) {
    char source[2 * (PARSER_MAX_NESTING_DEPTH + 1) + 1];
    memset(source, '{', (size_t)depth);
    memset(source + depth, '}', (size_t)depth);
    source[2 * depth] = '\0';

    Program program;
    Error err;
    Text actual;
    text_init(&actual);
    if (parse_text(source, &program, &err)) {
        text_append(&actual, "accepted");
        ast_program_free(&program);
    } else {
        describe_failure(&program, &err, &actual);
    }
    report_result(id, purpose, expected, actual.data);
}

void run_parser_tests(void) {
    suite_begin("Parser and AST");
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Program program;
        Error err;
        Text actual;
        text_init(&actual);
        if (parse_text(cases[i].source, &program, &err)) {
            describe_program(&program, cases[i].view, &actual);
            ast_program_free(&program);
        } else {
            describe_failure(&program, &err, &actual);
        }
        report_result(cases[i].id, cases[i].purpose, cases[i].expected, actual.data);
    }
    test_ast_mode_output();
    test_nesting("AST-17", "Nesting at the depth limit is accepted",
                 PARSER_MAX_NESTING_DEPTH, "accepted");
    test_nesting("AST-18", "Nesting beyond the depth limit is rejected",
                 PARSER_MAX_NESTING_DEPTH + 1,
                 "Resource-limit error at 1:129: maximum nesting depth (128) exceeded.");
}
