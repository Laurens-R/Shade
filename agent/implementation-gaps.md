# Implementation gaps

Differences between the draft language specification in `/docs/language` and the compiler, found on 2026-12-19 at commit `76cf76e`. Nothing was changed in the code.

Source:

- **run**: observed by running the lexer and parser on a small example
- **read**: concluded from reading the code, not confirmed by running it

## Lexer

| Gap | Location | Source |
|---|---|---|
| `<<` and `>>` become two tokens, as specified, but the expression parser does not combine them into a shift operator. `<<=` and `>>=` are not supported either | `compiler/parser/symbol_utils.cpp:92` | run (lexer), read (parser) |
| A newline does not end a token. If the next line starts in the first column, the last word of a line and the first word of the next are joined. | `compiler/lexer/lexer.hpp:31`, `compiler/lexer/lexer.cpp:315` | read |
| An unclosed string gives no diagnostic; the specification requires an error for strings and block comments | `compiler/lexer/lexer.cpp` | run |
| Only the exact text `#label` is recognised, and `tests/parser/lexer_tests.cpp:130` covers it; the specification uses `#` followed by a name for compiler directives | `compiler/lexer/lexer.hpp:58` | read |
| `:=`, `:==` and `!==` are not tokens | `compiler/lexer/lexer.hpp:44` | read |
| `x:y` and `a::b` are each one token; the specification makes `:` and `::` separate tokens | `compiler/lexer/lexer.hpp:35` | run |

## Literals

| Gap | Location | Source |
|---|---|---|
| Positive integer literals default to `u64`; the specification requires `i64`, and the type required by the context if there is one | `compiler/parser/symbol_utils.cpp:66` | read |
| `_` is not accepted in decimal and floating-point literals | `shared/utils/cstring.cpp` | read |
| Unknown escape sequences stand for themselves instead of giving an error, and `\x41` and `\u{20AC}` are not supported | `compiler/lexer/lexer.cpp:113` | read |
| Binary literals accept every character that sorts below `1`, because of `<= '1'` | `shared/utils/cstring.cpp:412` | read |

## Declarations

| Gap | Location | Source |
|---|---|---|
| A declaration inside a function is rejected with "Variable not found". The path of the function is used as a module path, so the type is not found. | `compiler/parser/expressionparser.cpp:291` | run |
| All variables of a function are kept in one list; the specification gives each block its own scope | `compiler/parser/expressionparser.cpp` | read |
| Comparisons bind more tightly than `&` `^` `\|`, as in C; the specification has the opposite order | `compiler/parser/expressionparser.cpp` | read |
| The first `*/` ends a block comment; the specification allows nesting | lexer | read |
| Chained comparisons such as `a < b < c` are accepted; the specification makes them an error | `compiler/parser/expressionparser.cpp` | read |
| A declaration without an initial value is rejected with "Unknown token found" | `compiler/parser/expressionparser.cpp:313` | run |
| Types are looked up only in the given module, not in enclosing modules. Primitive types are therefore not found inside a named module. | `compiler/meta/module_definition.cpp:117` | read |
| An unknown return type is not handled: `.value()` is called without a check | `compiler/parser/functionparser.cpp:125` | read |
| Parameters are not searched when a variable name is resolved | `compiler/parser/expressionparser.cpp:213` | read |
| Struct fields are rejected as statements, and `structparser.cpp` is empty | `compiler/parser/parser.cpp:333` | read |
| `add_field` stores the name of the type instead of the name of the field | `compiler/meta/type_definition.cpp:119` | read |
| `add_method` sets the parent path to the module, after which the name validation searches for a type with that path | `compiler/meta/type_definition.cpp:141`, `compiler/parser/functionparser.cpp:37` | read |
| Every module, struct and function also logs "Unexpected token in scope." (observed for functions) | `compiler/parser/parser.cpp:335` | run |
| Module-level statements are collected but not parsed further | `compiler/parser/parser.cpp:341` | read |
| A module that is defined twice throws an exception; the specification allows a module to be opened again | `compiler/meta/program_structure.cpp:42` | read |
| Struct fields are aligned to the size of a machine address by default; the specification requires the layout of C | `compiler/meta/type_definition.cpp` | read |
| A reference has the size of one machine address; the specification requires an address plus a size (128 bits) | `compiler/meta/type_definition.cpp:47` | read |
| `import`, `private`, `enum`, `constructor`, `destructor`, `this` and `length` have no spelling constants or parse rules | `compiler/lang/spelling.hpp` | read |
| Functions are registered by path only, so a second overload replaces the first in the lookup table | `compiler/meta/program_structure.cpp:71` | read |
| The generic parameters of a struct are read before the name; the specification places them after it | `compiler/parser/parse_methods.cpp:30` | read |
| A type accepts at most one `[]` followed by one `[n]`; the specification allows any number and combination | `compiler/parser/parse_methods.cpp` | read |
| `@external_host` and `@external_c`, function types, lambdas and default values of parameters are not parsed | `compiler/parser/parse_methods.cpp` | read |
| Attributes have a parse rule that is never used | `compiler/parser/parse_methods.cpp:19` | read |
| `monomorphize` changes the fields of the generic type instead of the new type | `compiler/meta/type_definition.cpp:193` | read |

