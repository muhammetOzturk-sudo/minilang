# MiniLang

MiniLang is a command-line interpreter for a small programming language, written in C11 without parser generators or external libraries. It reads a `.ml` source file, converts it to tokens, builds an abstract syntax tree (AST) and executes the program only if the whole file is syntactically valid.

The language is described in the [Language Guide](docs/language_guide.md).

## Requirements

- GCC, or Clang available as `gcc`
- GNU Make

## Build

Run all commands from the repository root.

```sh
make
```

The executable is created at `build/minilang`. To remove all build files:

```sh
make clean
```

## Run

```sh
./build/minilang [options] <source.ml>
```

| Option | Description |
| --- | --- |
| `--tokens` | Print the tokens without executing the program |
| `--ast` | Print the AST without executing the program |
| `--check` | Check lexical and syntactic validity without executing the program |
| `--max-steps N` | Set the maximum number of execution steps (default: 1000000) |
| `--help`, `-h` | Print the usage message |

Only one of `--tokens`, `--ast` and `--check` can be used at a time. The exit status is `0` on success and nonzero on error. Errors in the source code are reported with the file name, line, column and error category.

Examples:

```sh
./build/minilang examples/03_factorial.ml
./build/minilang --ast examples/01_arithmetic.ml
./build/minilang --check examples/errors/err_syntax.ml
./build/minilang --max-steps 5000 examples/04_fibonacci.ml
```

Expected outputs of the example programs are in `examples/expected/`.

## Test

```sh
make test
```

This builds the interpreter and the test runner, then runs all 58 automated tests.

| Suite | IDs | Tests |
| --- | --- | --- |
| Lexical | `LEX-01` to `LEX-12` | 12 |
| Parser and AST | `AST-01` to `AST-18` | 18 |
| Correct execution | `RUN-01` to `RUN-14` | 14 |
| Errors and limits | `ERR-01` to `ERR-14` | 14 |

Each test prints its ID, purpose, expected result, actual result and `PASS` or `FAIL`. A summary per suite follows at the end:

```text
[PASS] AST-01  Multiplication binds tighter than addition
       Expected: (let a (+ 2 (* 3 4)))
       Actual:   (let a (+ 2 (* 3 4)))
```

The command fails if any test fails.
