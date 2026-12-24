# MiniLang Language Guide

## 1. Syntax and Core Constructs
* **Variable declaration:** `let name = expr;`
* **Assignment:** `name = expr;`
* **Conditional:** `if (cond) { ... } else { ... }`
* **Loop:** `while (cond) { ... }`
* **Block:** `{ ... }` (opens a new lexical/block scope)
* **Output:** `print(expr);`
* **Comments & terminators:** Line comments (`// ...`); statements end with `;`.

## 2. Operator Precedence Table (Highest to Lowest)

| Precedence | Operators | Associativity | Description |
| :--- | :--- | :--- | :--- |
| 1 | `( )` | Left-to-right | Grouping |
| 2 | `!`, unary `-` | Right-to-left | Logical NOT, unary minus |
| 3 | `*`, `/` | Left-to-right | Multiplication, division |
| 4 | `+`, `-` | Left-to-right | Addition, subtraction |
| 5 | `<`, `<=`, `>`, `>=` | Left-to-right | Relational comparisons |
| 6 | `==`, `!=` | Left-to-right | Equality / inequality |
| 7 | `&&` | Left-to-right | Logical AND (short-circuit) |
| 8 | `||` | Left-to-right | Logical OR (short-circuit) |
| 9 | `=` | Right-to-left | Assignment |

## 3. Scope and Shadowing
* Every `{ ... }` block introduces a new scope.
* Declaring `let` with an existing name inside an inner block shadows the outer binding; leaving the block restores the outer value (`07_scope_shadowing.ml`).

## 4. `double` Rounding and Comparison Note
* Numeric evaluation uses `double` precision; non-terminating or binary-inexact divisions (e.g., `12 / 5 = 2.4`) can introduce minor rounding differences.
* Test harnesses comparing outputs against `examples/expected/*.out` should apply an epsilon tolerance where appropriate.

## 5. Short-Circuit Evaluation
* In `&&`, the right-hand side is skipped when the left-hand side evaluates to false.
* In `||`, the right-hand side is skipped when the left-hand side evaluates to true (`08_short_circuit.ml`).

## 6. Examples and Error Categories
* **Working examples (`examples/`):** `01_arithmetic.ml` through `08_short_circuit.ml`, with expected outputs under `examples/expected/*.out`.
* **Invalid examples (`examples/errors/`):** `err_lexical.ml`, `err_syntax.ml`, `err_runtime.ml`, `err_resource_limit.ml`; `ERR_FILE` is exercised by passing a non-existent path (e.g., `examples/errors/missing_file.ml`).

## 7. Language Limitations
* No user-defined functions, module/import system, or dynamic arrays/objects.
* Exceeding `SOURCE_MAX_BYTES`, nesting depth, or allocation/token limits triggers `ERR_RESOURCE_LIMIT`.