## Expressions and statements

| Gap | Location | Source |
|---|---|---|
| `return` is rejected with "Unknown token found" | `compiler/parser/expressionparser.cpp:510` | run |
| `!`, `~`, `?`, `:`, `++`, `--` and compound assignments are not handled as operators, and unary `-` is never marked as unary | `compiler/parser/symbol_utils.cpp:76` | read |
| Initializer lists are not parsed, and the `=` signs inside one would be reported as "Multiple assignments in expression" | `compiler/parser/expressionparser.cpp:383` | read |
| Parentheses appear to cause endless recursion: the sub-expression starts at the same `(`. This includes the condition of an `if`. | `compiler/parser/expressionparser.cpp:495` | read |
| A `for` statement appears to cause an endless loop: the index does not advance past the opening `(` | `compiler/parser/loopparser.cpp:39` | read |
| After a function call only the name is skipped, not the argument list | `compiler/parser/expressionparser.cpp:485` | read |
| `else if` reads the condition under the wrong key | `compiler/parser/conditional_parser.cpp:49` | read |
| Only one `else if` is read; the specification allows any number | `compiler/parser/parser.cpp:45` | read |
| `new` is not a keyword; the AST has nodes for allocating and for freeing, but the specification has no `free` | `compiler/ast/ast_node.hpp` | read |
| `exit` and `sizeof` have an AST node, but no keyword and are not parsed | `compiler/ast/ast_node.hpp` | read |
| `break` and `continue` have AST nodes, but no keywords and are not parsed | `compiler/parser/parser.cpp` | read |
| `foreach` is not parsed, and `in` is not a keyword | `compiler/parser/parser.cpp` | read |
| The bodies of `if`, `else`, `for` and `while` receive an AST node as environment where a function is expected | `compiler/parser/conditional_parser.cpp:31`, `compiler/parser/loopparser.cpp:68` | read |

## Parser design

Differences between [the parser design](../docs/compiler/parser.md) and the parser, found on 2026-12-19 at commit `d99d198` while that document was written. All of them were found by reading the code, and none was confirmed by running it. Differences that are already listed above are not repeated.

### Pass 1

