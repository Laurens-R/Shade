# Implementation gaps

Differences between the draft language specification in `/docs/language` and the compiler, found on 2026-12-19 at commit `76cf76e`. Line numbers refer to that commit. Gaps that have been closed are removed from the tables.

Source:

- **run**: observed by running the lexer and parser on a small example
- **read**: concluded from reading the code, not confirmed by running it

Line numbers in `compiler/frontend/parser` are outdated since pass 2 was reworked on 2026-12-19.

## Pointers and the host

The type rules of Q283 to Q301 are built since 2026-12-23, and `create_function` since 2026-12-25. No gaps are known.

## Code generation

| Gap | Location | Source |
|---|---|---|
| [SIMD types](../docs/language/types/simd.md) do not exist yet. Only steps 1 to 4 of the order of building are done: the alignment of 16, the machine layer, the bytecode and the lowering. Designed on 2027-01-01, see [SIMD](../docs/compiler/code-generation/simd.md). | all subsystems | read |
| An array moved into a small list (at most 4 KiB) is copied through a temporary place, and a `? :` that chooses between two `T[n]` for a `T[]` parameter copies the chosen one. Both are only slower than needed. | `compiler/frontend/emit` | read |
| If C++ itself has no memory left while a runtime error is made, the exception ends the process of the host. | `host_call_guard`, `runtime::execute` | read |
| Compiling a function with very many parameters is slow: `split_arguments` looks at all earlier ones again for each parameter. A function with 8000 parameters takes about 15 seconds. Found on 2026-12-25. | `compiler/frontend/parser/parsing/function_parser.cpp` | run |
| The size of a program does not count parameters. Millions of functions with about 100 parameters are accepted, and fail while loading. | `bytecode_size` | read |
| The number of steps of an array can overflow if its elements take 0 bytes and have more than one destructor, with a length of about 2^62. No destructor runs then. | `step_function_emitter` | read |

## Lexer

The lexer follows [Lexical structure](../docs/language/lexical-structure.md) since 2026-12-19.

## Declarations

| Gap | Location | Source |
|---|---|---|
| `length` in a constant expression (array size, default value) gives the error for a name, as in `u64 a = length("abc")` for a field. Constants and `sizeof` are accepted. An array size also does not accept `bool`s and comparisons, such as `i32[5 + true]`. | `compiler/frontend/parser/parsing/constant_expression_parser.cpp` | run |
| A local variable, parameter or field with `ref`, `ptr` or `[]` can refer to an array that only becomes too large when the fields of a later struct are known. This is not reported. | `compiler/frontend/parser/parsing/struct_parser.cpp` | read |

## Expressions and statements

