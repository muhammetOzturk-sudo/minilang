#include "environment.h"

#include <stdlib.h>
#include <string.h>

#define SCOPE_INITIAL_CAP 8u

static char *dup_string(const char *s) {
    if (!s) {
        return NULL;
    }
    size_t len = strlen(s);
    char *copy = (char *)malloc(len + 1u);
    if (!copy) {
        return NULL;
    }
    memcpy(copy, s, len + 1u);
    return copy;
}

static void scope_free(Scope *scope) {
    if (!scope) {
        return;
    }
    for (size_t i = 0; i < scope->count; i++) {
        free(scope->vars[i].name);
    }
    free(scope->vars);
    free(scope);
}

static Variable *scope_find_local(Scope *scope, const char *name) {
    if (!scope || !name) {
        return NULL;
    }
    for (size_t i = 0; i < scope->count; i++) {
        if (strcmp(scope->vars[i].name, name) == 0) {
            return &scope->vars[i];
        }
    }
    return NULL;
}

static Variable *env_find_nearest(const Environment *env, const char *name) {
    if (!env || !name) {
        return NULL;
    }
    for (Scope *s = env->current; s != NULL; s = s->parent) {
        Variable *v = scope_find_local(s, name);
        if (v != NULL) {
            return v;
        }
    }
    return NULL;
}

bool env_init(Environment *env, Error *err) {
    if (!env) {
        return false;
    }
    env->current = NULL;
    return env_push_scope(env, 0, 0, err);
}

void env_free(Environment *env) {
    if (!env) {
        return;
    }
    while (env->current != NULL) {
        env_pop_scope(env);
    }
}

bool env_push_scope(Environment *env, int line, int column, Error *err) {
    if (!env) {
        return false;
    }
    Scope *scope = (Scope *)malloc(sizeof(Scope));
    if (!scope) {
        error_set(err, ERR_RESOURCE_LIMIT, line, column, "memory allocation failed while creating scope.");
        return false;
    }
    scope->vars = NULL;
    scope->count = 0;
    scope->capacity = 0;
    scope->parent = env->current;
    env->current = scope;
    return true;
}

void env_pop_scope(Environment *env) {
    if (!env || !env->current) {
        return;
    }
    Scope *top = env->current;
    env->current = top->parent;
    scope_free(top);
}

bool env_define(Environment *env, const char *name, double value, int line, int column, Error *err) {
    if (!env || !env->current || !name) {
        error_set(err, ERR_RUNTIME, line, column, "invalid environment state during declaration.");
        return false;
    }

    Scope *scope = env->current;
    if (scope_find_local(scope, name) != NULL) {
        error_set(err, ERR_RUNTIME, line, column, "variable '%s' is already declared in this scope.", name);
        return false;
    }

    if (scope->count >= scope->capacity) {
        size_t new_cap = (scope->capacity == 0) ? SCOPE_INITIAL_CAP : scope->capacity * 2u;
        Variable *new_vars = (Variable *)realloc(scope->vars, new_cap * sizeof(Variable));
        if (!new_vars) {
            error_set(err, ERR_RESOURCE_LIMIT, line, column, "memory allocation failed while declaring '%s'.", name);
            return false;
        }
        scope->vars = new_vars;
        scope->capacity = new_cap;
    }

    char *name_copy = dup_string(name);
    if (!name_copy) {
        error_set(err, ERR_RESOURCE_LIMIT, line, column, "memory allocation failed while copying name '%s'.", name);
        return false;
    }

    scope->vars[scope->count].name = name_copy;
    scope->vars[scope->count].value = value;
    scope->count++;
    return true;
}

bool env_assign(Environment *env, const char *name, double value, int line, int column, Error *err) {
    if (!env || !name) {
        error_set(err, ERR_RUNTIME, line, column, "invalid environment state during assignment.");
        return false;
    }

    Variable *var = env_find_nearest(env, name);
    if (!var) {
        error_set(err, ERR_RUNTIME, line, column, "assignment to undeclared variable '%s'.", name);
        return false;
    }

    var->value = value;
    return true;
}

bool env_get(const Environment *env, const char *name, double *out_value, int line, int column, Error *err) {
    if (!env || !name || !out_value) {
        error_set(err, ERR_RUNTIME, line, column, "invalid environment state during variable lookup.");
        return false;
    }

    Variable *var = env_find_nearest(env, name);
    if (!var) {
        error_set(err, ERR_RUNTIME, line, column, "undeclared variable '%s'.", name);
        return false;
    }

    *out_value = var->value;
    return true;
}