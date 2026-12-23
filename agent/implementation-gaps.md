# Implementation gaps

Differences between the draft language specification in `/docs/language` and the compiler, found on 2026-12-19 at commit `76cf76e`. Line numbers refer to that commit. Gaps that have been closed are removed from the tables.

Source:

- **run**: observed by running the lexer and parser on a small example
- **read**: concluded from reading the code, not confirmed by running it

Line numbers in `compiler/parser` are outdated since pass 2 was reworked on 2026-12-19.

## Pointers and the host

The type rules of Q283 to Q301 are built since 2026-12-23. What is left:

| Gap | Location | Source |
|---|---|---|
| Whether an address fits its target is not checked in an assignment, as for every other value: `ptr u8 a := ptr("x");` without `const`, and `ptr ptr i32 a := find();` with the result of a call. This belongs to the later code-checking subsystem. The choice between functions does use these rules. | `type_checker::check_assignment` | read |
| The [host interface](../docs/runtime/host-interface.md) does not exist. It needs the virtual machine, the bytecode and the memory manager, which are not designed yet. | `runtime` | read |

## Lexer

The lexer follows [Lexical structure](../docs/language/lexical-structure.md) since 2026-12-19.

## Literals

| Gap | Location | Source |
|---|---|---|
| A number literal next to an operator gets the type of the other operand, but an initial value, argument or `return` does not use the required type yet. This belongs to the later code-checking subsystem. | `compiler/parser/parsing/expression_parser.cpp` | read |
| `null` is accepted everywhere in an expression. The later code-checking subsystem has to reject it where no type follows from the context, or where the type cannot be null, such as `a = null` and `a <- null` for an `i32`. | `compiler/parser/parsing/expression_parser.cpp` | run |

## Declarations

