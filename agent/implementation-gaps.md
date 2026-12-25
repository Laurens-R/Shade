# Implementation gaps

Differences between the draft language specification in `/docs/language` and the compiler, found on 2026-12-19 at commit `76cf76e`. Line numbers refer to that commit. Gaps that have been closed are removed from the tables.

Source:

- **run**: observed by running the lexer and parser on a small example
- **read**: concluded from reading the code, not confirmed by running it

Line numbers in `compiler/parser` are outdated since pass 2 was reworked on 2026-12-19.

## Pointers and the host

The type rules of Q283 to Q301 are built since 2026-12-23, and `create_function` since 2026-12-25. No gaps are known.

## Code generation

| Gap | Location | Source |
|---|---|---|
| A floating-point literal that is too large, such as `f64 a = 1e400;` or `f32 b = 1e300;`, gives no error in the source, although `conversions.md` requires one. The emitter then throws a `compiler_exception`. The valid `f32(1e300)` does the same, although the literal must then get its default type first, and be converted to `inf`. Found on 2026-12-25. | `type_checker::takes_type` | tested |
| An array moved into a small list (at most 4 KiB) is copied through a temporary place, and a `? :` that chooses between two `T[n]` for a `T[]` parameter copies the chosen one. Both are only slower than needed. | `compiler/emit` | read |
| If C++ itself has no memory left while a runtime error is made, the exception ends the process of the host. | `host_call_guard`, `runtime::execute` | read |
| Compiling a function with very many parameters is slow: `split_arguments` looks at all earlier ones again for each parameter. A function with 8000 parameters takes about 15 seconds. Found on 2026-12-25. | `compiler/parser/parsing/function_parser.cpp` | run |
| The size of a program does not count parameters. Millions of functions with about 100 parameters are accepted, and fail while loading. | `bytecode_size` | read |
| The number of steps of an array can overflow if its elements take 0 bytes and have more than one destructor, with a length of about 2^62. No destructor runs then. | `step_function_emitter` | read |

## Lexer

The lexer follows [Lexical structure](../docs/language/lexical-structure.md) since 2026-12-19.

## Declarations

