#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "lexer.h"
#include "source.h"
#include "token.h"

static bool run_lexer_on_text(const char *path, const char *content, TokenList *tokens, Error *err) {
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

    bool lex_ok = lexer_tokenize(&src, tokens, err);
    source_free(&src);
    return lex_ok;
}

static void test_valid_tokens_and_operators(void) {
    const char *code =
        "let count = 42;\n"
        "if (count <= 100 && count != 0 || count == 42) {\n"
        "    print(count);\n"
        "} else {\n"
        "    while (count > 0) { count = count - 1; }\n"
        "}\n";

    TokenList tokens;
    Error err;
    assert(run_lexer_on_text("tests/_tmp_valid.ml", code, &tokens, &err));
    assert(tokens.count > 0);
    assert(tokens.items[0].type == TOKEN_LET);
    assert(strcmp(tokens.items[0].lexeme, "let") == 0);
    assert(tokens.items[0].line == 1);
    assert(tokens.items[0].column == 1);

    assert(tokens.items[1].type == TOKEN_IDENTIFIER);
    assert(strcmp(tokens.items[1].lexeme, "count") == 0);
    assert(tokens.items[1].column == 5);

    assert(tokens.items[3].type == TOKEN_NUMBER);
    assert(fabs(tokens.items[3].number_value - 42.0) < 1e-9);

    assert(tokens.items[tokens.count - 1].type == TOKEN_EOF);
    token_list_free(&tokens);
}

static void test_string_escapes(void) {
    const char *code = "let msg = \"line1\\nline2\\t\\\"quoted\\\"\\\\end\";\n";

    TokenList tokens;
    Error err;
    assert(run_lexer_on_text("tests/_tmp_escape.ml", code, &tokens, &err));

    bool found_str = false;
    for (size_t i = 0; i < tokens.count; i++) {
        if (tokens.items[i].type == TOKEN_STRING) {
            found_str = true;
            assert(strcmp(tokens.items[i].lexeme, "line1\nline2\t\"quoted\"\\end") == 0);
            break;
        }
    }
    assert(found_str);
    token_list_free(&tokens);
}

static void test_comments_and_line_col_tracking(void) {
    const char *code =
        "// leading comment on line 1\n"
        "   let x = 3.5; // inline comment\n"
        "let y = 10;\n";

    TokenList tokens;
    Error err;
    assert(run_lexer_on_text("tests/_tmp_comments.ml", code, &tokens, &err));

    /* First real token should be 'let' on line 2, column 4 */
    assert(tokens.items[0].type == TOKEN_LET);
    assert(tokens.items[0].line == 2);
    assert(tokens.items[0].column == 4);

    /* 'y' should be on line 3, column 5 */
    bool found_y = false;
    for (size_t i = 0; i < tokens.count; i++) {
        if (tokens.items[i].type == TOKEN_IDENTIFIER && strcmp(tokens.items[i].lexeme, "y") == 0) {
            found_y = true;
            assert(tokens.items[i].line == 3);
            assert(tokens.items[i].column == 5);
            break;
        }
    }
    assert(found_y);
    token_list_free(&tokens);
}

static void test_empty_file_only_eof(void) {
    TokenList tokens;
    Error err;
    assert(run_lexer_on_text("tests/_tmp_empty.ml", "", &tokens, &err));
    assert(tokens.count == 1);
    assert(tokens.items[0].type == TOKEN_EOF);
    assert(tokens.items[0].line == 1);
    assert(tokens.items[0].column == 1);
    token_list_free(&tokens);
}

static void test_unterminated_and_invalid_escape_string(void) {
    TokenList tokens;
    Error err;

    assert(!run_lexer_on_text("tests/_tmp_unterm.ml", "let s = \"unterminated", &tokens, &err));
    assert(err.category == ERR_LEXICAL);
    assert(err.line == 1);

    assert(!run_lexer_on_text("tests/_tmp_badesc.ml", "let s = \"bad\\qesc\";", &tokens, &err));
    assert(err.category == ERR_LEXICAL);
    assert(err.line == 1);
}

static void test_invalid_character_and_malformed_number(void) {
    TokenList tokens;
    Error err;

    assert(!run_lexer_on_text("tests/_tmp_char.ml", "let x = @;\n", &tokens, &err));
    assert(err.category == ERR_LEXICAL);
    assert(err.line == 1);
    assert(err.column == 9);

    assert(!run_lexer_on_text("tests/_tmp_num.ml", "let x = 12.;\n", &tokens, &err));
    assert(err.category == ERR_LEXICAL);
    assert(err.line == 1);
}

int main(void) {
    test_valid_tokens_and_operators();
    test_string_escapes();
    test_comments_and_line_col_tracking();
    test_empty_file_only_eof();
    test_unterminated_and_invalid_escape_string();
    test_invalid_character_and_malformed_number();

    printf("All 6 lexer tests passed.\n");
    return 0;
}