| Gap | Location | Source |
|---|---|---|
| `import` has no parse rule. It gives the error "not supported yet" (Q96). | `compiler/parser/parsing/expression_parser.cpp` | read |
| `length` in a constant expression (array size, default value) gives the error for a name, as in `u64 a = length("abc")` for a field. Constants and `sizeof` are accepted. An array size also does not accept `bool`s and comparisons, such as `i32[5 + true]`. | `compiler/parser/parsing/constant_expression_parser.cpp` | run |
| A local constant of which the value depends on a generic parameter, as in `const u64 s = sizeof(T);` in a generic function, is not a constant, so `u8[s] a;` gives "The value of `s` is not known during compilation.". The body of a generic function is parsed once, and `array_part::fill_in_generics` does not calculate the value of a constant. See [Generic code](../docs/compiler/parser/constants.md#generic-code). | `compiler/parser/parsing/expression_parser.cpp`, `compiler/meta/array_part.cpp` | run |
| A default value is not checked with the rules for passing an argument to its parameter (Q165): its type is not compared, and `ref i64 x = 5` is accepted. This belongs to the later code-checking subsystem. | `compiler/parser/parsing/function_parser.cpp` | read |
| A local variable, parameter or field with `ref`, `ptr` or `[]` can refer to an array that only becomes too large when the fields of a later struct are known. This is not reported. | `compiler/parser/parsing/struct_parser.cpp` | read |
| A division by the literal `0`, as in `a / 0`, is not reported. The same holds for an overflow in a calculation with only literals, because the type that it must get is not known yet. | `compiler/meta/type_checker.cpp` | read |

## Expressions and statements

| Gap | Location | Source |
|---|---|---|
| The compiler does not check whether the value after `return` fits the return type. This belongs to the later code-checking subsystem. | `compiler/parser/parsing/expression_parser.cpp` | read |
| If one of several functions with the same name has an error in its signature, and no other one matches, the call itself gives no error. The function with the error may be the one that was meant, so a call that is also wrong is only reported after that signature is corrected. | `compiler/meta/type_checker.cpp` | run |
| A call to a function that uses a variable of a module before it has its value is not reported, also if that is certain (Q148). Only a direct use in a module-level statement is. This belongs to the later code-checking subsystem. | `compiler/parser/parsing/expression_parser.cpp` | read |
| A local variable with something wrong after its name, as in `i32 x y;`, is not added. Using `x` then gives a second error. A field, a parameter and a variable of a module are kept. | `expression_parser::declare_variable` in `compiler/parser/parsing/expression_parser.cpp` | read |
| If a struct has only one constructor, the number and types of the values are not checked, as for a function. Only a call without values is. This belongs to the later code-checking subsystem. | `compiler/meta/type_checker.cpp` | read |
| A field without a zero value that a constructor does not assign, or uses too early, is not reported (Q158). This needs the control flow, so it belongs to the later code-checking subsystem. | `compiler/parser/parsing/function_parser.cpp` | read |
| A copy with `=` of a struct with a destructor or an `owned ref` field is not reported. The type of an assigned value is not checked at all yet, which belongs to the later code-checking subsystem. | `compiler/parser/parsing/expression_parser.cpp` | read |
| `constructor<T>()`, `private destructor()`, a return type after a constructor, and a constructor outside a struct are errors, but with a general message. | `compiler/parser/scanning/range_scanner.cpp` | run |
| The value of a conversion of a floating-point value, such as `i32(1.5)`, and of a zero value, such as `i32()` or `color()`, is not calculated during compilation. `items[i32(1.5)]` is therefore not checked against the bounds, and neither can be used in an array size. A conversion of an integer constant or an enum value is calculated. | `compiler/meta/constant_evaluator.cpp`, `compiler/parser/parsing/constant_expression_parser.cpp` | read |
| A floating-point value that is joined to a constant `string`, as in `"a" + 0.5`, is not calculated until code generation exists, because the text must be the same as in the running program (Q250). The `value` of a floating-point argument of an attribute is empty for the same reason. | `compiler/meta/constant_evaluator.cpp` | read |
| The value of a `? :` is not calculated during compilation. It can be a default value, but not the size in a type, such as `i32[true ? 4 : 5]`, and `items[true ? 9 : 8]` is not checked against the bounds. `(c ? 1 : 2) * 2` next to an `i32` becomes an `i64`, because only a `? :` itself counts as a literal. | `compiler/meta/constant_evaluator.cpp` | read |
| The number and types of the arguments of a call, and the type of an index that is not constant, are not checked. These belong to the later code-checking subsystem. | `compiler/parser/parsing/expression_parser.cpp` | read |
| Whether the value after `:=` can be referred to, as in `ref i32 r := 5;`, whether a `const` is moved, and whether a variable is used after a move, is not checked. These belong to the later code-checking subsystem. | `compiler/parser/parsing/expression_parser.cpp` | read |
| A constructor that gives a value to a `const` field more than once is not reported (Q174). This needs the control flow, so it belongs to the later code-checking subsystem. | `compiler/meta/type_checker.cpp` | read |
| Whether an element of an array list can be converted to the type of the elements, as in `i32[] a = { "x" };`, is only checked when choosing between several functions. This belongs to the later code-checking subsystem. | `compiler/parser/parsing/expression_parser.cpp` | read |
| Whether an array can be used where another one is expected, as in `ref node[] a := b;` for an `owned ref node[] b`, is only checked when choosing between several functions (`can_lend`). So is a copy of an array or a struct that cannot be copied, and a different length with `=`. This belongs to the later code-checking subsystem. | `compiler/meta/type_checker.cpp` | read |
| An object from `new` without an owner is only reported in an assignment, a declaration, a field in an initializer list, an element of an array list, and when choosing between several functions. As a statement, before a `.`, as an operand, after `return` and as an argument for the only function with a name, it is not. This belongs to the later code-checking subsystem. | `compiler/meta/type_checker.cpp` | read |
| An enum where a number is expected, or the reverse, is not reported in an assignment, a declaration, an argument or after `return`, as in `i32 a = c;` or `color c = 1;`. Whether a value can be converted there belongs to the later code-checking subsystem. In an operator, a comparison, an explicit conversion, an array size and the value of an enum, it is reported. A conversion to an enum of a value that is not constant must be checked by the generated code, which does not exist yet. | `compiler/meta/type_checker.cpp` | run |
| A list without a name as an argument for which the function has no parameter keeps an unknown type, without an error. The wrong number of arguments must be reported by the later code-checking subsystem. | `compiler/parser/parsing/expression_parser.cpp` | read |
| The parser does not know the value of a conversion of a floating-point value or a `? :`, so `i32[n][i32(4.0)]` would get the type `i32[][]` instead of `i32[][4]`. Both give an error in a size after the first one, see `is_unsupported_constant`. A constant is calculated, see [In a new array](../docs/compiler/parser/constants.md#in-a-new-array). | `compiler/parser/parsing/expression_parser.cpp` | run |
| Whether the variable of a `foreach` fits the elements is checked as little as for every other `=` and `:=`: `foreach (string x in numbers)` and `foreach (ref i32 x in constants)` give no error. This belongs to the later code-checking subsystem. | `compiler/parser/parsing/expression_parser.cpp` | run |
| The AST has a node type for freeing (`free_statement`), but the specification has no `free`, and nothing uses it | `compiler/ast/ast_node.hpp` | read |
| A copy in a capture list of a type that cannot be copied, such as a struct with a destructor or an `owned ref` field, is not reported, the same as for `=`. A lambda that is used after its block has ended, or after a variable that it captured by reference is gone, is not reported either. These belong to the later code-checking subsystem. | `compiler/parser/parsing/lambda_parser.cpp` | run |
| Generic parameters of a lambda itself, as in `<T>(T a) { }`, are an error, as the specification requires, but with a general message. | `compiler/parser/parsing/expression_parser.cpp` | run |
| The code that releases the captured variables of a lambda is not generated, and the release address does not get a value. [Function values](../docs/compiler/function-values.md) describes what must happen, but not which part of the compiler makes that code. | `compiler/emit` | read |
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

## Tests

A parser test contains `func f2 () -> i32 { }`, with an empty body. The specification makes this a compile error, and since 2026-12-23 the code analysis reports it. The parser tests do not run the code analysis, so the test still passes. The same holds for other parser tests with a function without a `return`.
