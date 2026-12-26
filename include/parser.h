#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>
#include "ast.h"
#include "error.h"
#include "token.h"

#define PARSER_MAX_NESTING_DEPTH 128
#define PARSER_MAX_OPERATORS 10000

bool parse_tokens(const TokenList *tokens, Program *program, Error *err);

#endif 
