# Implementation gaps

Differences between the draft language specification in `/docs/language` and the compiler, found on 2026-12-19 at commit `76cf76e`. Line numbers refer to that commit. Gaps that have been closed are removed from the tables.

Source:

- **run**: observed by running the lexer and parser on a small example
- **read**: concluded from reading the code, not confirmed by running it

Line numbers in `compiler/parser` are outdated since pass 2 was reworked on 2026-12-19.

## Lexer

The lexer follows [Lexical structure](../docs/language/lexical-structure.md) since 2026-12-19.

## Literals

| Gap | Location | Source |
|---|---|---|
| A number literal always gets its default type; the type that the context requires is not used yet | `compiler/parser/parsing/symbol_utils.cpp` | read |
| `null` is accepted everywhere in an expression. The type checker has to reject it where no type follows from the context, or where the type cannot be null. | `compiler/parser/parsing/expressionparser.cpp` | run |

## Declarations

| Gap | Location | Source |
|---|---|---|
| Declarations with `:=`, `<-` or `var` are rejected | `compiler/parser/parsing/expressionparser.cpp` | read |
| Struct fields give the error "not supported yet", and `structparser.cpp` is empty | `compiler/parser/parsing/definition_parser.cpp` | run |
| When struct fields are parsed: call `calculate_offsets` on every struct after the fields of all structs are known. A struct can be used as a field before its own fields are added, and the offsets after it are then outdated. | `compiler/parser/parsing/definition_parser.cpp` | read |
| Module-level statements are collected but not parsed further | `compiler/parser/parsing/definition_parser.cpp` | read |
| `import`, `this` and `length` have no parse rules | `compiler/parser/parsing/expressionparser.cpp` | read |
| Functions are registered by path only, so a second overload replaces the first in the lookup table | `compiler/meta/program_structure.cpp:71` | read |
| Lambdas are not parsed, and a variable with a function type cannot be called yet | `compiler/parser/parsing/expressionparser.cpp` | read |
| Names in a constant expression (array size, default value) give the error "not supported yet": constants, enum values and `sizeof`. The parser does not know module variables and enums before the types are parsed. An array size also does not accept `bool`s and comparisons, such as `i32[5 + true]`. | `compiler/parser/parsing/constant_expression_parser.cpp` | run |
| Structs with the same name and a different number of generic parameters give the error "Struct with name already exists" | `compiler/parser/parsing/definition_parser.cpp` | read |
| The type of a default value is not compared with the type of the parameter. This is a task for the type checker. | `compiler/parser/parsing/functionparser.cpp` | read |
| The check for an array that is too large uses the size of a struct at that moment. `get_size` throws an exception if the struct gets more fields later. | `compiler/meta/type_expression.cpp` | read |
| `monomorphize` receives types without modifiers, so `box<ref i32>` cannot be made. It also does not fill in the arguments in the signatures of methods, in `generic_arguments` such as `box<T>`, or in function types. Nothing calls it yet, so the size of `box<i32>` is that of the generic `box`. | `compiler/meta/type_definition.cpp` | read |
| The integer type of an enum is not stored, so the size of every enum is that of the default, `i32` | `compiler/meta/type_definition.cpp` | read |

## Expressions and statements

| Gap | Location | Source |
|---|---|---|
| `return` is rejected with "Unknown token found" | `compiler/parser/parsing/expressionparser.cpp:510` | run |
| `? :`, `++`, `--` and all assignment operators except `=` are not handled | `compiler/parser/parsing/expressionparser.cpp` | read |
| Assigning to a member or an element (`a.b = 1;`, `a[0] = 1;`) gives the error "not supported yet" | `compiler/parser/parsing/expressionparser.cpp` | run |
| The parser does not join a character literal next to a string as the character. The AST only keeps the difference with a number in `ast_node::token->kind`. | `compiler/parser/parsing/expressionparser.cpp` | read |
| Initializer lists are not parsed | `compiler/parser/parsing/expressionparser.cpp` | read |
| `new` is not parsed; the AST has nodes for allocating and for freeing, but the specification has no `free` | `compiler/ast/ast_node.hpp` | read |
| `exit` and `sizeof` have an AST node, but are not parsed | `compiler/ast/ast_node.hpp` | read |
| `break` and `continue` have AST nodes, but are not parsed | `compiler/parser/parsing/body_parser.cpp` | read |
| `foreach` is not parsed | `compiler/parser/parsing/body_parser.cpp` | read |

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
| Attributes, enums, constructors, destructors and external functions are in the code map, but pass 2 reports them as "not supported yet". `foreach` and blocks in a function give the same error. `private` is ignored without an error. | `compiler/parser/parsing/definition_parser.cpp`, `compiler/parser/parsing/body_parser.cpp` |
| Calls with written generic arguments, such as `max<u8>(1, 2)`, are not parsed | `compiler/parser/parsing/expressionparser.cpp` |

### Expressions

| Gap | Location |
|---|---|
| `? :` has no node type of its own: `conditional_expression` does not exist, and the tree builder expects the type `conditional`, with the condition as the left child | `compiler/ast/ast_node.hpp:31`, `compiler/parser/parsing/expressionparser.cpp:152` |

## Tests

`function_parser.DISABLED_return_statement` describes the AST of `return` according to the design. Enable it when the parser supports `return`. Until then, `basic_return` and `basic_params` only check the signature, because their body gives an error node.

A parser test contains `func f2 () -> i32 { }`, with an empty body. The specification makes this a compile error, so the test needs a `return` as soon as the compiler checks for it.
