# Bodies

`body_parser::parse_body` processes the constructs of a body in order and gives one AST node for each. It uses `type_key` to choose a parser:

| `type_key` | Parser |
|---|---|
| `statement_type_key` | `expression_parser::parse` |
| `if_type_key` | `conditional_parser::parse_if` |
| `if_else_type_key` | `conditional_parser::parse_if_else` |
| `else_type_key` | `conditional_parser::parse_else` |
| `for_type_key` | `loop_parser::parse_for` |
| `foreach_type_key` | `loop_parser::parse_foreach` |
| `while_type_key` | `loop_parser::parse_while` |
| `raw_type_key` | `body_parser::parse_block` |

The conditional and loop parsers pass the condition to the expression parser, without the surrounding parentheses. `expression_parser::parse_condition` converts it to a `bool`, in the same way as the operand of `!`. They pass their own body to `parse_body` again, so nesting works to any depth.

A `for` header is divided at each `;` into exactly three expressions: initializer, condition and update. Any other number is an error.

A construct without a parser gives the error that it is not supported yet.

## Blocks

`parse_block` handles a block that is a statement of its own. It gives a `block` node, with the statements as its children:

```text
{ i32 a; { } }     block
                   ├─ variable_definition "a"
                   └─ block
```

- The node is needed, although the parser already handles the [visibility of the variables](#variables-in-a-block): a later step releases the objects of the block at its end.
- The contents are parsed with `parse_body`, with a `block_scope` and the host from `get_block_host`, as for the body of an `if`.
- `is_in_loop` is passed on, so a `break` in a block stops the loop around it.
- A `{` at the start of a statement always starts a block, and never an initializer list. The [code map](code-map.md) already makes that choice.
- In a struct, a block is an error, as every other construct that is not a member.

## foreach

`loop_parser::parse_foreach` divides the header at the `in` outside brackets. It is an error if there is no `in`, or if nothing comes before or after it. The next steps are done in this order:

1. The array is parsed as a sub-expression. The variable does not exist yet, so its name still has its earlier meaning there.
2. The variable is declared in the block of the `foreach`, in the same way as in every other [declaration](expressions.md#1-declaration-or-assignment). Nothing can follow its name.
3. A list gets its type from the variable, see [Initializer lists](expressions.md#initializer-lists).
4. The type checker gives the type of the elements with [`get_foreach_type`](../type-checker.md#elements-in-a-foreach).
5. The operator follows from the type of the variable: `=` for a plain type, and `:=` for a reference or `var`. With that operator, `get_inferred_type` gives the type of a `var`, and `check_assignment` checks every other type. The value is a `subscript` node with the array and without an index, which is not stored. For a string, a `var` gets its type with `=`, and a declared `ref` or `ptr` is an error, also a `const` one.
6. The body is parsed, also if the header has an error.

```text
foreach (ref i32 x in items) { x = 0; }

loop_foreach
├─ argument: variable_definition "x"        ref i32
├─ argument: variable_reference "items"     i32[]
└─ child:    assignment "="
```

- A later step executes argument 1 once, keeps a temporary array until the loop ends, and reads the length again before each pass. The text of a string is only read at the start.
- The type of the variable tells a later step whether it gets a copy of the element or refers to it.
- The `variable_definition` has no child, but the variable does not get its zero value. A type without a zero value is therefore allowed.
- If the type of the elements is unknown, because it depends on a generic parameter or the array has an error, only the declaration itself is checked. The type of a `var` then remains unknown, without a second error.
- Whether the element fits the type of the variable, and whether it can be copied, belongs to the checks of complete code, as for every other value.

## break and continue

`break;` and `continue;` contain no expression, so `parse_body` handles them itself. They become a `break_statement` and a `continue_statement`, without children. They always belong to the innermost `loop_for`, `loop_foreach` or `loop_while` around them, so the node does not refer to it.

`parse_body` receives `is_in_loop`. The loop parsers pass `true` for their body, and the conditional parsers pass on what they received. The body of a function starts with `false`, and so do the statements of a module.

It is an error if `is_in_loop` is `false`, or if something comes between the keyword and the `;`. Everywhere else, such as in the header of a `for`, both keywords are an unexpected token.

## Variables in a block

All variables of a function stay in its list `variables`. At the end of a block, and at the end of a `for` or `foreach` statement, the variables that were declared in it get `is_visible = false`. They are then no longer found, and their name can be used again. `block_scope` does this for every block.

The same holds for a variable in a block of a module-level statement, such as the body of an `if` or the header of a `for` or `foreach`. It is stored in `variables` of the module, after the [variables of the module itself](definitions.md#variables-of-a-module). `is_in_block` tells them apart: a variable in a block is only found by its name in that block. Functions, other modules and paths such as `m::i` never find it.

A name that is still visible cannot be declared again in a block. At module level, this includes the variables of the same module that are declared before the block. A variable that is declared after the block is not visible yet, just as in a function.

## Host

An expression is always part of a module or a function. This *host* determines where names are looked up and where a new variable is added. It is passed as a `host_type` with a pointer to the definition:

| `host_type` | Pointer | Meaning |
|---|---|---|
| `function` | `function_definition *` | Code in a function or method |
| `module` | `module_definition *` | Module-level statements |
| `module_block` | `module_definition *` | The body of a module-level statement, or the header of a `for` or `foreach` there. A new variable only exists in that block. |
| `type` | | Not allowed: a statement cannot be directly in a struct |

A sub-expression has no host of its own: its names are looked up in the function or module of the surrounding expression. Use `parse_sub_expression` for an expression that must have a value, such as a condition. Assignments and declarations are errors there.

The pointer is a `void *`, so the compiler cannot check that it belongs to the `host_type`. The bodies of conditionals and loops receive the host of the surrounding function or module, never their own AST node. `get_block_host` gives the `host_type` for them.
