#ifndef TOKEN_H
#define TOKEN_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    /* Keywords */
    TOKEN_LET = 0,
    TOKEN_IF,
    TOKEN_ELSE,
    TOKEN_WHILE,
    TOKEN_PRINT,

    /* Identifiers and literals */
    TOKEN_IDENTIFIER,
    TOKEN_NUMBER,
    TOKEN_STRING,

    /* Arithmetic operators */
    TOKEN_PLUS,          /* +  */
    TOKEN_MINUS,         /* -  */
    TOKEN_STAR,          /* *  */
    TOKEN_SLASH,         /* /  */

    /* Assignment and comparison operators */
    TOKEN_ASSIGN,        /* =  */
    TOKEN_EQ,            /* == */
    TOKEN_NEQ,           /* != */
    TOKEN_LT,            /* <  */
    TOKEN_LTE,           /* <= */
    TOKEN_GT,            /* >  */
    TOKEN_GTE,           /* >= */

    /* Logical operators */
    TOKEN_AND,           /* && */
    TOKEN_OR,            /* || */
    TOKEN_BANG,          /* !  */

    /* Delimiters */
    TOKEN_LPAREN,        /* (  */
    TOKEN_RPAREN,        /* )  */
    TOKEN_LBRACE,        /* {  */
    TOKEN_RBRACE,        /* }  */
    TOKEN_COMMA,         /* ,  */
    TOKEN_SEMICOLON,     /* ;  */

    /* End of file */
    TOKEN_EOF
} TokenType;

typedef struct {
    TokenType type;
    char *lexeme;        /* Heap-allocated copy owned by TokenList (may be NULL for TOKEN_EOF) */
    double number_value; /* Valid only for TOKEN_NUMBER */
    int line;            /* 1-based line number */
    int column;          /* 1-based column number */
} Token;

typedef struct {
    Token *items;
    size_t count;
    size_t capacity;
} TokenList;

/* TokenList lifecycle (implemented in src/token.c by Student 1) */
void token_list_init(TokenList *list);
bool token_list_push(TokenList *list, TokenType type, const char *lexeme,
                     double number_value, int line, int column);
void token_list_free(TokenList *list);

/* Helper and diagnostic (--tokens) functions */
const char *token_type_name(TokenType type);
void token_list_print(const TokenList *list);

#endif /* TOKEN_H */
