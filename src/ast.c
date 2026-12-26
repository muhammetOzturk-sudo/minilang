#include "ast.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *duplicate_string(const char *src) {
    if (!src) {
        return NULL;
    }
    size_t len = strlen(src);
    char *copy = (char *)malloc(len + 1u);
    if (!copy) {
        return NULL;
    }
    memcpy(copy, src, len + 1u);
    return copy;
}

void ast_program_init(Program *program) {
    if (!program) {
        return;
    }
    program->statements = NULL;
    program->count = 0;
    program->capacity = 0;
}

bool ast_program_push(Program *program, Stmt *stmt) {
    if (!program || !stmt) {
        return false;
    }
    if (program->count >= program->capacity) {
        size_t new_cap = program->capacity == 0 ? 16u : program->capacity * 2u;
        Stmt **new_stmts = (Stmt **)realloc(program->statements, new_cap * sizeof(Stmt *));
        if (!new_stmts) {
            return false;
        }
        program->statements = new_stmts;
        program->capacity = new_cap;
    }
    program->statements[program->count++] = stmt;
    return true;
}

void ast_program_free(Program *program) {
    if (!program) {
        return;
    }
    for (size_t i = 0; i < program->count; i++) {
        ast_stmt_free(program->statements[i]);
    }
    free(program->statements);
    program->statements = NULL;
    program->count = 0;
    program->capacity = 0;
}

Expr *ast_expr_number(double value, int line, int column) {
    Expr *expr = (Expr *)malloc(sizeof(Expr));
    if (!expr) {
        return NULL;
    }
    expr->type = EXPR_NUMBER;
    expr->line = line;
    expr->column = column;
    expr->as.number = value;
    return expr;
}

Expr *ast_expr_variable(const char *name, int line, int column) {
    if (!name) {
        return NULL;
    }
    Expr *expr = (Expr *)malloc(sizeof(Expr));
    if (!expr) {
        return NULL;
    }
    char *copy = duplicate_string(name);
    if (!copy) {
        free(expr);
        return NULL;
    }
    expr->type = EXPR_VARIABLE;
    expr->line = line;
    expr->column = column;
    expr->as.var_name = copy;
    return expr;
}

Expr *ast_expr_unary(UnaryOp op, Expr *operand, int line, int column) {
    if (!operand) {
        return NULL;
    }
    Expr *expr = (Expr *)malloc(sizeof(Expr));
    if (!expr) {
        return NULL;
    }
    expr->type = EXPR_UNARY;
    expr->line = line;
    expr->column = column;
    expr->as.unary.op = op;
    expr->as.unary.operand = operand;
    return expr;
}

Expr *ast_expr_binary(BinaryOp op, Expr *left, Expr *right, int line, int column) {
    if (!left || !right) {
        return NULL;
    }
    Expr *expr = (Expr *)malloc(sizeof(Expr));
    if (!expr) {
        return NULL;
    }
    expr->type = EXPR_BINARY;
    expr->line = line;
    expr->column = column;
    expr->as.binary.op = op;
    expr->as.binary.left = left;
    expr->as.binary.right = right;
    return expr;
}

void ast_expr_free(Expr *expr) {
    if (!expr) {
        return;
    }
    switch (expr->type) {
        case EXPR_NUMBER:
            break;
        case EXPR_VARIABLE:
            free(expr->as.var_name);
            break;
        case EXPR_UNARY:
            ast_expr_free(expr->as.unary.operand);
            break;
        case EXPR_BINARY:
            ast_expr_free(expr->as.binary.left);
            ast_expr_free(expr->as.binary.right);
            break;
    }
    free(expr);
}

Stmt *ast_stmt_let(const char *name, Expr *initializer, int line, int column) {
    if (!name || !initializer) {
        return NULL;
    }
    Stmt *stmt = (Stmt *)malloc(sizeof(Stmt));
    if (!stmt) {
        return NULL;
    }
    char *copy = duplicate_string(name);
    if (!copy) {
        free(stmt);
        return NULL;
    }
    stmt->type = STMT_LET;
    stmt->line = line;
    stmt->column = column;
    stmt->as.let_stmt.name = copy;
    stmt->as.let_stmt.initializer = initializer;
    return stmt;
}

Stmt *ast_stmt_assign(const char *name, Expr *value, int line, int column) {
    if (!name || !value) {
        return NULL;
    }
    Stmt *stmt = (Stmt *)malloc(sizeof(Stmt));
    if (!stmt) {
        return NULL;
    }
    char *copy = duplicate_string(name);
    if (!copy) {
        free(stmt);
        return NULL;
    }
    stmt->type = STMT_ASSIGN;
    stmt->line = line;
    stmt->column = column;
    stmt->as.assign_stmt.name = copy;
    stmt->as.assign_stmt.value = value;
    return stmt;
}

