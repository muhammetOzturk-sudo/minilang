#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "error.h"
#include "lexer.h"
#include "parser.h"
#include "source.h"
#include "token.h"

static bool parse_source_text(const char *path, const char *content, Program *program, Error *err) {
    FILE *fp = fopen(path, "wb");
    assert(fp != NULL);

    size_t len = strlen(content);
    if (len > 0) {
        size_t written = fwrite(content, 1u, len, fp);
        assert(written == len);
    }
    fclose(fp);

    SourceFile src;
    memset(&src, 0, sizeof(src));
    error_init(err);

    bool read_ok = source_load(path, &src, err);
    remove(path);
    if (!read_ok) {
        source_free(&src);
        return false;
    }

    TokenList tokens;
    bool lex_ok = lexer_tokenize(&src, &tokens, err);
    source_free(&src);
    if (!lex_ok) {
        return false;
    }

    bool parse_ok = parse_tokens(&tokens, program, err);
    token_list_free(&tokens);
    return parse_ok;
}

static void test_operator_precedence_and_associativity(void) {
    const char *code =
        "let a = 2 + 3 * 4;\n"
        "let b = 20 - 5 - 3;\n";

    Program prog;
    Error err;
    assert(parse_source_text("tests/_tmp_prec.ml", code, &prog, &err));
    assert(prog.count == 2);

    Stmt *s0 = prog.statements[0];
    assert(s0->type == STMT_LET);
    assert(strcmp(s0->as.let_stmt.name, "a") == 0);
    Expr *e0 = s0->as.let_stmt.initializer;
    assert(e0->type == EXPR_BINARY && e0->as.binary.op == BIN_ADD);
    assert(e0->as.binary.left->type == EXPR_NUMBER && fabs(e0->as.binary.left->as.number - 2.0) < 1e-9);
    assert(e0->as.binary.right->type == EXPR_BINARY && e0->as.binary.right->as.binary.op == BIN_MUL);

    Stmt *s1 = prog.statements[1];
    Expr *e1 = s1->as.let_stmt.initializer;
    assert(e1->type == EXPR_BINARY && e1->as.binary.op == BIN_SUB);
    assert(e1->as.binary.left->type == EXPR_BINARY && e1->as.binary.left->as.binary.op == BIN_SUB);
    assert(fabs(e1->as.binary.right->as.number - 3.0) < 1e-9);

    ast_program_free(&prog);
}

static void test_parentheses_and_unary_operators(void) {
    const char *code = "let res = -(2 + 3) * +4 + !0;\n";

    Program prog;
    Error err;
    assert(parse_source_text("tests/_tmp_unary.ml", code, &prog, &err));
    assert(prog.count == 1);

    Expr *root = prog.statements[0]->as.let_stmt.initializer;
    assert(root->type == EXPR_BINARY && root->as.binary.op == BIN_ADD);
    assert(root->as.binary.right->type == EXPR_UNARY && root->as.binary.right->as.unary.op == UNARY_NOT);

    Expr *mul = root->as.binary.left;
    assert(mul->type == EXPR_BINARY && mul->as.binary.op == BIN_MUL);
    assert(mul->as.binary.left->type == EXPR_UNARY && mul->as.binary.left->as.unary.op == UNARY_NEG);
    assert(mul->as.binary.right->type == EXPR_UNARY && mul->as.binary.right->as.unary.op == UNARY_POS);

    ast_program_free(&prog);
}

static void test_control_flow_blocks_and_print(void) {
    const char *code =
        "let n = 5;\n"
        "if (n >= 5 && n != 0) {\n"
        "    while (n > 0) {\n"
        "        n = n - 1;\n"
        "    }\n"
        "} else {\n"
        "    print(\"Zero\", n);\n"
        "}\n";

    Program prog;
    Error err;
    assert(parse_source_text("tests/_tmp_ctrl.ml", code, &prog, &err));
    assert(prog.count == 2);
    assert(prog.statements[1]->type == STMT_IF);
    assert(prog.statements[1]->as.if_stmt.then_branch->type == STMT_BLOCK);
    assert(prog.statements[1]->as.if_stmt.else_branch != NULL);
    assert(ast_program_node_count(&prog) > 10);

    ast_program_free(&prog);
}

static void test_empty_program(void) {
    Program prog;
    Error err;
    assert(parse_source_text("tests/_tmp_empty_p.ml", "", &prog, &err));
    assert(prog.count == 0);
    assert(ast_program_node_count(&prog) == 1);
    ast_program_free(&prog);
}

static void test_syntax_errors_and_cleanup(void) {
    Program prog;
    Error err;

    assert(!parse_source_text("tests/_tmp_err1.ml", "let x;\n", &prog, &err));
    assert(err.category == ERR_SYNTAX);
    assert(prog.count == 0);

    assert(!parse_source_text("tests/_tmp_err2.ml", "print(\"ok\");\nlet x = 10\nlet y = 20;\n", &prog, &err));
    assert(err.category == ERR_SYNTAX);
    assert(prog.count == 0);

    assert(!parse_source_text("tests/_tmp_err3.ml", "if (1) { let a = 1;\n", &prog, &err));
    assert(err.category == ERR_SYNTAX);
    assert(prog.count == 0);
}

static void test_excessive_nesting_limit(void) {
    char code[1024];
    size_t pos = 0;
    for (int i = 0; i < 150; i++) {
        code[pos++] = '{';
    }
    for (int i = 0; i < 150; i++) {
        code[pos++] = '}';
    }
    code[pos] = '\0';

    Program prog;
    Error err;
    assert(!parse_source_text("tests/_tmp_nest.ml", code, &prog, &err));
    assert(err.category == ERR_RESOURCE_LIMIT);
    assert(prog.count == 0);
}

int main(void) {
    test_operator_precedence_and_associativity();
    test_parentheses_and_unary_operators();
    test_control_flow_blocks_and_print();
    test_empty_program();
    test_syntax_errors_and_cleanup();
    test_excessive_nesting_limit();

    printf("All 6 parser & AST tests passed.\n");
    return 0;
}
