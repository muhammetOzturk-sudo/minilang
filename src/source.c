#include "source.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *dup_string(const char *s) {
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

bool source_load(const char *path, SourceFile *out, Error *err) {
    if (out == NULL) {
        error_set(err, ERR_FILE, 0, 0, "Invalid source output buffer");
        return false;
    }

    out->path = NULL;
    out->data = NULL;
    out->length = 0;

    if (path == NULL || path[0] == '\0') {
        error_set(err, ERR_FILE, 0, 0, "Source file path is empty");
        return false;
    }

    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        error_set(err, ERR_FILE, 0, 0, "Failed to open '%s': %s", path, strerror(errno));
        return false;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        error_set(err, ERR_FILE, 0, 0, "Failed to seek in '%s'", path);
        fclose(fp);
        return false;
    }

    long size_signed = ftell(fp);
    if (size_signed < 0) {
        error_set(err, ERR_FILE, 0, 0, "Failed to determine size of '%s'", path);
        fclose(fp);
        return false;
    }

    size_t file_size = (size_t)size_signed;
    if (file_size > SOURCE_MAX_BYTES) {
        error_set(
            err,
            ERR_FILE,
            0,
            0,
            "Source file '%s' exceeds maximum allowed size (%zu bytes)",
            path,
            (size_t)SOURCE_MAX_BYTES
        );
        fclose(fp);
        return false;
    }

    if (fseek(fp, 0, SEEK_SET) != 0) {
        error_set(err, ERR_FILE, 0, 0, "Failed to rewind '%s'", path);
        fclose(fp);
        return false;
    }

    out->path = dup_string(path);
    if (out->path == NULL) {
        error_set(err, ERR_FILE, 0, 0, "Out of memory while copying file path");
        fclose(fp);
        return false;
    }

    /* Empty files (0 bytes) are valid programs. */
    out->data = malloc(file_size + 1u);
    if (out->data == NULL) {
        error_set(err, ERR_FILE, 0, 0, "Out of memory while reading '%s'", path);
        free(out->path);
        out->path = NULL;
        fclose(fp);
        return false;
    }

    if (file_size > 0) {
        size_t read_bytes = fread(out->data, 1u, file_size, fp);
        if (read_bytes != file_size) {
            error_set(err, ERR_FILE, 0, 0, "Failed while reading '%s'", path);
            source_free(out);
            fclose(fp);
            return false;
        }
    }

    out->data[file_size] = '\0';
    out->length = file_size;

    fclose(fp);
    return true;
}

void source_free(SourceFile *src) {
    if (src == NULL) {
        return;
    }
    free(src->path);
    free(src->data);
    src->path = NULL;
    src->data = NULL;
    src->length = 0;
}
