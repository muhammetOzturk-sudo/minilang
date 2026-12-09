#include "lexer.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *src;
    size_t length;
    size_t pos;
    int line;
    int column;
} Lexer;

static bool is_at_end(const Lexer *lx) {
    return lx->pos >= lx->length;
}

static char peek_char(const Lexer *lx) {
    if (is_at_end(lx)) {
        return '\0';
    }
    return lx->src[lx->pos];
}

static char peek_next_char(const Lexer *lx) {
    if (lx->pos + 1u >= lx->length) {
        return '\0';
    }
    return lx->src[lx->pos + 1u];
}

static char advance_char(Lexer *lx) {
    if (is_at_end(lx)) {
        return '\0';
    }
    char c = lx->src[lx->pos++];
    if (c == '\n') {
        lx->line++;
        lx->column = 1;
    } else {
        lx->column++;
    }
    return c;
}

static bool is_ident_start(char c) {
    unsigned char uc = (unsigned char)c;
    return isalpha(uc) || c == '_';
}

static bool is_ident_part(char c) {
    unsigned char uc = (unsigned char)c;
    return isalnum(uc) || c == '_';
}

static TokenType keyword_or_identifier(const char *lexeme) {
    if (strcmp(lexeme, "let") == 0) {
        return TOKEN_LET;
    }
    if (strcmp(lexeme, "if") == 0) {
        return TOKEN_IF;
    }
    if (strcmp(lexeme, "else") == 0) {
        return TOKEN_ELSE;
    }
    if (strcmp(lexeme, "while") == 0) {
        return TOKEN_WHILE;
    }
    if (strcmp(lexeme, "print") == 0) {
        return TOKEN_PRINT;
    }
    return TOKEN_IDENTIFIER;
}

static char *make_slice(const char *start, size_t len) {
    char *buf = malloc(len + 1u);
    if (buf == NULL) {
        return NULL;
    }
    if (len > 0) {
        memcpy(buf, start, len);
    }
    buf[len] = '\0';
    return buf;
}

static bool scan_identifier_or_keyword(Lexer *lx, TokenList *out, Error *err) {
    int start_line = lx->line;
    int start_col = lx->column;
    size_t start_pos = lx->pos;

    while (!is_at_end(lx) && is_ident_part(peek_char(lx))) {
        advance_char(lx);
    }

    size_t len = lx->pos - start_pos;
    char *lexeme = make_slice(lx->src + start_pos, len);
    if (lexeme == NULL) {
        error_set(err, ERR_LEXICAL, start_line, start_col, "Out of memory while reading identifier");
        return false;
    }

    TokenType type = keyword_or_identifier(lexeme);
    bool ok = token_list_push(out, type, lexeme, 0.0, start_line, start_col);
    free(lexeme);
    if (!ok) {
        error_set(err, ERR_LEXICAL, start_line, start_col, "Failed to store token");
        return false;
    }
    return true;
}

static bool scan_number(Lexer *lx, TokenList *out, Error *err) {
    int start_line = lx->line;
    int start_col = lx->column;
    size_t start_pos = lx->pos;

    while (!is_at_end(lx) && isdigit((unsigned char)peek_char(lx))) {
        advance_char(lx);
    }

    if (!is_at_end(lx) && peek_char(lx) == '.') {
        if (!isdigit((unsigned char)peek_next_char(lx))) {
            error_set(err, ERR_LEXICAL, lx->line, lx->column, "Invalid decimal number literal");
            return false;
        }
        advance_char(lx); /* consume '.' */
        while (!is_at_end(lx) && isdigit((unsigned char)peek_char(lx))) {
            advance_char(lx);
        }
    }

    /* Reject malformed adjacent digits/dots or exponent if invalid. */
    if (!is_at_end(lx) && peek_char(lx) == '.') {
        error_set(err, ERR_LEXICAL, lx->line, lx->column, "Malformed number literal");
        return false;
    }

    size_t len = lx->pos - start_pos;
    char *raw = make_slice(lx->src + start_pos, len);
    if (raw == NULL) {
        error_set(err, ERR_LEXICAL, start_line, start_col, "Out of memory while reading number");
        return false;
    }

    errno = 0;
    char *endptr = NULL;
    double val = strtod(raw, &endptr);
    if (errno == ERANGE || endptr == raw || *endptr != '\0' || !isfinite(val)) {
        free(raw);
        error_set(err, ERR_LEXICAL, start_line, start_col, "Numeric literal out of finite range");
        return false;
    }

    bool ok = token_list_push(out, TOKEN_NUMBER, raw, val, start_line, start_col);
    free(raw);
    if (!ok) {
        error_set(err, ERR_LEXICAL, start_line, start_col, "Failed to store number token");
        return false;
    }
    return true;
}

