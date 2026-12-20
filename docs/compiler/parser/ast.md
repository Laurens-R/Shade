# AST, errors and ownership

## AST nodes

An `ast_node` has two lists of nodes: *children* and *arguments*. Their meaning depends on `type`:

| `type` | Arguments | Children |
|---|---|---|
| `operation` | | 0: left operand, 1: right operand |
| `assignment` | | 0: variable, 1: value |
| `conversion` | | 0: the value that is converted |
| `constant_value` | | |
| `null_value` | | |
| `variable_definition` | | 0: the assignment of the initial value, if there is one |
| `variable_reference` | | |
| `this_reference` | | |
| `member_access` | | 0: the value that has the field |
| `function_call` | the arguments of the call | 0: the value that has the method, or if `value` is empty, the value that is called. There is no child for a function or method that is called by its name only, or for a constructor. |
| `subscript` | 0: the index | 0: the array or string |
| `conditional`, `conditional_else_if` | 0: condition | the body |
| `conditional_else` | | the body |
| `conditional_expression` | 0: condition, 1: value if true, 2: value if false | |
| `loop_for` | 0: initializer, 1: condition, 2: update | the body |
| `loop_while` | 0: condition | the body |
| `return_statement` | | 1: the value, if there is one |
| `zero_value` | | |
| `empty` | | |

- An operator with a single operand, such as a unary operator or `return`, stores it as the right operand. Child 0 is then a node of type `unknown`.
- `conditional` is an `if` statement and `conditional_expression` is the operator `? :`. Only the second one has a value.
- As in the code map, `conditional_else_if` and `conditional_else` follow the `conditional` node in the same list.
- `empty` represents a statement without content: a single `;`.

The other fields:

| Field | Contents |
|---|---|
| `value` | The text of the literal or operator, or the name of the variable, field or function. For a constructor, the name of the struct. |
| `token` | The token from which the node was made, for the position in an error message |
| `related_type`, `related_type_expression` | The type of a constant, a variable, a field, an element, or the result of a call. `owned_type_expression` keeps the type alive if it is not stored in a definition, such as that of an element. Also that of an operator or conversion. For `ptr(...)`, it has no `type`, see [Explicit conversions](expressions.md#explicit-conversions). Empty for `null_value`, because its type follows from the context. |
| `related_function_definition` | The function or constructor that is called, or the function that is used as a value. For a generic function, this is the [instance](function-instances.md#instances-of-generic-functions). Empty for a call to a value with a function type. |
| `is_unary_operation`, `is_binary_node` | Whether the operator has one operand, and whether children 0 and 1 are a left and a right operand |
| `is_function_value` | For a `function_call`: whether the function itself is used as a value, so that it is not called |
| `node_state` | `compiler_error` if the node could not be parsed completely |

## Errors

| Kind | How it is reported |
|---|---|
| An error in the source code | `context.log_error(line, column, message)`, after which parsing continues where possible |
| An error in the compiler itself | A `compiler_exception` |

- Give the line and column of the token that caused the error. For an instance, `compile_context` changes this to the place of use, see [Errors in an instance](struct-instances.md#errors-in-an-instance).
- A parser that cannot complete a node sets `node_state` to `compiler_error`.
- A rule that does not match is not an error, see [Results](range-parser.md#results).

## Ownership and lifetime

The results of the parser refer to data that is owned by others:

| Owner | Data | Referred to by |
|---|---|---|
| The caller of the parser | the list of tokens | `ast_node::token` and all token positions |
| `parser` | the code map | `related_token_capture` of modules, types and functions |
| `compile_context` | the program structure and the diagnostics | `related_type` and `related_function_definition` of AST nodes |

- The list of tokens and the `parser` must exist for as long as the program structure and the AST are used.
- `first_mapping_pass` clears the code map. Calling it again makes every `related_token_capture` invalid.
- A copy of an `ast_node` shares its children and arguments with the original.
