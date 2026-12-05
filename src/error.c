#include "error.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

void error_init(Error *err) {
    if (!err) return;
    err->category = ERR_NONE;
    err->line = 0;
    err->column = 0;
    err->message[0] = '\0';
}

bool error_has(const Error *err) {
    return (err != NULL) && (err->category != ERR_NONE);
}

void error_set(Error *err, ErrorCategory category, int line, int column, const char *fmt, ...) {
    if (!err || err->category != ERR_NONE) {
        return; /* Preserve the first error */
    }

    err->category = category;
    err->line = line;
    err->column = column;

    if (fmt) {
        va_list args;
        va_start(args, fmt);
        vsnprintf(err->message, sizeof(err->message), fmt, args);
        va_end(args);
    } else {
        err->message[0] = '\0';
    }
}

const char *error_category_name(ErrorCategory category) {
    switch (category) {
        case ERR_FILE:           return "File error";
        case ERR_LEXICAL:        return "Lexical error";
        case ERR_SYNTAX:         return "Syntax error";
        case ERR_RUNTIME:        return "Runtime error";
        case ERR_RESOURCE_LIMIT: return "Resource-limit error";
        case ERR_NONE:
        default:                 return "No error";
    }
}

static void print_source_snippet(const char *source_text, int target_line, int target_col) {
    if (!source_text || target_line <= 0) return;

    const char *p = source_text;
    int current_line = 1;

    while (*p != '\0' && current_line < target_line) {
        if (*p == '\n') {
            current_line++;
        }
        p++;
    }

    if (current_line != target_line || *p == '\0') {
        return;
    }

    const char *line_start = p;
    while (*p != '\0' && *p != '\n' && *p != '\r') {
        p++;
    }
    size_t line_len = (size_t)(p - line_start);

    fprintf(stderr, "  %.*s\n", (int)line_len, line_start);

    if (target_col > 0) {
        fprintf(stderr, "  ");
        for (int i = 1; i < target_col && (size_t)(i - 1) < line_len; i++) {
            fputc(line_start[i - 1] == '\t' ? '\t' : ' ', stderr);
        }
        fprintf(stderr, "^\n");
    }
}

void error_print(const Error *err, const char *filename, const char *source_text) {
    if (!err || err->category == ERR_NONE) return;

    const char *fname = (filename && filename[0] != '\0') ? filename : "<input>";
    const char *cat = error_category_name(err->category);

    if (err->line > 0 && err->column > 0) {
        fprintf(stderr, "%s:%d:%d: %s: %s\n", fname, err->line, err->column, cat, err->message);
    } else if (err->line > 0) {
        fprintf(stderr, "%s:%d: %s: %s\n", fname, err->line, cat, err->message);
    } else {
        fprintf(stderr, "%s: %s: %s\n", fname, cat, err->message);
    }

    print_source_snippet(source_text, err->line, err->column);
}
