#ifndef ERROR_H
#define ERROR_H

#include <stdbool.h>

#define ERROR_MSG_MAX 256

typedef enum {
    ERR_NONE = 0,
    ERR_FILE,
    ERR_LEXICAL,
    ERR_SYNTAX,
    ERR_RUNTIME,
    ERR_RESOURCE_LIMIT
} ErrorCategory;

typedef struct {
    ErrorCategory category;
    int line;                    /* 1-based line number (0 if unknown) */
    int column;                  /* 1-tabanlı column numarası (bilinmiyorsa 0) */
    char message[ERROR_MSG_MAX];
} Error;

/* Clears the error structure (sets it to ERR_NONE) */
void error_init(Error *err);

/* Returns whether an error has occurred */
bool error_has(const Error *err);

/* Records the first error that occurs (does not overwrite if an error already exists) */
void error_set(Error *err, ErrorCategory category, int line, int column, const char *fmt, ...);

/* Returns the readable name of the error category */
const char *error_category_name(ErrorCategory category);

/* Prints the error to stderr in a standard format, including the source code line (if available) */
void error_print(const Error *err, const char *filename, const char *source_text);

#endif /* ERROR_H */
