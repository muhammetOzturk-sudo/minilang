#ifndef INTERPRETER_H
#define INTERPRETER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "ast.h"
#include "error.h"

#define INTERPRETER_DEFAULT_MAX_STEPS 1000000ULL

typedef struct {
    unsigned long long max_steps;
    FILE *output;
} InterpreterConfig;

typedef struct {
    unsigned long long steps_executed;
} InterpreterStats;

void interpreter_config_init(InterpreterConfig *config);

bool interpreter_execute(const Program *program,
                         const InterpreterConfig *config,
                         InterpreterStats *stats,
                         Error *err);

#endif