| Gap | Location | Source |
|---|---|---|
| A new array of a known size, such as `owned node[] b := node[5];`, runs the constructor of `node`, but a module variable that this constructor uses before its declaration is not reported, although `node a;` is. For `node[n]` there must be no error, because `n` can be 0; `creates_elements` is also true for that one. Not confirmed by a test. Found on 2026-12-26. | `compiler/frontend/analysis/checks/module_variable_check.cpp` | read |
| If one of several functions with the same name has an error in its signature, and no other one matches, the call itself gives no error. The function with the error may be the one that was meant, so a call that is also wrong is only reported after that signature is corrected. | `compiler/frontend/meta/type_checker.cpp` | run |
| A local variable with something wrong after its name, as in `i32 x y;`, is not added. Using `x` then gives a second error. A field, a parameter and a variable of a module are kept. | `expression_parser::declare_variable` in `compiler/frontend/parser/parsing/expression_parser.cpp` | read |
| `constructor<T>()`, `private destructor()`, a return type after a constructor, and a constructor outside a struct are errors, but with a general message. | `compiler/frontend/parser/scanning/range_scanner.cpp` | run |
| The value of a conversion of a floating-point value, such as `i32(1.5)`, and of a zero value, such as `i32()` or `color()`, is not calculated during compilation. `items[i32(1.5)]` is therefore not checked against the bounds, and neither can be used in an array size. A conversion of an integer constant or an enum value is calculated. | `compiler/frontend/meta/constant_evaluator.cpp`, `compiler/frontend/parser/parsing/constant_expression_parser.cpp` | read |
| If a constant with a value that does not fit is used as an index, as in `const u8 c = 300; func f(i32[3] a) { a[c]; }`, the error is only reported at the constant. The function that uses it is not marked as having an error. Found on 2026-12-24. | `compiler/frontend/meta/type_checker` | [Arrays](../docs/language/types/arrays.md#using-an-array) |
| The value of a `? :` is not calculated during compilation. It can be a default value, but not the size in a type, such as `i32[true ? 4 : 5]`, and `items[true ? 9 : 8]` is not checked against the bounds. | `compiler/frontend/meta/constant_evaluator.cpp` | run on 2026-12-25 |
| The parser does not know the value of a conversion of a floating-point value or a `? :`, so `i32[n][i32(4.0)]` would get the type `i32[][]` instead of `i32[][4]`. Both give an error in a size after the first one, see `is_unsupported_constant`. A constant is calculated, see [In a new array](../docs/compiler/parser/constants.md#in-a-new-array). | `compiler/frontend/parser/parsing/expression_parser.cpp` | run |
| A `foreach` of which the elements must be converted for the variable, as in `foreach (i64 x in numbers)`, is accepted, but the AST does not show the conversion (Q313). | `compiler/frontend/analysis/checks/value_type_check.cpp` | run |
| `[]() -> u64 { return sizeof(() -> i64 { return x; }); }` gives the error that `x` is not in the capture list, although the expression in a `sizeof` is not evaluated. Found on 2026-12-25. | `compiler/frontend/parser/parsing/expression_parser.cpp` | run |
| The AST has a node type for freeing (`free_statement`), but the specification has no `free`, and nothing uses it | `compiler/frontend/ast/ast_node.hpp` | read |
| Generic parameters of a lambda itself, as in `<T>(T a) { }`, are an error, as the specification requires, but with a general message. | `compiler/frontend/parser/parsing/expression_parser.cpp` | run |
| In the type of a field, parameter, return value or module variable, only a type can be used in a [`sizeof`](../docs/compiler/parser/expressions.md#size-of-a-type), and no expression. A module variable that hides a type with the same name is not noticed there. In the signature of an instance of a generic function that is used outside generic code, such as `g<none>(a)`, an error in the [calculation of a size](../docs/compiler/parser/type-expressions.md#sizes-with-a-generic-parameter) is logged at the place in the template, and not at the call. Only the error that the size is less than 1 is logged at the call. | `compiler/frontend/ast/ast_node.hpp` | read |

## Parser design

Differences between [the parser design](../docs/compiler/parser.md) and the parser, found on 2026-12-19 at commit `d99d198` while that document was written. All of them were found by reading the code, and none was confirmed by running it. Differences that are already listed above are not repeated.

### Pass 1

Closed on 2026-12-19, with tests in `tests/parser/code_map_tests.cpp`.

### Pass 2

| Gap | Location |
|---|---|
| An external function with generic parameters, as in `@external_host func f<T>(T x);`, gives a general error, and also the misleading error that the attribute can only be used for a function in a module: pass 1 sees it as a statement. | `compiler/frontend/parser/scanning/parse_methods.cpp` |
| An external function with a body that has `...` and is written as `ref func f(...) { }`, gives a general error instead of the one about the body. | `compiler/frontend/parser/scanning/parse_methods.cpp` |

## Backend

| Gap | Location |
|---|---|
| The largest function has only been generated on ARM64. The size of the code on x64 has not been measured. | `tests/runtime/runtime_tests.cpp` |
| The time to generate a very large function grows faster than its size: 4,000 checks take about 0.27 s, and 1,000 take 0.026 s (debug build, measured on 2026-12-23). The cause was not investigated. | `backend` |

## Command

| Gap | Location | Source |
|---|---|---|
| If `--compile` is stopped halfway, for example with Ctrl+C, a folder `.shade-…` stays next to the path. The path itself is not changed. Found on 2026-12-26. | `cli/temporary_folder.cpp` | run |
| If the disk is full, `--out` and the dump options leave an existing file empty or incomplete, with an error. `--compile` keeps the old file. | `cli/dump_writer.cpp` | run |

## Tests

A parser test contains `func f2 () -> i32 { }`, with an empty body. The specification makes this a compile error, and since 2026-12-23 the code analysis reports it. The parser tests do not run the code analysis, so the test still passes. The same holds for other parser tests with a function without a `return`.

No test reaches exit code 3 of the `shade` command, for a part of the language that is not supported yet or a mistake in Shade itself. The old test used `f64 a = 1e400;`, which has been a compile error since 2026-12-25, and no other source is known that gives it.