| Gap | Location |
|---|---|
| If no rule matches, the index does not advance, which causes an endless loop. A missing `;` at the end of a body is enough. | `compiler/parser/parser.cpp:27` |
| An empty source causes the same endless loop: `_tokens.size() - 1` wraps around to the largest number | `compiler/parser/parser.cpp:218` |
| After the first statement in a module or struct, the rest of that scope is read as statements. A function after a field or a module variable is therefore not recognised, and a struct there can cause the endless loop. | `compiler/parser/parser.cpp:140`, `compiler/parser/parser.cpp:210` |
| One token is skipped after a `for`, a `while` and a method, because 1 is added to a `range_to_index` that already points past the `}`. Of two methods in a row, the second is not recognised. | `compiler/parser/parser.cpp:84`, `compiler/parser/parser.cpp:101`, `compiler/parser/parser.cpp:136` |
| A block as a statement is not recognised: the rule `raw_scope` is never tried | `compiler/parser/parser.cpp:27` |
| A bracket that is not closed gives no error, and the captured range ends one token past the end | `compiler/parser/range_parser.cpp:248` |
| The text of a string literal is compared like any other token, so strings such as `"}"`, `";"` and `"="` are read as symbols | `compiler/parser/range_parser.cpp:249`, `compiler/parser/expressionparser.cpp:306` |

### Pass 2

| Gap | Location |
|---|---|
| Registering and parsing happen in one walk: a function body is parsed as soon as the function is registered. Code can therefore not use anything that is defined further down. | `compiler/parser/parser.cpp:319` |
| A relative path is compared with the full path of a type or function. Inside a named module, its own types and functions are not found by their short name. | `compiler/meta/module_definition.cpp:127`, `compiler/meta/module_definition.cpp:179` |
| A struct that is defined twice stops the parsing of the rest of the scope | `compiler/parser/parser.cpp:239` |
| `else if` and `else` at module level are not collected, so they are lost | `compiler/parser/parser.cpp:324` |
| Generic parameters and arguments are captured, but not stored or used | `compiler/parser/parse_methods.cpp:31`, `compiler/parser/parse_methods.cpp:38`, `compiler/parser/parse_methods.cpp:81` |
| Parameters are divided at every `,`, including one inside generic arguments | `compiler/parser/functionparser.cpp:83` |
| Two `,` in a row are only detected directly after the `(`. Elsewhere, they give a parameter without a type. | `compiler/parser/functionparser.cpp:84` |

### Expressions

| Gap | Location |
|---|---|
| The name of a declared variable is read one token too late: in `i32 c = 1;`, the variable gets the name `=`. It is accepted because `is_valid_identifier` does not reject symbols. | `compiler/parser/expressionparser.cpp:335`, `compiler/parser/symbol_utils.cpp:9` |
| A sub-expression does not receive the function or module it belongs to, so variables and functions in it are not found | `compiler/parser/expressionparser.cpp:475`, `compiler/parser/expressionparser.cpp:495` |
| The arguments of a call are not separated: each one is parsed up to the end of the list, and the first one includes the `(` | `compiler/parser/expressionparser.cpp:475` |
| `? :` has no node type of its own: `conditional_expression` does not exist, and the tree builder expects the type `conditional`, with the condition as the left child | `compiler/ast/ast_node.hpp:31`, `compiler/parser/expressionparser.cpp:152` |

### Pointers and diagnostics

| Gap | Location |
|---|---|
| Methods are stored in a `std::vector`, while the program structure keeps pointers to them. Adding another method can make those pointers invalid. | `compiler/meta/type_definition.cpp:136`, `compiler/meta/program_structure.cpp:85` |
| AST nodes keep a pointer to the type of a variable inside a `std::vector`. Declaring another variable can make it invalid. | `compiler/parser/expressionparser.cpp:443` |
| Many errors are logged at line 0, column 0 | `compiler/parser/parser.cpp:320`, `compiler/parser/conditional_parser.cpp:24`, `compiler/parser/loopparser.cpp:57` |
| `compiler_exception::what()` always returns an empty text, because the field `message` is never filled | `compiler/exceptions.hpp:29` |

## Tests

A parser test contains `func f2 () -> i32 { }`, with an empty body. The specification makes this a compile error, so the test needs a `return` as soon as the compiler checks for it.

The existing test binary in `cmake-build-debug` gave 89 passed and 1 failed: `function_parser.basic_params`. The binary was not rebuilt, so it may be older than the source. The likely cause is that the test parses the same function twice, which adds the parameters twice.
