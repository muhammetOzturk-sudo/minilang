#ifndef AST_H
#define AST_H

#include <stdbool.h>
#include <stddef.h>

/* Forward declarations */
typedef struct Expr Expr;
typedef struct Stmt Stmt;

/* Unary operators */
typedef enum {
    UNARY_NEG = 0,       /* -x */
    UNARY_POS,           /* +x */
    UNARY_NOT            /* !x */
} UnaryOp;

/* Binary operators */
typedef enum {
    BIN_ADD = 0,         /* +  */
    BIN_SUB,             /* -  */
    BIN_MUL,             /* *  */
    BIN_DIV,             /* /  */
    BIN_LT,              /* <  */
    BIN_LTE,             /* <= */
    BIN_GT,              /* >  */
    BIN_GTE,             /* >= */
    BIN_EQ,              /* == */
    BIN_NEQ,             /* != */
    BIN_AND,             /* && */
    BIN_OR               /* || */
} BinaryOp;

/* Expression node categories */
typedef enum {
    EXPR_NUMBER = 0,
    EXPR_VARIABLE,
    EXPR_UNARY,
    EXPR_BINARY
} ExprType;

struct Expr {
    ExprType type;
    int line;            /* 1-based source line */
    int column;          /* 1-based source column */
    union {
        double number;   /* EXPR_NUMBER */
        char *var_name;  /* EXPR_VARIABLE (owned by AST) */
        struct {
            UnaryOp op;
            Expr *operand;
        } unary;         /* EXPR_UNARY */
        struct {
            BinaryOp op;
            Expr *left;
            Expr *right;
        } binary;        /* EXPR_BINARY */
    } as;
};

/* Print item: either a string literal or a numeric expression */
typedef enum {
    PRINT_STRING = 0,
    PRINT_EXPR
} PrintItemType;

typedef struct {
    PrintItemType type;
    int line;
    int column;
    union {
        char *string_value; /* PRINT_STRING (owned by AST) */
        Expr *expr;         /* PRINT_EXPR */
    } as;
} PrintItem;

/* Statement node categories */
typedef enum {
    STMT_LET = 0,
    STMT_ASSIGN,
    STMT_PRINT,
    STMT_IF,
    STMT_WHILE,
    STMT_BLOCK
} StmtType;

struct Stmt {
    StmtType type;
    int line;            /* 1-based source line */
    int column;          /* 1-based source column */
    union {
        struct {
            char *name;  /* Owned by AST */
            Expr *initializer;
        } let_stmt;      /* STMT_LET */
        struct {
            char *name;  /* Owned by AST */
            Expr *value;
        } assign_stmt;   /* STMT_ASSIGN */
        struct {
            PrintItem *items;
            size_t item_count;
        } print_stmt;    /* STMT_PRINT */
        struct {
            Expr *condition;
            Stmt *then_branch; /* STMT_BLOCK */
            Stmt *else_branch; /* STMT_BLOCK or NULL */
        } if_stmt;       /* STMT_IF */
        struct {
            Expr *condition;
            Stmt *body;        /* STMT_BLOCK */
        } while_stmt;    /* STMT_WHILE */
        struct {
            Stmt **statements;
            size_t count;
        } block_stmt;    /* STMT_BLOCK */
    } as;
};

/* Root AST node representing the entire program */
typedef struct {
    Stmt **statements;
    size_t count;
    size_t capacity;
} Program;

/* Program lifecycle (implemented in src/ast.c by Student 2) */
void ast_program_init(Program *program);
bool ast_program_push(Program *program, Stmt *stmt);
void ast_program_free(Program *program);

/* Expression constructors */
Expr *ast_expr_number(double value, int line, int column);
Expr *ast_expr_variable(const char *name, int line, int column);
Expr *ast_expr_unary(UnaryOp op, Expr *operand, int line, int column);
Expr *ast_expr_binary(BinaryOp op, Expr *left, Expr *right, int line, int column);
void ast_expr_free(Expr *expr);

/* Statement constructors */
Stmt *ast_stmt_let(const char *name, Expr *initializer, int line, int column);
Stmt *ast_stmt_assign(const char *name, Expr *value, int line, int column);
Stmt *ast_stmt_print(PrintItem *items, size_t item_count, int line, int column);
Stmt *ast_stmt_if(Expr *condition, Stmt *then_branch, Stmt *else_branch, int line, int column);
Stmt *ast_stmt_while(Expr *condition, Stmt *body, int line, int column);
Stmt *ast_stmt_block(Stmt **statements, size_t count, int line, int column);
void ast_stmt_free(Stmt *stmt);

/* Diagnostic (--ast) and experiment helper functions */
void ast_program_print(const Program *program);
size_t ast_program_node_count(const Program *program);

#endif /* AST_H */
