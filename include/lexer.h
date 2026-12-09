#ifndef LEXER_H
#define LEXER_H

#include <stdbool.h>

#include "error.h"
#include "source.h"
#include "token.h"

bool lexer_tokenize(const SourceFile *src, TokenList *out_tokens, Error *err);

#endif /* LEXER_H */
