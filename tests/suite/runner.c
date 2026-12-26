#include "support.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    const char *selected = argc > 1 ? argv[1] : "all";
    bool all = strcmp(selected, "all") == 0;
    bool lexer = strcmp(selected, "lexer") == 0;
    bool parser = strcmp(selected, "parser") == 0;
    bool interpreter = strcmp(selected, "interpreter") == 0;

    if (argc > 2 || !(all || lexer || parser || interpreter)) {
        fprintf(stderr, "Usage: %s [all|lexer|parser|interpreter]\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (all || lexer) {
        run_lexer_tests();
    }
    if (all || parser) {
        run_parser_tests();
    }
    if (all || interpreter) {
        run_execution_tests();
        run_error_tests();
    }
    return print_summary() == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
