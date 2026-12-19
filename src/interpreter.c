#include "interpreter.h"

#include <math.h>
#include <stdio.h>

#include "environment.h"

typedef struct {
    Environment env;
    unsigned long long max_steps;
    unsigned long long steps;
    FILE *output;
    Error *err;
} Interpreter;

static bool is_truthy(double value) {
    return value != 0.0;
}

static bool charge_step(Interpreter *interp, int line, int column) {
    interp->steps++;
    if (interp->steps > interp->max_steps) {
        error_set(interp->err,
                  ERR_RESOURCE_LIMIT,
                  line,
                  column,
                  "execution step limit (%llu) exceeded.",
                  interp->max_steps);
        return false;
    }
    return true;
}

static bool check_finite(Interpreter *interp, double value, int line, int column) {
    if (!isfinite(value)) {
        error_set(interp->err,
                  ERR_RUNTIME,
                  line,
                  column,
                  "numeric operation produced a non-finite result.");
        return false;
    }
    return true;
}

static void print_number(FILE *out, double value) {
    if (value == 0.0) {
        value = 0.0;
    }
    fprintf(out, "%.15g", value);
}

static bool eval_expr(Interpreter *interp, const Expr *expr, double *out_value);
static bool exec_stmt(Interpreter *interp, const Stmt *stmt);

static bool eval_expr(Interpreter *interp, const Expr *expr, double *out_value) {
    if (!expr || !out_value) {
        error_set(interp->err, ERR_RUNTIME, 0, 0, "invalid expression node.");
        return false;
    }

    switch (expr->type) {
        case EXPR_NUMBER:
            if (!check_finite(interp, expr->as.number, expr->line, expr->column)) {
                return false;
            }
            *out_value = expr->as.number;
            return true;

        case EXPR_VARIABLE:
            return env_get(&interp->env,
                           expr->as.var_name,
                           out_value,
                           expr->line,
                           expr->column,
                           interp->err);

        case EXPR_UNARY: {
            double operand = 0.0;
            if (!eval_expr(interp, expr->as.unary.operand, &operand)) {
                return false;
            }

            double result = 0.0;
            switch (expr->as.unary.op) {
                case UNARY_NEG:
                    result = -operand;
                    break;
                case UNARY_POS:
                    result = +operand;
                    break;
                case UNARY_NOT:
                    result = is_truthy(operand) ? 0.0 : 1.0;
                    break;
                default:
                    error_set(interp->err, ERR_RUNTIME, expr->line, expr->column, "unknown unary operator.");
                    return false;
            }

            if (!check_finite(interp, result, expr->line, expr->column)) {
                return false;
            }
            *out_value = result;
            return true;
        }

        case EXPR_BINARY: {
            BinaryOp op = expr->as.binary.op;

            if (op == BIN_AND) {
                double left = 0.0;
                if (!eval_expr(interp, expr->as.binary.left, &left)) {
                    return false;
                }
                if (!is_truthy(left)) {
                    *out_value = 0.0;
                    return true;
                }
                double right = 0.0;
                if (!eval_expr(interp, expr->as.binary.right, &right)) {
                    return false;
                }
                *out_value = is_truthy(right) ? 1.0 : 0.0;
                return true;
            }

            if (op == BIN_OR) {
                double left = 0.0;
                if (!eval_expr(interp, expr->as.binary.left, &left)) {
                    return false;
                }
                if (is_truthy(left)) {
                    *out_value = 1.0;
                    return true;
                }
                double right = 0.0;
                if (!eval_expr(interp, expr->as.binary.right, &right)) {
                    return false;
                }
                *out_value = is_truthy(right) ? 1.0 : 0.0;
                return true;
            }

            double left = 0.0;
            double right = 0.0;
            if (!eval_expr(interp, expr->as.binary.left, &left)) {
                return false;
            }
            if (!eval_expr(interp, expr->as.binary.right, &right)) {
                return false;
            }

            double result = 0.0;
            switch (op) {
                case BIN_ADD:
                    result = left + right;
                    break;
                case BIN_SUB:
                    result = left - right;
                    break;
                case BIN_MUL:
                    result = left * right;
                    break;
                case BIN_DIV:
                    if (right == 0.0) {
                        error_set(interp->err, ERR_RUNTIME, expr->line, expr->column, "division by zero.");
                        return false;
                    }
                    result = left / right;
                    break;
                case BIN_LT:
                    result = (left < right) ? 1.0 : 0.0;
                    break;
                case BIN_LTE:
                    result = (left <= right) ? 1.0 : 0.0;
                    break;
                case BIN_GT:
                    result = (left > right) ? 1.0 : 0.0;
                    break;
                case BIN_GTE:
                    result = (left >= right) ? 1.0 : 0.0;
                    break;
                case BIN_EQ:
                    result = (left == right) ? 1.0 : 0.0;
                    break;
                case BIN_NEQ:
                    result = (left != right) ? 1.0 : 0.0;
                    break;
                default:
                    error_set(interp->err, ERR_RUNTIME, expr->line, expr->column, "unknown binary operator.");
                    return false;
            }

            if (!check_finite(interp, result, expr->line, expr->column)) {
                return false;
            }
            *out_value = result;
            return true;
        }
    }

    error_set(interp->err, ERR_RUNTIME, expr->line, expr->column, "unknown expression type.");
    return false;
}

