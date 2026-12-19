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
| The size of an array must be a literal; constants and calculations give the error "not supported yet" | `compiler/parser/parsing/typeexpressionparser.cpp` | run |
| `add_variable` adds the size of the new variable to the previous offset, instead of the size of the previous variable, so variables can overlap. It also ignores `ref`, `ptr` and arrays. | `compiler/meta/function_definition.cpp`, `compiler/meta/module_definition.cpp` | read |
| Struct fields give the error "not supported yet", and `structparser.cpp` is empty | `compiler/parser/parsing/definition_parser.cpp` | run |
| `add_field` stores the name of the type instead of the name of the field | `compiler/meta/type_definition.cpp:119` | read |
| Module-level statements are collected but not parsed further | `compiler/parser/parsing/definition_parser.cpp` | read |
| Struct fields are aligned to the size of a machine address by default; the specification requires the layout of C | `compiler/meta/type_definition.cpp` | read |
| A reference has the size of one machine address; the specification requires an address plus a size (128 bits) | `compiler/meta/type_definition.cpp:47` | read |
| `import`, `this` and `length` have no spelling constants or parse rules | `compiler/lang/spelling.hpp` | read |
| Functions are registered by path only, so a second overload replaces the first in the lookup table | `compiler/meta/program_structure.cpp:71` | read |
| A type accepts at most one `[]` followed by one `[n]`; the specification allows any number and combination | `compiler/parser/scanning/parse_methods.cpp` | read |
| Function types and lambdas are not parsed. Default values of parameters give the error "not supported yet". | `compiler/parser/scanning/parse_methods.cpp`, `compiler/parser/parsing/functionparser.cpp` | read |
| `monomorphize` changes the fields of the generic type instead of the new type | `compiler/meta/type_definition.cpp:193` | read |

## Expressions and statements

| Gap | Location | Source |
|---|---|---|
| `return` is rejected with "Unknown token found" | `compiler/parser/parsing/expressionparser.cpp:510` | run |
| `? :`, `++`, `--` and all assignment operators except `=` are not handled | `compiler/parser/parsing/expressionparser.cpp` | read |
| Assigning to a member or an element (`a.b = 1;`, `a[0] = 1;`) gives the error "not supported yet" | `compiler/parser/parsing/expressionparser.cpp` | run |
| The parser does not join a character literal next to a string as the character. The AST only keeps the difference with a number in `ast_node::token->kind`. | `compiler/parser/parsing/expressionparser.cpp` | read |
| Initializer lists are not parsed | `compiler/parser/parsing/expressionparser.cpp` | read |
| `new` is not a keyword; the AST has nodes for allocating and for freeing, but the specification has no `free` | `compiler/ast/ast_node.hpp` | read |
| `exit` and `sizeof` have an AST node, but no keyword and are not parsed | `compiler/ast/ast_node.hpp` | read |
| `break` and `continue` have AST nodes, but no keywords and are not parsed | `compiler/parser/parsing/body_parser.cpp` | read |
| `foreach` is not parsed, and `in` is not a keyword | `compiler/parser/parsing/body_parser.cpp` | read |

## Parser design

Differences between [the parser design](../docs/compiler/parser.md) and the parser, found on 2026-12-19 at commit `d99d198` while that document was written. All of them were found by reading the code, and none was confirmed by running it. Differences that are already listed above are not repeated.

### Pass 1

Closed on 2026-12-19, with tests in `tests/parser/code_map_tests.cpp`. What remains:

| Gap | Location |
|---|---|
| `import` is captured as an ordinary statement. See Q96 in [open-questions.md](open-questions.md). | `compiler/parser/scanning/range_scanner.cpp` |
| Function types, and more than one array part, are not captured in a type expression. See Q97. | `compiler/parser/scanning/parse_methods.cpp` |

### Pass 2

| Gap | Location |
|---|---|
| Attributes, enums, constructors, destructors and external functions are in the code map, but pass 2 reports them as "not supported yet". `foreach` and blocks in a function give the same error. `private` is ignored without an error. | `compiler/parser/parsing/definition_parser.cpp`, `compiler/parser/parsing/body_parser.cpp` |
| Generic parameters and arguments are captured, but not stored or used | `compiler/parser/scanning/parse_methods.cpp:31`, `compiler/parser/scanning/parse_methods.cpp:38`, `compiler/parser/scanning/parse_methods.cpp:81` |

### Expressions

| Gap | Location |
|---|---|
| `? :` has no node type of its own: `conditional_expression` does not exist, and the tree builder expects the type `conditional`, with the condition as the left child | `compiler/ast/ast_node.hpp:31`, `compiler/parser/parsing/expressionparser.cpp:152` |

## Tests

`function_parser.DISABLED_return_statement` describes the AST of `return` according to the design. Enable it when the parser supports `return`. Until then, `basic_return` and `basic_params` only check the signature, because their body gives an error node.

A parser test contains `func f2 () -> i32 { }`, with an empty body. The specification makes this a compile error, so the test needs a `return` as soon as the compiler checks for it.