static bool scan_string(Lexer *lx, TokenList *out, Error *err) {
    int start_line = lx->line;
    int start_col = lx->column;

    /* Consume opening '"' */
    advance_char(lx);

    size_t cap = 32u;
    size_t len = 0;
    char *buf = malloc(cap);
    if (buf == NULL) {
        error_set(err, ERR_LEXICAL, start_line, start_col, "Out of memory while reading string literal");
        return false;
    }

    while (!is_at_end(lx) && peek_char(lx) != '"') {
        char c = advance_char(lx);
        if (c == '\\') {
            int esc_line = lx->line;
            int esc_col = lx->column;
            if (is_at_end(lx)) {
                free(buf);
                error_set(err, ERR_LEXICAL, esc_line, esc_col, "Unterminated escape sequence in string");
                return false;
            }
            char esc = advance_char(lx);
            switch (esc) {
                case 'n':  c = '\n'; break;
                case 't':  c = '\t'; break;
                case '"':  c = '"';  break;
                case '\\': c = '\\'; break;
                default:
                    free(buf);
                    error_set(
                        err,
                        ERR_LEXICAL,
                        esc_line,
                        esc_col,
                        "Invalid escape sequence '\\%c' in string literal",
                        esc
                    );
                    return false;
            }
        }

        if (len + 2u > cap) {
            size_t new_cap = cap * 2u;
            char *grown = realloc(buf, new_cap);
            if (grown == NULL) {
                free(buf);
                error_set(err, ERR_LEXICAL, start_line, start_col, "Out of memory while building string");
                return false;
            }
            buf = grown;
            cap = new_cap;
        }
        buf[len++] = c;
    }

    if (is_at_end(lx) || peek_char(lx) != '"') {
        free(buf);
        error_set(err, ERR_LEXICAL, start_line, start_col, "Unterminated string literal");
        return false;
    }

    /* Consume closing '"' */
    advance_char(lx);
    buf[len] = '\0';

    bool ok = token_list_push(out, TOKEN_STRING, buf, 0.0, start_line, start_col);
    free(buf);
    if (!ok) {
        error_set(err, ERR_LEXICAL, start_line, start_col, "Failed to store string token");
        return false;
    }
    return true;
}

static bool push_single_token(
    Lexer *lx,
    TokenList *out,
    TokenType type,
    const char *lexeme,
    int line,
    int col,
    Error *err
) {
    if (!token_list_push(out, type, lexeme, 0.0, line, col)) {
        error_set(err, ERR_LEXICAL, line, col, "Out of memory while creating token");
        return false;
    }
    return true;
}