static bool exec_block(Interpreter *interp, const Stmt *stmt) {
    if (!env_push_scope(&interp->env, stmt->line, stmt->column, interp->err)) {
        return false;
    }

    bool ok = true;
    for (size_t i = 0; i < stmt->as.block_stmt.count; i++) {
        if (!exec_stmt(interp, stmt->as.block_stmt.statements[i])) {
            ok = false;
            break;
        }
    }

    env_pop_scope(&interp->env);
    return ok;
}

static bool exec_stmt(Interpreter *interp, const Stmt *stmt) {
    if (!stmt) {
        error_set(interp->err, ERR_RUNTIME, 0, 0, "invalid statement node.");
        return false;
    }

    if (!charge_step(interp, stmt->line, stmt->column)) {
        return false;
    }

    switch (stmt->type) {
        case STMT_LET: {
            double init_val = 0.0;
            if (!eval_expr(interp, stmt->as.let_stmt.initializer, &init_val)) {
                return false;
            }
            return env_define(&interp->env,
                              stmt->as.let_stmt.name,
                              init_val,
                              stmt->line,
                              stmt->column,
                              interp->err);
        }

        case STMT_ASSIGN: {
            double val = 0.0;
            if (!eval_expr(interp, stmt->as.assign_stmt.value, &val)) {
                return false;
            }
            return env_assign(&interp->env,
                              stmt->as.assign_stmt.name,
                              val,
                              stmt->line,
                              stmt->column,
                              interp->err);
        }

        case STMT_PRINT: {
            for (size_t i = 0; i < stmt->as.print_stmt.item_count; i++) {
                if (i > 0) {
                    fputc(' ', interp->output);
                }
                const PrintItem *item = &stmt->as.print_stmt.items[i];
                if (item->type == PRINT_STRING) {
                    fputs(item->as.string_value, interp->output);
                } else {
                    double val = 0.0;
                    if (!eval_expr(interp, item->as.expr, &val)) {
                        return false;
                    }
                    print_number(interp->output, val);
                }
            }
            fputc('\n', interp->output);
            return true;
        }

        case STMT_IF: {
            double cond = 0.0;
            if (!eval_expr(interp, stmt->as.if_stmt.condition, &cond)) {
                return false;
            }
            if (is_truthy(cond)) {
                return exec_stmt(interp, stmt->as.if_stmt.then_branch);
            }
            if (stmt->as.if_stmt.else_branch != NULL) {
                return exec_stmt(interp, stmt->as.if_stmt.else_branch);
            }
            return true;
        }

        case STMT_WHILE: {
            while (true) {
                if (!charge_step(interp, stmt->line, stmt->column)) {
                    return false;
                }
                double cond = 0.0;
                if (!eval_expr(interp, stmt->as.while_stmt.condition, &cond)) {
                    return false;
                }
                if (!is_truthy(cond)) {
                    break;
                }
                if (!exec_stmt(interp, stmt->as.while_stmt.body)) {
                    return false;
                }
            }
            return true;
        }

        case STMT_BLOCK:
            return exec_block(interp, stmt);
    }

    error_set(interp->err, ERR_RUNTIME, stmt->line, stmt->column, "unknown statement type.");
    return false;
}

void interpreter_config_init(InterpreterConfig *config) {
    if (!config) {
        return;
    }
    config->max_steps = INTERPRETER_DEFAULT_MAX_STEPS;
    config->output = stdout;
}

bool interpreter_execute(const Program *program,
                         const InterpreterConfig *config,
                         InterpreterStats *stats,
                         Error *err) {
    if (!program || !err) {
        return false;
    }

    Interpreter interp;
    interp.max_steps = (config && config->max_steps > 0)
                           ? config->max_steps
                           : INTERPRETER_DEFAULT_MAX_STEPS;
    interp.steps = 0;
    interp.output = (config && config->output) ? config->output : stdout;
    interp.err = err;

    if (!env_init(&interp.env, err)) {
        if (stats) {
            stats->steps_executed = 0;
        }
        return false;
    }

    bool ok = true;
    for (size_t i = 0; i < program->count; i++) {
        if (!exec_stmt(&interp, program->statements[i])) {
            ok = false;
            break;
        }
    }

    env_free(&interp.env);

    if (stats) {
        stats->steps_executed = interp.steps;
    }
    return ok;
}