| Gap | Location | Source |
|---|---|---|
| `import` has no parse rule. It gives the error "not supported yet" (Q96). | `compiler/parser/parsing/expression_parser.cpp` | read |
| `length` in a constant expression (array size, default value) gives the error for a name, as in `u64 a = length("abc")` for a field. Constants and `sizeof` are accepted. An array size also does not accept `bool`s and comparisons, such as `i32[5 + true]`. | `compiler/parser/parsing/constant_expression_parser.cpp` | run |
| A local constant of which the value depends on a generic parameter, as in `const u64 s = sizeof(T);` in a generic function, is not a constant, so `u8[s] a;` gives "The value of `s` is not known during compilation.". The body of a generic function is parsed once, and `array_part::fill_in_generics` does not calculate the value of a constant. See [Generic code](../docs/compiler/parser/constants.md#generic-code). | `compiler/parser/parsing/expression_parser.cpp`, `compiler/meta/array_part.cpp` | run |
| A local variable, parameter or field with `ref`, `ptr` or `[]` can refer to an array that only becomes too large when the fields of a later struct are known. This is not reported. | `compiler/parser/parsing/struct_parser.cpp` | read |
| A division by the literal `0`, as in `a / 0`, is not reported. The same holds for an overflow in a calculation with only literals, because the type that it must get is not known yet. | `compiler/meta/type_checker.cpp` | read |

## Expressions and statements

| Gap | Location | Source |
|---|---|---|
| If one of several functions with the same name has an error in its signature, and no other one matches, the call itself gives no error. The function with the error may be the one that was meant, so a call that is also wrong is only reported after that signature is corrected. | `compiler/meta/type_checker.cpp` | run |
| A call to a function that uses a variable of a module before it has its value is not reported, also if that is certain (Q148). Only a direct use in a module-level statement is. This belongs to the later code-checking subsystem. | `compiler/parser/parsing/expression_parser.cpp` | read |
| A local variable with something wrong after its name, as in `i32 x y;`, is not added. Using `x` then gives a second error. A field, a parameter and a variable of a module are kept. | `expression_parser::declare_variable` in `compiler/parser/parsing/expression_parser.cpp` | read |
| `constructor<T>()`, `private destructor()`, a return type after a constructor, and a constructor outside a struct are errors, but with a general message. | `compiler/parser/scanning/range_scanner.cpp` | run |
| The value of a conversion of a floating-point value, such as `i32(1.5)`, and of a zero value, such as `i32()` or `color()`, is not calculated during compilation. `items[i32(1.5)]` is therefore not checked against the bounds, and neither can be used in an array size. A conversion of an integer constant or an enum value is calculated. | `compiler/meta/constant_evaluator.cpp`, `compiler/parser/parsing/constant_expression_parser.cpp` | read |
| If a constant with a value that does not fit is used as an index, as in `const u8 c = 300; func f(i32[3] a) { a[c]; }`, the error is only reported at the constant. The function that uses it is not marked as having an error. Found on 2026-12-24. | `compiler/meta/type_checker` | [Arrays](../docs/language/types/arrays.md#using-an-array) |
| The value of a `? :` is not calculated during compilation. It can be a default value, but not the size in a type, such as `i32[true ? 4 : 5]`, and `items[true ? 9 : 8]` is not checked against the bounds. `(c ? 1 : 2) * 2` next to an `i32` becomes an `i64`, because only a `? :` itself counts as a literal. | `compiler/meta/constant_evaluator.cpp` | read |
| The parser does not know the value of a conversion of a floating-point value or a `? :`, so `i32[n][i32(4.0)]` would get the type `i32[][]` instead of `i32[][4]`. Both give an error in a size after the first one, see `is_unsupported_constant`. A constant is calculated, see [In a new array](../docs/compiler/parser/constants.md#in-a-new-array). | `compiler/parser/parsing/expression_parser.cpp` | run |
| A `foreach` of which the elements must be converted for the variable, as in `foreach (i64 x in numbers)`, is accepted, but the AST does not show the conversion (Q313). | `compiler/analysis/checks/value_type_check.cpp` | run |
| `[]() -> u64 { return sizeof(() -> i64 { return x; }); }` gives the error that `x` is not in the capture list, although the expression in a `sizeof` is not evaluated. Found on 2026-12-25. | `compiler/parser/parsing/expression_parser.cpp` | run |
| The AST has a node type for freeing (`free_statement`), but the specification has no `free`, and nothing uses it | `compiler/ast/ast_node.hpp` | read |
| Generic parameters of a lambda itself, as in `<T>(T a) { }`, are an error, as the specification requires, but with a general message. | `compiler/parser/parsing/expression_parser.cpp` | run |
| In the type of a field, parameter, return value or module variable, only a type can be used in a [`sizeof`](../docs/compiler/parser/expressions.md#size-of-a-type), and no expression. A module variable that hides a type with the same name is not noticed there. In the signature of an instance of a generic function that is used outside generic code, such as `g<none>(a)`, an error in the [calculation of a size](../docs/compiler/parser/type-expressions.md#sizes-with-a-generic-parameter) is logged at the place in the template, and not at the call. Only the error that the size is less than 1 is logged at the call. | `compiler/ast/ast_node.hpp` | read |

## Parser design

Differences between [the parser design](../docs/compiler/parser.md) and the parser, found on 2026-12-19 at commit `d99d198` while that document was written. All of them were found by reading the code, and none was confirmed by running it. Differences that are already listed above are not repeated.

### Pass 1

Closed on 2026-12-19, with tests in `tests/parser/code_map_tests.cpp`. What remains:

| Gap | Location |
|---|---|
| `import` is captured as an ordinary statement. See Q96 in [open-questions.md](open-questions.md). | `compiler/parser/scanning/range_scanner.cpp` |

### Pass 2

| Gap | Location |
|---|---|
| An external function with generic parameters, as in `@external_host func f<T>(T x);`, gives a general error, and also the misleading error that the attribute can only be used for a function in a module: pass 1 sees it as a statement. | `compiler/parser/scanning/parse_methods.cpp` |
| An external function with a body that has `...` and is written as `ref func f(...) { }`, gives a general error instead of the one about the body. | `compiler/parser/scanning/parse_methods.cpp` |

## Backend

| Gap | Location |
|---|---|
| The largest function has only been generated on ARM64. The size of the code on x64 has not been measured. | `tests/runtime/runtime_tests.cpp` |
| The verifier does not check values that only a damaged file could have, such as an opcode that does not exist or a wrong alignment. This is needed when bytecode can be read from a file. | `shared/bytecode/bytecode_verifier.cpp` |
| The time to generate a very large function grows faster than its size: 4,000 checks take about 0.27 s, and 1,000 take 0.026 s (debug build, measured on 2026-12-23). The cause was not investigated. | `backend` |

## Tests

A parser test contains `func f2 () -> i32 { }`, with an empty body. The specification makes this a compile error, and since 2026-12-23 the code analysis reports it. The parser tests do not run the code analysis, so the test still passes. The same holds for other parser tests with a function without a `return`.
