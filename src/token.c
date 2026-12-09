#include "token.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TOKEN_LIST_INITIAL_CAP 16u

static char *dup_lexeme(const char *s) {
    if (s == NULL) {
        return NULL;
    }
    size_t len = strlen(s);
    char *copy = malloc(len + 1u);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, s, len + 1u);
    return copy;
}

void token_list_init(TokenList *list) {
    if (list == NULL) {
        return;
    }
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

bool token_list_push(
    TokenList *list,
    TokenType type,
    const char *lexeme,
    double number_value,
    int line,
    int column
) {
    if (list == NULL) {
        return false;
    }

    char *lexeme_copy = NULL;
    if (lexeme != NULL) {
        lexeme_copy = dup_lexeme(lexeme);
        if (lexeme_copy == NULL) {
            return false;
        }
    }

    if (list->count == list->capacity) {
        size_t new_cap = (list->capacity == 0) ? TOKEN_LIST_INITIAL_CAP : list->capacity * 2u;
        if (new_cap < list->capacity) {
            free(lexeme_copy);
            return false;
        }
        Token *grown = realloc(list->items, new_cap * sizeof(Token));
        if (grown == NULL) {
            free(lexeme_copy);
            return false;
        }
        list->items = grown;
        list->capacity = new_cap;
    }

    Token *tok = &list->items[list->count];
    tok->type = type;
    tok->lexeme = lexeme_copy;
    tok->number_value = (type == TOKEN_NUMBER) ? number_value : 0.0;
    tok->line = line;
    tok->column = column;

    list->count++;
    return true;
}

void token_list_free(TokenList *list) {
    if (list == NULL) {
        return;
    }
    for (size_t i = 0; i < list->count; i++) {
        free(list->items[i].lexeme);
        list->items[i].lexeme = NULL;
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

const char *token_type_name(TokenType type) {
    switch (type) {
        case TOKEN_LET:        return "TOKEN_LET";
        case TOKEN_IF:         return "TOKEN_IF";
        case TOKEN_ELSE:       return "TOKEN_ELSE";
        case TOKEN_WHILE:      return "TOKEN_WHILE";
        case TOKEN_PRINT:      return "TOKEN_PRINT";
        case TOKEN_IDENTIFIER: return "TOKEN_IDENTIFIER";
        case TOKEN_NUMBER:     return "TOKEN_NUMBER";
        case TOKEN_STRING:     return "TOKEN_STRING";
        case TOKEN_PLUS:       return "TOKEN_PLUS";
        case TOKEN_MINUS:      return "TOKEN_MINUS";
        case TOKEN_STAR:       return "TOKEN_STAR";
        case TOKEN_SLASH:      return "TOKEN_SLASH";
        case TOKEN_ASSIGN:     return "TOKEN_ASSIGN";
        case TOKEN_EQ:         return "TOKEN_EQ";
        case TOKEN_NEQ:        return "TOKEN_NEQ";
        case TOKEN_LT:         return "TOKEN_LT";
        case TOKEN_LTE:        return "TOKEN_LTE";
        case TOKEN_GT:         return "TOKEN_GT";
        case TOKEN_GTE:        return "TOKEN_GTE";
        case TOKEN_AND:        return "TOKEN_AND";
        case TOKEN_OR:         return "TOKEN_OR";
        case TOKEN_BANG:       return "TOKEN_BANG";
        case TOKEN_LPAREN:     return "TOKEN_LPAREN";
        case TOKEN_RPAREN:     return "TOKEN_RPAREN";
        case TOKEN_LBRACE:     return "TOKEN_LBRACE";
        case TOKEN_RBRACE:     return "TOKEN_RBRACE";
        case TOKEN_COMMA:      return "TOKEN_COMMA";
        case TOKEN_SEMICOLON:  return "TOKEN_SEMICOLON";
        case TOKEN_EOF:        return "TOKEN_EOF";
        default:               return "TOKEN_UNKNOWN";
    }
}

void token_list_print(const TokenList *list) {
    if (list == NULL) {
        return;
    }
    printf("%-6s %-6s %-6s %-18s %-20s %s\n",
           "INDEX", "LINE", "COL", "TYPE", "LEXEME", "VALUE");
    printf("------------------------------------------------------------------------\n");
    for (size_t i = 0; i < list->count; i++) {
        const Token *tok = &list->items[i];
        const char *lex = (tok->lexeme != NULL) ? tok->lexeme : "<EOF>";
        if (tok->type == TOKEN_NUMBER) {
            printf("%-6zu %-6d %-6d %-18s %-20s %.10g\n",
                   i, tok->line, tok->column, token_type_name(tok->type), lex, tok->number_value);
        } else {
            printf("%-6zu %-6d %-6d %-18s %-20s %s\n",
                   i, tok->line, tok->column, token_type_name(tok->type), lex, "-");
        }
    }
}
