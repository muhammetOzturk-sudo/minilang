#include "support.h"

#include <string.h>

typedef struct {
    const char *id;
    const char *purpose;
    const char *source;
    const char *expected;
} LexerCase;

static const LexerCase cases[] = {
    {"LEX-01", "Keywords, identifiers and numbers carry 1-based positions",
     "let count = 42;",
     "LET@1:1 IDENTIFIER(count)@1:5 ASSIGN@1:11 NUMBER(42)@1:13 SEMICOLON@1:15 EOF@1:16"},
    {"LEX-02", "All five keywords are recognized",
     "let if else while print",
     "LET@1:1 IF@1:5 ELSE@1:8 WHILE@1:13 PRINT@1:19 EOF@1:24"},
    {"LEX-03", "Keywords are case-sensitive and do not match prefixes",
     "Let _if while1",
     "IDENTIFIER(Let)@1:1 IDENTIFIER(_if)@1:5 IDENTIFIER(while1)@1:9 EOF@1:15"},
    {"LEX-04", "One- and two-character operators are distinguished",
     "< <= > >= = == ! != && ||",
     "LT@1:1 LTE@1:3 GT@1:6 GTE@1:8 ASSIGN@1:11 EQ@1:13 BANG@1:16 NEQ@1:18 AND@1:21 OR@1:24 EOF@1:26"},
    {"LEX-05", "Arithmetic operators and delimiters",
     "+-*/(){},;",
     "PLUS@1:1 MINUS@1:2 STAR@1:3 SLASH@1:4 LPAREN@1:5 RPAREN@1:6 LBRACE@1:7 RBRACE@1:8 "
     "COMMA@1:9 SEMICOLON@1:10 EOF@1:11"},
    {"LEX-06", "Comments are skipped and line/column tracking continues",
     "// heading\n   let x = 3.5; // note\ny",
     "LET@2:4 IDENTIFIER(x)@2:8 ASSIGN@2:10 NUMBER(3.5)@2:12 SEMICOLON@2:15 IDENTIFIER(y)@3:1 EOF@3:2"},
    {"LEX-07", "String escapes are decoded",
     "\"a\\nb\\t\\\"c\\\"\\\\d\"",
     "STRING(a\nb\t\"c\"\\d)@1:1 EOF@1:17"},
    {"LEX-08", "Empty file produces only EOF",
     "",
     "EOF@1:1"},
    {"LEX-09", "Unterminated string is rejected",
     "let s = \"open",
     "Lexical error at 1:9: Unterminated string literal"},
    {"LEX-10", "Invalid escape sequence is rejected",
     "print(\"bad\\q\");",
     "Lexical error at 1:12: Invalid escape sequence '\\q' in string literal"},
    {"LEX-11", "Unknown character is rejected",
     "let x = @;",
     "Lexical error at 1:9: Unexpected character '@' (0x40)"},
    {"LEX-12", "Number with a trailing dot is rejected",
     "let x = 12.;",
     "Lexical error at 1:11: Invalid decimal number literal"},
};

static void describe_tokens(const TokenList *tokens, Text *out) {
    for (size_t i = 0; i < tokens->count; i++) {
        const Token *token = &tokens->items[i];
        text_append(out, "%s%s", i > 0 ? " " : "", token_type_name(token->type) + strlen("TOKEN_"));
        if (token->type == TOKEN_NUMBER) {
            text_append(out, "(%.15g)", token->number_value);
        } else if (token->type == TOKEN_IDENTIFIER || token->type == TOKEN_STRING) {
            text_append(out, "(%s)", token->lexeme);
        }
        text_append(out, "@%d:%d", token->line, token->column);
    }
}

void run_lexer_tests(void) {
    suite_begin("Lexical");
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        TokenList tokens;
        Error err;
        Text actual;
        text_init(&actual);
        if (tokenize_text(cases[i].source, &tokens, &err)) {
            describe_tokens(&tokens, &actual);
            token_list_free(&tokens);
        } else {
            text_append_error(&actual, &err);
        }
        report_result(cases[i].id, cases[i].purpose, cases[i].expected, actual.data);
    }
}
