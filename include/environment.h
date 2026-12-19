#ifndef ENVIRONMENT_H
#define ENVIRONMENT_H

#include <stdbool.h>
#include <stddef.h>

#include "error.h"

typedef struct {
    char *name;
    double value;
} Variable;

typedef struct Scope {
    Variable *vars;
    size_t count;
    size_t capacity;
    struct Scope *parent;
} Scope;

typedef struct {
    Scope *current;
} Environment;

bool env_init(Environment *env, Error *err);
void env_free(Environment *env);

bool env_push_scope(Environment *env, int line, int column, Error *err);
void env_pop_scope(Environment *env);

bool env_define(Environment *env, const char *name, double value, int line, int column, Error *err);
bool env_assign(Environment *env, const char *name, double value, int line, int column, Error *err);
bool env_get(const Environment *env, const char *name, double *out_value, int line, int column, Error *err);

#endif