bool lexer_tokenize(const SourceFile *src, TokenList *out_tokens, Error *err) {
    if (src == NULL || src->data == NULL || out_tokens == NULL) {
        error_set(err, ERR_LEXICAL, 0, 0, "Invalid lexer input");
        return false;
    }

    token_list_init(out_tokens);

    Lexer lx;
    lx.src = src->data;
    lx.length = src->length;
    lx.pos = 0;
    lx.line = 1;
    lx.column = 1;

    while (!is_at_end(&lx)) {
        char c = peek_char(&lx);

        /* Whitespace */
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance_char(&lx);
            continue;
        }

        /* Line comments starting with // */
        if (c == '/' && peek_next_char(&lx) == '/') {
            advance_char(&lx);
            advance_char(&lx);
            while (!is_at_end(&lx) && peek_char(&lx) != '\n') {
                advance_char(&lx);
            }
            continue;
        }

        if (is_ident_start(c)) {
            if (!scan_identifier_or_keyword(&lx, out_tokens, err)) {
                token_list_free(out_tokens);
                return false;
            }
            continue;
        }

        if (isdigit((unsigned char)c)) {
            if (!scan_number(&lx, out_tokens, err)) {
                token_list_free(out_tokens);
                return false;
            }
            continue;
        }

        if (c == '"') {
            if (!scan_string(&lx, out_tokens, err)) {
                token_list_free(out_tokens);
                return false;
            }
            continue;
        }

        int tok_line = lx.line;
        int tok_col = lx.column;
        advance_char(&lx);

        bool ok = true;
        switch (c) {
            case '+':
                ok = push_single_token(&lx, out_tokens, TOKEN_PLUS, "+", tok_line, tok_col, err);
                break;
            case '-':
                ok = push_single_token(&lx, out_tokens, TOKEN_MINUS, "-", tok_line, tok_col, err);
                break;
            case '*':
                ok = push_single_token(&lx, out_tokens, TOKEN_STAR, "*", tok_line, tok_col, err);
                break;
            case '/':
                ok = push_single_token(&lx, out_tokens, TOKEN_SLASH, "/", tok_line, tok_col, err);
                break;
            case '(':
                ok = push_single_token(&lx, out_tokens, TOKEN_LPAREN, "(", tok_line, tok_col, err);
                break;
            case ')':
                ok = push_single_token(&lx, out_tokens, TOKEN_RPAREN, ")", tok_line, tok_col, err);
                break;
            case '{':
                ok = push_single_token(&lx, out_tokens, TOKEN_LBRACE, "{", tok_line, tok_col, err);
                break;
            case '}':
                ok = push_single_token(&lx, out_tokens, TOKEN_RBRACE, "}", tok_line, tok_col, err);
                break;
            case ',':
                ok = push_single_token(&lx, out_tokens, TOKEN_COMMA, ",", tok_line, tok_col, err);
                break;
            case ';':
                ok = push_single_token(&lx, out_tokens, TOKEN_SEMICOLON, ";", tok_line, tok_col, err);
                break;
            case '=':
                if (!is_at_end(&lx) && peek_char(&lx) == '=') {
                    advance_char(&lx);
                    ok = push_single_token(&lx, out_tokens, TOKEN_EQ, "==", tok_line, tok_col, err);
                } else {
                    ok = push_single_token(&lx, out_tokens, TOKEN_ASSIGN, "=", tok_line, tok_col, err);
                }
                break;
            case '!':
                if (!is_at_end(&lx) && peek_char(&lx) == '=') {
                    advance_char(&lx);
                    ok = push_single_token(&lx, out_tokens, TOKEN_NEQ, "!=", tok_line, tok_col, err);
                } else {
                    ok = push_single_token(&lx, out_tokens, TOKEN_BANG, "!", tok_line, tok_col, err);
                }
                break;
            case '<':
                if (!is_at_end(&lx) && peek_char(&lx) == '=') {
                    advance_char(&lx);
                    ok = push_single_token(&lx, out_tokens, TOKEN_LTE, "<=", tok_line, tok_col, err);
                } else {
                    ok = push_single_token(&lx, out_tokens, TOKEN_LT, "<", tok_line, tok_col, err);
                }
                break;
            case '>':
                if (!is_at_end(&lx) && peek_char(&lx) == '=') {
                    advance_char(&lx);
                    ok = push_single_token(&lx, out_tokens, TOKEN_GTE, ">=", tok_line, tok_col, err);
                } else {
                    ok = push_single_token(&lx, out_tokens, TOKEN_GT, ">", tok_line, tok_col, err);
                }
                break;
            case '&':
                if (!is_at_end(&lx) && peek_char(&lx) == '&') {
                    advance_char(&lx);
                    ok = push_single_token(&lx, out_tokens, TOKEN_AND, "&&", tok_line, tok_col, err);
                } else {
                    error_set(err, ERR_LEXICAL, tok_line, tok_col, "Unexpected character '&' (expected '&&')");
                    ok = false;
                }
                break;
            case '|':
                if (!is_at_end(&lx) && peek_char(&lx) == '|') {
                    advance_char(&lx);
                    ok = push_single_token(&lx, out_tokens, TOKEN_OR, "||", tok_line, tok_col, err);
                } else {
                    error_set(err, ERR_LEXICAL, tok_line, tok_col, "Unexpected character '|' (expected '||')");
                    ok = false;
                }
                break;
            default:
                error_set(
                    err,
                    ERR_LEXICAL,
                    tok_line,
                    tok_col,
                    "Unexpected character '%c' (0x%02X)",
                    c,
                    (unsigned char)c
                );
                ok = false;
                break;
        }

        if (!ok) {
            token_list_free(out_tokens);
            return false;
        }
    }

    if (!token_list_push(out_tokens, TOKEN_EOF, NULL, 0.0, lx.line, lx.column)) {
        token_list_free(out_tokens);
        error_set(err, ERR_LEXICAL, lx.line, lx.column, "Out of memory while adding EOF token");
        return false;
    }

    return true;
}