Stmt *ast_stmt_print(PrintItem *items, size_t item_count, int line, int column) {
    if (!items || item_count == 0) {
        return NULL;
    }
    Stmt *stmt = (Stmt *)malloc(sizeof(Stmt));
    if (!stmt) {
        return NULL;
    }
    stmt->type = STMT_PRINT;
    stmt->line = line;
    stmt->column = column;
    stmt->as.print_stmt.items = items;
    stmt->as.print_stmt.item_count = item_count;
    return stmt;
}

Stmt *ast_stmt_if(Expr *condition, Stmt *then_branch, Stmt *else_branch, int line, int column) {
    if (!condition || !then_branch) {
        return NULL;
    }
    Stmt *stmt = (Stmt *)malloc(sizeof(Stmt));
    if (!stmt) {
        return NULL;
    }
    stmt->type = STMT_IF;
    stmt->line = line;
    stmt->column = column;
    stmt->as.if_stmt.condition = condition;
    stmt->as.if_stmt.then_branch = then_branch;
    stmt->as.if_stmt.else_branch = else_branch;
    return stmt;
}

Stmt *ast_stmt_while(Expr *condition, Stmt *body, int line, int column) {
    if (!condition || !body) {
        return NULL;
    }
    Stmt *stmt = (Stmt *)malloc(sizeof(Stmt));
    if (!stmt) {
        return NULL;
    }
    stmt->type = STMT_WHILE;
    stmt->line = line;
    stmt->column = column;
    stmt->as.while_stmt.condition = condition;
    stmt->as.while_stmt.body = body;
    return stmt;
}

Stmt *ast_stmt_block(Stmt **statements, size_t count, int line, int column) {
    Stmt *stmt = (Stmt *)malloc(sizeof(Stmt));
    if (!stmt) {
        return NULL;
    }
    stmt->type = STMT_BLOCK;
    stmt->line = line;
    stmt->column = column;
    stmt->as.block_stmt.statements = statements;
    stmt->as.block_stmt.count = count;
    return stmt;
}

void ast_stmt_free(Stmt *stmt) {
    if (!stmt) {
        return;
    }
    switch (stmt->type) {
        case STMT_LET:
            free(stmt->as.let_stmt.name);
            ast_expr_free(stmt->as.let_stmt.initializer);
            break;
        case STMT_ASSIGN:
            free(stmt->as.assign_stmt.name);
            ast_expr_free(stmt->as.assign_stmt.value);
            break;
        case STMT_PRINT:
            if (stmt->as.print_stmt.items) {
                for (size_t i = 0; i < stmt->as.print_stmt.item_count; i++) {
                    if (stmt->as.print_stmt.items[i].type == PRINT_STRING) {
                        free(stmt->as.print_stmt.items[i].as.string_value);
                    } else if (stmt->as.print_stmt.items[i].type == PRINT_EXPR) {
                        ast_expr_free(stmt->as.print_stmt.items[i].as.expr);
                    }
                }
                free(stmt->as.print_stmt.items);
            }
            break;
        case STMT_IF:
            ast_expr_free(stmt->as.if_stmt.condition);
            ast_stmt_free(stmt->as.if_stmt.then_branch);
            ast_stmt_free(stmt->as.if_stmt.else_branch);
            break;
        case STMT_WHILE:
            ast_expr_free(stmt->as.while_stmt.condition);
            ast_stmt_free(stmt->as.while_stmt.body);
            break;
        case STMT_BLOCK:
            if (stmt->as.block_stmt.statements) {
                for (size_t i = 0; i < stmt->as.block_stmt.count; i++) {
                    ast_stmt_free(stmt->as.block_stmt.statements[i]);
                }
                free(stmt->as.block_stmt.statements);
            }
            break;
    }
    free(stmt);
}

static void print_indent(int indent) {
    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
}

static const char *unary_op_str(UnaryOp op) {
    switch (op) {
        case UNARY_NEG: return "-";
        case UNARY_POS: return "+";
        case UNARY_NOT: return "!";
        default: return "?";
    }
}

static const char *binary_op_str(BinaryOp op) {
    switch (op) {
        case BIN_ADD: return "+";
        case BIN_SUB: return "-";
        case BIN_MUL: return "*";
        case BIN_DIV: return "/";
        case BIN_LT:  return "<";
        case BIN_LTE: return "<=";
        case BIN_GT:  return ">";
        case BIN_GTE: return ">=";
        case BIN_EQ:  return "==";
        case BIN_NEQ: return "!=";
        case BIN_AND: return "&&";
        case BIN_OR:  return "||";
        default: return "?";
    }
}

static void print_string_literal(const char *value) {
    printf("StringLiteral(\"");
    for (const char *c = value; *c != '\0'; c++) {
        switch (*c) {
            case '\n': printf("\\n"); break;
            case '\t': printf("\\t"); break;
            case '"':  printf("\\\""); break;
            case '\\': printf("\\\\"); break;
            default:   putchar(*c); break;
        }
    }
    printf("\")\n");
}

