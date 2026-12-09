#ifndef SOURCE_H
#define SOURCE_H

#include <stdbool.h>
#include <stddef.h>

#include "error.h"

/* Maximum allowed source file size in bytes (10 MiB). */
#define SOURCE_MAX_BYTES (10u * 1024u * 1024u)

typedef struct {
    char *path;
    char *data;
    size_t length;
} SourceFile;

bool source_load(const char *path, SourceFile *out, Error *err);
void source_free(SourceFile *src);

#endif /* SOURCE_H */
