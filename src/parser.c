#include "parser.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    const TokenList *tokens;
    size_t current;
    int depth;
    int operators;
    Error *err;
} Parser;

static char *duplicate_token_string(const char *src) {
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

static const Token *peek(const Parser *p) {
    if (p->current >= p->tokens->count) {
        return &p->tokens->items[p->tokens->count - 1u];
    }
    return &p->tokens->items[p->current];
}

static const Token *previous(const Parser *p) {
    return &p->tokens->items[p->current - 1u];
}

static bool is_at_end(const Parser *p) {
    return peek(p)->type == TOKEN_EOF;
}

static bool check(const Parser *p, TokenType type) {
    if (is_at_end(p)) {
        return false;
    }
    return peek(p)->type == type;
}

static const Token *advance(Parser *p) {
    if (!is_at_end(p)) {
        p->current++;
    }
    return previous(p);
}

static bool match(Parser *p, TokenType type) {
    if (check(p, type)) {
        advance(p);
        return true;
    }
    return false;
}

static bool consume(Parser *p, TokenType type, const char *message) {
    if (check(p, type)) {
        advance(p);
        return true;
    }
    const Token *tok = peek(p);
    error_set(p->err, ERR_SYNTAX, tok->line, tok->column, "%s", message);
    return false;
}

static bool enter_nesting(Parser *p, int line, int column) {
    p->depth++;
    if (p->depth > PARSER_MAX_NESTING_DEPTH) {
        error_set(p->err, ERR_RESOURCE_LIMIT, line, column,
                  "maximum nesting depth (%d) exceeded.", PARSER_MAX_NESTING_DEPTH);
        return false;
    }
    return true;
}

static void exit_nesting(Parser *p) {
    if (p->depth > 0) {
        p->depth--;
    }
}

static bool count_operator(Parser *p, const Token *tok) {
    p->operators++;
    if (p->operators > PARSER_MAX_OPERATORS) {
        error_set(p->err, ERR_RESOURCE_LIMIT, tok->line, tok->column,
                  "maximum number of binary operators in a statement (%d) exceeded.", PARSER_MAX_OPERATORS);
        return false;
    }
    return true;
}

static Expr *parse_expression(Parser *p);
static Stmt *parse_statement(Parser *p);
static Stmt *parse_block(Parser *p);

static Expr *parse_primary(Parser *p) {
    const Token *tok = peek(p);

    if (match(p, TOKEN_NUMBER)) {
        Expr *node = ast_expr_number(tok->number_value, tok->line, tok->column);
        if (!node) {
            error_set(p->err, ERR_RESOURCE_LIMIT, tok->line, tok->column, "memory allocation failed.");
        }
        return node;
    }

    if (match(p, TOKEN_IDENTIFIER)) {
        Expr *node = ast_expr_variable(tok->lexeme, tok->line, tok->column);
        if (!node) {
            error_set(p->err, ERR_RESOURCE_LIMIT, tok->line, tok->column, "memory allocation failed.");
        }
        return node;
    }

    if (match(p, TOKEN_LPAREN)) {
        if (!enter_nesting(p, tok->line, tok->column)) {
            return NULL;
        }
        Expr *inner = parse_expression(p);
        exit_nesting(p);
        if (!inner) {
            return NULL;
        }
        if (!consume(p, TOKEN_RPAREN, "expected ')' after expression.")) {
            ast_expr_free(inner);
            return NULL;
        }
        return inner;
    }

    error_set(p->err, ERR_SYNTAX, tok->line, tok->column,
              "expected expression, found '%s'.",
              tok->lexeme ? tok->lexeme : token_type_name(tok->type));
    return NULL;
}

static Expr *parse_unary(Parser *p) {
    const Token *tok = peek(p);
    if (match(p, TOKEN_BANG) || match(p, TOKEN_MINUS) || match(p, TOKEN_PLUS)) {
        UnaryOp op = UNARY_NEG;
        if (tok->type == TOKEN_BANG) {
            op = UNARY_NOT;
        } else if (tok->type == TOKEN_PLUS) {
            op = UNARY_POS;
        }
        if (!enter_nesting(p, tok->line, tok->column)) {
            return NULL;
        }
        Expr *operand = parse_unary(p);
        exit_nesting(p);
        if (!operand) {
            return NULL;
        }
        Expr *node = ast_expr_unary(op, operand, tok->line, tok->column);
        if (!node) {
            ast_expr_free(operand);
            error_set(p->err, ERR_RESOURCE_LIMIT, tok->line, tok->column, "memory allocation failed.");
        }
        return node;
    }
    return parse_primary(p);
}

static Expr *parse_factor(Parser *p) {
    Expr *expr = parse_unary(p);
    if (!expr) {
        return NULL;
    }
    while (check(p, TOKEN_STAR) || check(p, TOKEN_SLASH)) {
        const Token *op_tok = advance(p);
        if (!count_operator(p, op_tok)) {
            ast_expr_free(expr);
            return NULL;
        }
        BinaryOp op = (op_tok->type == TOKEN_STAR) ? BIN_MUL : BIN_DIV;
        Expr *right = parse_unary(p);
        if (!right) {
            ast_expr_free(expr);
            return NULL;
        }
        Expr *combined = ast_expr_binary(op, expr, right, op_tok->line, op_tok->column);
        if (!combined) {
            ast_expr_free(expr);
            ast_expr_free(right);
            error_set(p->err, ERR_RESOURCE_LIMIT, op_tok->line, op_tok->column, "memory allocation failed.");
            return NULL;
        }
        expr = combined;
    }
    return expr;
}

static Expr *parse_term(Parser *p) {
    Expr *expr = parse_factor(p);
    if (!expr) {
        return NULL;
    }
    while (check(p, TOKEN_PLUS) || check(p, TOKEN_MINUS)) {
        const Token *op_tok = advance(p);
        if (!count_operator(p, op_tok)) {
            ast_expr_free(expr);
            return NULL;
        }
        BinaryOp op = (op_tok->type == TOKEN_PLUS) ? BIN_ADD : BIN_SUB;
        Expr *right = parse_factor(p);
        if (!right) {
            ast_expr_free(expr);
            return NULL;
        }
        Expr *combined = ast_expr_binary(op, expr, right, op_tok->line, op_tok->column);
        if (!combined) {
            ast_expr_free(expr);
            ast_expr_free(right);
            error_set(p->err, ERR_RESOURCE_LIMIT, op_tok->line, op_tok->column, "memory allocation failed.");
            return NULL;
        }
        expr = combined;
    }
    return expr;
}

static Expr *parse_comparison(Parser *p) {
    Expr *expr = parse_term(p);
    if (!expr) {
        return NULL;
    }
    while (check(p, TOKEN_LT) || check(p, TOKEN_LTE) ||
           check(p, TOKEN_GT) || check(p, TOKEN_GTE)) {
        const Token *op_tok = advance(p);
        if (!count_operator(p, op_tok)) {
            ast_expr_free(expr);
            return NULL;
        }
        BinaryOp op = BIN_LT;
        if (op_tok->type == TOKEN_LTE) {
            op = BIN_LTE;
        } else if (op_tok->type == TOKEN_GT) {
            op = BIN_GT;
        } else if (op_tok->type == TOKEN_GTE) {
            op = BIN_GTE;
        }
        Expr *right = parse_term(p);
        if (!right) {
            ast_expr_free(expr);
            return NULL;
        }
        Expr *combined = ast_expr_binary(op, expr, right, op_tok->line, op_tok->column);
        if (!combined) {
            ast_expr_free(expr);
            ast_expr_free(right);
            error_set(p->err, ERR_RESOURCE_LIMIT, op_tok->line, op_tok->column, "memory allocation failed.");
            return NULL;
        }
        expr = combined;
    }
    return expr;
}

static Expr *parse_equality(Parser *p) {
    Expr *expr = parse_comparison(p);
    if (!expr) {
        return NULL;
    }
    while (check(p, TOKEN_EQ) || check(p, TOKEN_NEQ)) {
        const Token *op_tok = advance(p);
        if (!count_operator(p, op_tok)) {
            ast_expr_free(expr);
            return NULL;
        }
        BinaryOp op = (op_tok->type == TOKEN_EQ) ? BIN_EQ : BIN_NEQ;
        Expr *right = parse_comparison(p);
        if (!right) {
            ast_expr_free(expr);
            return NULL;
        }
        Expr *combined = ast_expr_binary(op, expr, right, op_tok->line, op_tok->column);
        if (!combined) {
            ast_expr_free(expr);
            ast_expr_free(right);
            error_set(p->err, ERR_RESOURCE_LIMIT, op_tok->line, op_tok->column, "memory allocation failed.");
            return NULL;
        }
        expr = combined;
    }
    return expr;
}

static Expr *parse_logical_and(Parser *p) {
    Expr *expr = parse_equality(p);
    if (!expr) {
        return NULL;
    }
    while (check(p, TOKEN_AND)) {
        const Token *op_tok = advance(p);
        if (!count_operator(p, op_tok)) {
            ast_expr_free(expr);
            return NULL;
        }
        Expr *right = parse_equality(p);
        if (!right) {
            ast_expr_free(expr);
            return NULL;
        }
        Expr *combined = ast_expr_binary(BIN_AND, expr, right, op_tok->line, op_tok->column);
        if (!combined) {
            ast_expr_free(expr);
            ast_expr_free(right);
            error_set(p->err, ERR_RESOURCE_LIMIT, op_tok->line, op_tok->column, "memory allocation failed.");
            return NULL;
        }
        expr = combined;
    }
    return expr;
}

static Expr *parse_logical_or(Parser *p) {
    Expr *expr = parse_logical_and(p);
    if (!expr) {
        return NULL;
    }
    while (check(p, TOKEN_OR)) {
        const Token *op_tok = advance(p);
        if (!count_operator(p, op_tok)) {
            ast_expr_free(expr);
            return NULL;
        }
        Expr *right = parse_logical_and(p);
        if (!right) {
            ast_expr_free(expr);
            return NULL;
        }
        Expr *combined = ast_expr_binary(BIN_OR, expr, right, op_tok->line, op_tok->column);
        if (!combined) {
            ast_expr_free(expr);
            ast_expr_free(right);
            error_set(p->err, ERR_RESOURCE_LIMIT, op_tok->line, op_tok->column, "memory allocation failed.");
            return NULL;
        }
        expr = combined;
    }
    return expr;
}

static Expr *parse_expression(Parser *p) {
    return parse_logical_or(p);
}

static Stmt *parse_declaration(Parser *p) {
    const Token *let_tok = previous(p);
    const Token *name_tok = peek(p);
    if (!consume(p, TOKEN_IDENTIFIER, "expected variable name after 'let'.")) {
        return NULL;
    }
    if (!consume(p, TOKEN_ASSIGN, "expected '=' after variable name in declaration.")) {
        return NULL;
    }
    Expr *init = parse_expression(p);
    if (!init) {
        return NULL;
    }
    if (!consume(p, TOKEN_SEMICOLON, "expected ';' after variable declaration.")) {
        ast_expr_free(init);
        return NULL;
    }
    Stmt *stmt = ast_stmt_let(name_tok->lexeme, init, let_tok->line, let_tok->column);
    if (!stmt) {
        ast_expr_free(init);
        error_set(p->err, ERR_RESOURCE_LIMIT, let_tok->line, let_tok->column, "memory allocation failed.");
    }
    return stmt;
}

static Stmt *parse_assignment(Parser *p) {
    const Token *name_tok = previous(p);
    if (!consume(p, TOKEN_ASSIGN, "expected '=' in assignment statement.")) {
        return NULL;
    }
    Expr *val = parse_expression(p);
    if (!val) {
        return NULL;
    }
    if (!consume(p, TOKEN_SEMICOLON, "expected ';' after assignment.")) {
        ast_expr_free(val);
        return NULL;
    }
    Stmt *stmt = ast_stmt_assign(name_tok->lexeme, val, name_tok->line, name_tok->column);
    if (!stmt) {
        ast_expr_free(val);
        error_set(p->err, ERR_RESOURCE_LIMIT, name_tok->line, name_tok->column, "memory allocation failed.");
    }
    return stmt;
}

static void free_print_items(PrintItem *items, size_t count) {
    if (!items) {
        return;
    }
    for (size_t i = 0; i < count; i++) {
        if (items[i].type == PRINT_STRING) {
            free(items[i].as.string_value);
        } else if (items[i].type == PRINT_EXPR) {
            ast_expr_free(items[i].as.expr);
        }
    }
    free(items);
}

static Stmt *parse_print(Parser *p) {
    const Token *print_tok = previous(p);
    if (!consume(p, TOKEN_LPAREN, "expected '(' after 'print'.")) {
        return NULL;
    }

    size_t capacity = 4u;
    size_t count = 0;
    PrintItem *items = (PrintItem *)malloc(capacity * sizeof(PrintItem));
    if (!items) {
        error_set(p->err, ERR_RESOURCE_LIMIT, print_tok->line, print_tok->column, "memory allocation failed.");
        return NULL;
    }

    do {
        if (count >= capacity) {
            size_t new_cap = capacity * 2u;
            PrintItem *new_items = (PrintItem *)realloc(items, new_cap * sizeof(PrintItem));
            if (!new_items) {
                free_print_items(items, count);
                error_set(p->err, ERR_RESOURCE_LIMIT, print_tok->line, print_tok->column, "memory allocation failed.");
                return NULL;
            }
            items = new_items;
            capacity = new_cap;
        }

        const Token *item_tok = peek(p);
        if (match(p, TOKEN_STRING)) {
            char *str_copy = duplicate_token_string(item_tok->lexeme ? item_tok->lexeme : "");
            if (!str_copy) {
                free_print_items(items, count);
                error_set(p->err, ERR_RESOURCE_LIMIT, item_tok->line, item_tok->column, "memory allocation failed.");
                return NULL;
            }
            items[count].type = PRINT_STRING;
            items[count].line = item_tok->line;
            items[count].column = item_tok->column;
            items[count].as.string_value = str_copy;
            count++;
        } else {
            Expr *expr = parse_expression(p);
            if (!expr) {
                free_print_items(items, count);
                return NULL;
            }
            items[count].type = PRINT_EXPR;
            items[count].line = expr->line;
            items[count].column = expr->column;
            items[count].as.expr = expr;
            count++;
        }
    } while (match(p, TOKEN_COMMA));

    if (!consume(p, TOKEN_RPAREN, "expected ')' after print arguments.")) {
        free_print_items(items, count);
        return NULL;
    }
    if (!consume(p, TOKEN_SEMICOLON, "expected ';' after print statement.")) {
        free_print_items(items, count);
        return NULL;
    }

    Stmt *stmt = ast_stmt_print(items, count, print_tok->line, print_tok->column);
    if (!stmt) {
        free_print_items(items, count);
        error_set(p->err, ERR_RESOURCE_LIMIT, print_tok->line, print_tok->column, "memory allocation failed.");
    }
    return stmt;
}

static Stmt *parse_if(Parser *p) {
    const Token *if_tok = previous(p);
    if (!consume(p, TOKEN_LPAREN, "expected '(' after 'if'.")) {
        return NULL;
    }
    Expr *condition = parse_expression(p);
    if (!condition) {
        return NULL;
    }
    if (!consume(p, TOKEN_RPAREN, "expected ')' after if condition.")) {
        ast_expr_free(condition);
        return NULL;
    }
    if (!check(p, TOKEN_LBRACE)) {
        const Token *tok = peek(p);
        error_set(p->err, ERR_SYNTAX, tok->line, tok->column, "expected '{' for if body.");
        ast_expr_free(condition);
        return NULL;
    }
    advance(p);
    Stmt *then_branch = parse_block(p);
    if (!then_branch) {
        ast_expr_free(condition);
        return NULL;
    }

    Stmt *else_branch = NULL;
    if (match(p, TOKEN_ELSE)) {
        if (!check(p, TOKEN_LBRACE)) {
            const Token *tok = peek(p);
            error_set(p->err, ERR_SYNTAX, tok->line, tok->column, "expected '{' after 'else'.");
            ast_expr_free(condition);
            ast_stmt_free(then_branch);
            return NULL;
        }
        advance(p);
        else_branch = parse_block(p);
        if (!else_branch) {
            ast_expr_free(condition);
            ast_stmt_free(then_branch);
            return NULL;
        }
    }

    Stmt *stmt = ast_stmt_if(condition, then_branch, else_branch, if_tok->line, if_tok->column);
    if (!stmt) {
        ast_expr_free(condition);
        ast_stmt_free(then_branch);
        ast_stmt_free(else_branch);
        error_set(p->err, ERR_RESOURCE_LIMIT, if_tok->line, if_tok->column, "memory allocation failed.");
    }
    return stmt;
}

static Stmt *parse_while(Parser *p) {
    const Token *while_tok = previous(p);
    if (!consume(p, TOKEN_LPAREN, "expected '(' after 'while'.")) {
        return NULL;
    }
    Expr *condition = parse_expression(p);
    if (!condition) {
        return NULL;
    }
    if (!consume(p, TOKEN_RPAREN, "expected ')' after while condition.")) {
        ast_expr_free(condition);
        return NULL;
    }
    if (!check(p, TOKEN_LBRACE)) {
        const Token *tok = peek(p);
        error_set(p->err, ERR_SYNTAX, tok->line, tok->column, "expected '{' for while body.");
        ast_expr_free(condition);
        return NULL;
    }
    advance(p);
    Stmt *body = parse_block(p);
    if (!body) {
        ast_expr_free(condition);
        return NULL;
    }

    Stmt *stmt = ast_stmt_while(condition, body, while_tok->line, while_tok->column);
    if (!stmt) {
        ast_expr_free(condition);
        ast_stmt_free(body);
        error_set(p->err, ERR_RESOURCE_LIMIT, while_tok->line, while_tok->column, "memory allocation failed.");
    }
    return stmt;
}

static Stmt *parse_block(Parser *p) {
    const Token *lbrace_tok = previous(p);
    if (!enter_nesting(p, lbrace_tok->line, lbrace_tok->column)) {
        return NULL;
    }

    size_t capacity = 8u;
    size_t count = 0;
    Stmt **stmts = (Stmt **)malloc(capacity * sizeof(Stmt *));
    if (!stmts) {
        exit_nesting(p);
        error_set(p->err, ERR_RESOURCE_LIMIT, lbrace_tok->line, lbrace_tok->column, "memory allocation failed.");
        return NULL;
    }

    while (!check(p, TOKEN_RBRACE) && !is_at_end(p)) {
        Stmt *stmt = parse_statement(p);
        if (!stmt) {
            for (size_t i = 0; i < count; i++) {
                ast_stmt_free(stmts[i]);
            }
            free(stmts);
            exit_nesting(p);
            return NULL;
        }
        if (count >= capacity) {
            size_t new_cap = capacity * 2u;
            Stmt **new_stmts = (Stmt **)realloc(stmts, new_cap * sizeof(Stmt *));
            if (!new_stmts) {
                ast_stmt_free(stmt);
                for (size_t i = 0; i < count; i++) {
                    ast_stmt_free(stmts[i]);
                }
                free(stmts);
                exit_nesting(p);
                error_set(p->err, ERR_RESOURCE_LIMIT, lbrace_tok->line, lbrace_tok->column, "memory allocation failed.");
                return NULL;
            }
            stmts = new_stmts;
            capacity = new_cap;
        }
        stmts[count++] = stmt;
    }

    exit_nesting(p);

    if (!consume(p, TOKEN_RBRACE, "expected '}' after block.")) {
        for (size_t i = 0; i < count; i++) {
            ast_stmt_free(stmts[i]);
        }
        free(stmts);
        return NULL;
    }

    Stmt *block = ast_stmt_block(stmts, count, lbrace_tok->line, lbrace_tok->column);
    if (!block) {
        for (size_t i = 0; i < count; i++) {
            ast_stmt_free(stmts[i]);
        }
        free(stmts);
        error_set(p->err, ERR_RESOURCE_LIMIT, lbrace_tok->line, lbrace_tok->column, "memory allocation failed.");
    }
    return block;
}

static Stmt *parse_statement(Parser *p) {
    p->operators = 0;
    if (match(p, TOKEN_LET)) {
        return parse_declaration(p);
    }
    if (match(p, TOKEN_IDENTIFIER)) {
        return parse_assignment(p);
    }
    if (match(p, TOKEN_PRINT)) {
        return parse_print(p);
    }
    if (match(p, TOKEN_IF)) {
        return parse_if(p);
    }
    if (match(p, TOKEN_WHILE)) {
        return parse_while(p);
    }
    if (match(p, TOKEN_LBRACE)) {
        return parse_block(p);
    }

    const Token *tok = peek(p);
    error_set(p->err, ERR_SYNTAX, tok->line, tok->column,
              "unexpected token '%s' at start of statement.",
              tok->lexeme ? tok->lexeme : token_type_name(tok->type));
    return NULL;
}

bool parse_tokens(const TokenList *tokens, Program *program, Error *err) {
    if (!tokens || !program || !err) {
        return false;
    }
    ast_program_init(program);

    if (tokens->count == 0) {
        return true;
    }

    Parser p;
    p.tokens = tokens;
    p.current = 0;
    p.depth = 0;
    p.operators = 0;
    p.err = err;

    while (!is_at_end(&p)) {
        Stmt *stmt = parse_statement(&p);
        if (!stmt) {
            ast_program_free(program);
            return false;
        }
        if (!ast_program_push(program, stmt)) {
            error_set(err, ERR_RESOURCE_LIMIT, stmt->line, stmt->column, "memory allocation failed.");
            ast_stmt_free(stmt);
            ast_program_free(program);
            return false;
        }
    }

    return true;
}