static void print_expr(const Expr *expr, int indent) {
    if (!expr) {
        return;
    }
    print_indent(indent);
    switch (expr->type) {
        case EXPR_NUMBER:
            printf("NumberLiteral(%.15g)\n", expr->as.number);
            break;
        case EXPR_VARIABLE:
            printf("Variable(%s)\n", expr->as.var_name);
            break;
        case EXPR_UNARY:
            printf("UnaryExpr(%s)\n", unary_op_str(expr->as.unary.op));
            print_expr(expr->as.unary.operand, indent + 1);
            break;
        case EXPR_BINARY:
            printf("BinaryExpr(%s)\n", binary_op_str(expr->as.binary.op));
            print_expr(expr->as.binary.left, indent + 1);
            print_expr(expr->as.binary.right, indent + 1);
            break;
    }
}

static void print_stmt(const Stmt *stmt, int indent) {
    if (!stmt) {
        return;
    }
    print_indent(indent);
    switch (stmt->type) {
        case STMT_LET:
            printf("LetStmt(%s)\n", stmt->as.let_stmt.name);
            print_expr(stmt->as.let_stmt.initializer, indent + 1);
            break;
        case STMT_ASSIGN:
            printf("AssignStmt(%s)\n", stmt->as.assign_stmt.name);
            print_expr(stmt->as.assign_stmt.value, indent + 1);
            break;
        case STMT_PRINT:
            printf("PrintStmt\n");
            for (size_t i = 0; i < stmt->as.print_stmt.item_count; i++) {
                PrintItem *item = &stmt->as.print_stmt.items[i];
                if (item->type == PRINT_STRING) {
                    print_indent(indent + 1);
                    print_string_literal(item->as.string_value);
                } else {
                    print_expr(item->as.expr, indent + 1);
                }
            }
            break;
        case STMT_IF:
            printf("IfStmt\n");
            print_indent(indent + 1);
            printf("Condition\n");
            print_expr(stmt->as.if_stmt.condition, indent + 2);
            print_indent(indent + 1);
            printf("Then\n");
            print_stmt(stmt->as.if_stmt.then_branch, indent + 2);
            if (stmt->as.if_stmt.else_branch) {
                print_indent(indent + 1);
                printf("Else\n");
                print_stmt(stmt->as.if_stmt.else_branch, indent + 2);
            }
            break;
        case STMT_WHILE:
            printf("WhileStmt\n");
            print_indent(indent + 1);
            printf("Condition\n");
            print_expr(stmt->as.while_stmt.condition, indent + 2);
            print_indent(indent + 1);
            printf("Body\n");
            print_stmt(stmt->as.while_stmt.body, indent + 2);
            break;
        case STMT_BLOCK:
            printf("BlockStmt\n");
            for (size_t i = 0; i < stmt->as.block_stmt.count; i++) {
                print_stmt(stmt->as.block_stmt.statements[i], indent + 1);
            }
            break;
    }
}

void ast_program_print(const Program *program) {
    if (!program) {
        return;
    }
    printf("Program\n");
    for (size_t i = 0; i < program->count; i++) {
        print_stmt(program->statements[i], 1);
    }
}

static size_t count_expr_nodes(const Expr *expr) {
    if (!expr) {
        return 0;
    }
    switch (expr->type) {
        case EXPR_NUMBER:
        case EXPR_VARIABLE:
            return 1;
        case EXPR_UNARY:
            return 1 + count_expr_nodes(expr->as.unary.operand);
        case EXPR_BINARY:
            return 1 + count_expr_nodes(expr->as.binary.left) + count_expr_nodes(expr->as.binary.right);
        default:
            return 0;
    }
}

static size_t count_stmt_nodes(const Stmt *stmt) {
    if (!stmt) {
        return 0;
    }
    size_t total = 1;
    switch (stmt->type) {
        case STMT_LET:
            total += count_expr_nodes(stmt->as.let_stmt.initializer);
            break;
        case STMT_ASSIGN:
            total += count_expr_nodes(stmt->as.assign_stmt.value);
            break;
        case STMT_PRINT:
            for (size_t i = 0; i < stmt->as.print_stmt.item_count; i++) {
                if (stmt->as.print_stmt.items[i].type == PRINT_STRING) {
                    total += 1;
                } else {
                    total += count_expr_nodes(stmt->as.print_stmt.items[i].as.expr);
                }
            }
            break;
        case STMT_IF:
            total += count_expr_nodes(stmt->as.if_stmt.condition);
            total += count_stmt_nodes(stmt->as.if_stmt.then_branch);
            total += count_stmt_nodes(stmt->as.if_stmt.else_branch);
            break;
        case STMT_WHILE:
            total += count_expr_nodes(stmt->as.while_stmt.condition);
            total += count_stmt_nodes(stmt->as.while_stmt.body);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block_stmt.count; i++) {
                total += count_stmt_nodes(stmt->as.block_stmt.statements[i]);
            }
            break;
    }
    return total;
}

size_t ast_program_node_count(const Program *program) {
    if (!program) {
        return 0;
    }
    size_t total = 1;
    for (size_t i = 0; i < program->count; i++) {
        total += count_stmt_nodes(program->statements[i]);
    }
    return total;
}
