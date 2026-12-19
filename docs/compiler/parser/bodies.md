# Bodies

`body_parser::parse_body` processes the constructs of a body in order and gives one AST node for each. It uses `type_key` to choose a parser:

| `type_key` | Parser |
|---|---|
| `statement_type_key` | `expression_parser::parse` |
| `if_type_key` | `conditional_parser::parse_if` |
| `if_else_type_key` | `conditional_parser::parse_if_else` |
| `else_type_key` | `conditional_parser::parse_else` |
| `for_type_key` | `loop_parser::parse_for` |
| `while_type_key` | `loop_parser::parse_while` |

The conditional and loop parsers pass the condition to the expression parser, without the surrounding parentheses. They pass their own body to `parse_body` again, so nesting works to any depth.

A `for` header is divided at each `;` into exactly three expressions: initializer, condition and update. Any other number is an error.

All variables of a function stay in its list `variables`. At the end of a block, and at the end of a `for` statement, the variables that were declared in it get `is_visible = false`. They are then no longer found, and their name can be used again.

## Host

An expression is always part of a module or a function. This *host* determines where names are looked up and where a new variable is added. It is passed as a `host_type` with a pointer to the definition:

| `host_type` | Pointer | Meaning |
|---|---|---|
| `function` | `function_definition *` | Code in a function or method |
| `module` | `module_definition *` | Module-level statements |
| `type` | | Not allowed: a statement cannot be directly in a struct |

A sub-expression has no host of its own: its names are looked up in the function or module of the surrounding expression. Use `parse_sub_expression` for an expression that must have a value, such as a condition. Assignments and declarations are errors there.

The pointer is a `void *`, so the compiler cannot check that it belongs to the `host_type`. The bodies of conditionals and loops receive the host of the surrounding function or module, never their own AST node.
