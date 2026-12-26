# AST, errors and ownership

## AST nodes

An `ast_node` has two lists of nodes: *children* and *arguments*. Their meaning depends on `type`:

| `type` | Arguments | Children |
|---|---|---|
| `operation` | | 0: left operand, 1: right operand |
| `alloc` | | 0: the struct value that is created in its own memory: a `function_call` to a constructor, an `initializer_list` or a `zero_value`. See [Objects with their own memory](expressions.md#objects-with-their-own-memory). |
| `array_alloc` | the size of each dimension that is created, in the order of the source, see [New arrays](expressions.md#new-arrays) | |
| `array_list` | the value of each element, in the order of the source | |
| `assignment` | | 0: variable, 1: value |
| `block` | | the body |
| `break_statement`, `continue_statement` | | |
| `conversion` | | 0: the value that is converted |
| `move` | | 0: the value that is moved. Only used for an argument, see [Moved arguments](expressions.md#moved-arguments). |
| `constant_value` | | |
| `enum_value` | | |
| `increment` | | 0: the variable, field or element that changes. Used for `++` and `--`, see [Increment and decrement](expressions.md#increment-and-decrement). |
| `initializer_list` | an `assignment` for each field in the list, in the order of the source | |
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
| `lambda` | an `assignment` for each captured variable, see [Lambdas](lambdas.md#ast) | |
| `substring` | | 0: the string, 1: the start, 2: the number of characters |
| `byte_length` | | 0: the string |
| `length_of_statement` | | 0: the array or string |
| `loop_for` | 0: initializer, 1: condition, 2: update | the body |
| `loop_foreach` | 0: the `variable_definition` of the variable, 1: the array | the body |
| `loop_while` | 0: condition | the body |
| `return_statement` | | 1: the value, if there is one |
| `exit_statement` | | 1: the exit code, if there is one |
| `sizeof_statement` | | |
| `zero_value` | | |
| `empty` | | |

- An operator with a single operand, such as a unary operator, `return` or `exit`, stores it as the right operand. Child 0 is then a node of type `unknown`.
- `conditional` is an `if` statement and `conditional_expression` is the operator `? :`. Only the second one has a value. Its type is empty if neither branch has one, see [Conditional expressions](expressions.md#conditional-expressions).
- As in the code map, `conditional_else_if` and `conditional_else` follow the `conditional` node in the same list.
- In an `initializer_list`, child 0 of each `assignment` is a `variable_reference` with the name and type of the field. A field that is left out is not in the AST: a later step uses its default value.
- The `value` of an `assignment` is its operator: `=`, `:=`, `<-` or a compound one such as `+=`. See [Expressions](expressions.md#1-declaration-or-assignment).
- `empty` represents a statement without content: a single `;`.
- An `enum_value` has the name, such as `red`, as its `value`, and the enum as its type. The value itself is in `enum_entries` of the enum, see [Enum values](expressions.md#enum-values).

The other fields:

| Field | Contents |
|---|---|
| `value` | The text of the literal or operator, or the name of the variable, field or function. For a constructor or an `initializer_list`, the name of the struct. For an `array_alloc`, the name of the type before the first `[`. For an `alloc`, `new`. |
| `token` | The token from which the node was made, for the position in an error message |
| `related_type`, `related_type_expression` | The type of a constant, a variable, a field, an element, or the result of a call. `owned_type_expression` keeps the type alive if it is not stored in a definition, such as that of an element. Also that of an operator, conversion, `move`, `initializer_list`, `array_list`, `array_alloc` or `alloc`, which is an `owned ref`. For a [compound assignment](expressions.md#compound-operators), the type of the calculation; every other assignment has none. For `ptr(...)`, it has no `type`, see [Explicit conversions](expressions.md#explicit-conversions). Empty for `null_value`, because its type follows from the context. |
| `variable` | Only for a `variable_reference`, `variable_definition` or `member_access`: a `variable_identity`, which tells whether it is a parameter, a local variable, a field or a variable of a module, and its index in the list of its owner. The name is not enough, because two blocks after each other can both have an `x`. Something that a lambda has captured is a field. The kind is `none` if the variable is not known, such as a member of a generic parameter. |
| `constant_value` | Only for a `variable_reference` to a [constant](constants.md#what-is-stored): the node of its initial value, shared with `variable_expression` of the variable |
| `text_length` | Only for a `+` that joins [constants](../type-checker.md#constant-strings): the number of bytes of the text |
| `integer_bits` | Only for an integer calculation with a [known value](../type-checker.md#calculations-that-do-not-fit): the bits of that value in its own type |
| `depends_on_generic` | Only for a `variable_reference` with a `constant_value`: whether that value is only known when the [generic arguments](constants.md#generic-code) are |
| `related_function_definition` | The function or constructor that is called, or the function that is used as a value. If that is an external function, it is the [function around it](../code-generation/functions-as-values.md#external-functions). For a `lambda`, its method. For a generic function, this is the [instance](function-instances.md#instances-of-generic-functions). Empty for a call to a value with a function type. |
| `is_unary_operation`, `is_binary_node` | Whether the operator has one operand, and whether children 0 and 1 are a left and a right operand |
| `is_postfix` | For an `increment`: whether the operator comes after the operand, so that the value of the node is the old one |
| `measured_type` | For a `sizeof_statement`: the type of which the size is asked, see [Size of a type](expressions.md#size-of-a-type) |
| `is_function_value` | For a `function_call`: whether the function itself is used as a value, so that it is not called |
| `node_state` | `compiler_error` if the node could not be parsed completely |

## AST as text

`ast_printer` in `compiler/frontend/ast` writes the program structure with all AST nodes as text, for tests and for finding errors. The command does this with [`--dump-ast`](../../runtime/loading-and-running.md#options). There is no step that reads this text.

```shade
struct point { i32 x; i32 y = 1; }

func largest(i32 a, i32 b) -> i32 {
    if (a > b) { return a; }
    return b;
}

i64 c = largest(1, 2);
```

```text
files:
  0: "main.shade"

global module
  variable 0: i64 c
  variable_definition "c": i64, module variable 0 at 0:8:5
    assignment "=" at 0:8:7
      variable_reference "c": i64, module variable 0 at 0:8:5
      conversion: i64 at 0:8:9
        function_call "largest": i32, calls largest(i32, i32) at 0:8:9
          argument 0: constant_value "1": i32 at 0:8:17
          argument 1: constant_value "2": i32 at 0:8:20

struct point
  field 0: i32 x
  field 1: i32 y
    constant_value "1": i32 at 0:1:31

function largest(i32 a, i32 b) -> i32
  conditional at 0:4:5
    argument 0: operation ">": bool at 0:4:11
      variable_reference "a": i32, parameter 0 at 0:4:9
      variable_reference "b": i32, parameter 1 at 0:4:13
    return_statement "return" at 0:4:18
      variable_reference "a": i32, parameter 0 at 0:4:25
  return_statement "return" at 0:5:5
    variable_reference "b": i32, parameter 1 at 0:5:12
```

The order is: the files, the global module, the other modules, all structs and enums, and all functions and methods. Everything has its full path, such as `function std::io::read()`. The types that are built in are left out.

One line for each node:

- the `type` of the node, followed by its `value` between quotation marks, if it has one. Special characters in it are written as in the source, such as `\n`.
- after a `:`, the type of the value, if it is known
- after a `,`, everything else that is set: the variable, such as `parameter 0`, `local variable 1`, `field 2` or `module variable 0`; `calls` with the function and its parameter types, or `function value`; `postfix`; `constant`; `depends on a generic argument`; `known value` with the integer; `measures` with the type of a `sizeof`; and `error` for `compiler_error`
- after `at`, the file, line and column of its token, as in the [notation of the bytecode](../code-generation/bytecode.md#notation), which has no column

The arguments of a node come first, each with its number, and then its children. The empty left operand of an operator with one operand is left out. A field with a default value is followed by that value, and a parameter by a line such as `default value of parameter 1:` below the function.

After the name of a definition, its marks follow in the same way: `private`, `external`, `template` for generic code, `generated`, `not used` for a function of an instance without a body, and `error` for `has_errors`. The text of an enum has the value of each name. An instance has its arguments in its name, such as `struct box<i32>`.

## Errors

| Kind | How it is reported |
|---|---|
| An error in the source code | `context.log_error(line, column, message)`, after which parsing continues where possible |
| An error in the compiler itself | A `compiler_exception` |

- Give the line and column of the token that caused the error. For an instance, `compile_context` changes this to the place of use, see [Errors in an instance](struct-instances.md#errors-in-an-instance).
- A parser that cannot complete a node sets `node_state` to `compiler_error`.
- A rule that does not match is not an error, see [Results](range-parser.md#results).

### Definitions with an error

Every definition has `has_errors`. If it is `true`, at least one error has been logged for that definition, so a later step can skip it and must not report on it again. If it is `false`, everything in the definition could be parsed, and no AST node in it has `compiler_error`.

| Definition | `has_errors` covers |
|---|---|
| `function_definition` | Its name, signature and body, with everything in them. Also a conflict with another definition. |
| `function_argument` | The type, the name and the default value |
| `type_definition` | Its name, generic parameters, fields and size. Each method has its own mark. |
| `module_definition` | Its name and visibility, and its module-level statements, including the variables that they declare. The structs, functions and modules in it have their own marks. |
| `variable_definition` | The declaration of a field, local variable or variable of a module, including its initial or default value |

`error_marker` sets the marks from the positions of the errors, so a new error is included automatically:

- Every error marks the innermost function, struct or module around its position. This includes the errors of the lexer and pass 1, such as a `$` that is skipped, which would otherwise not be visible in the result.
- It also marks the parameter, field or variable of that definition of which the declaration contains the position. The declaration starts at the type, and ends before the token at `declaration_end_token_index`.
- A definition that is not registered, such as a struct with an invalid name, has no mark. Its errors mark the definition around it, because something is missing there.
- An error in an [instance](struct-instances.md#errors-in-an-instance) marks the code at the place of use, where it is reported, and the instance itself. For this, `diagnostic` stores the instance and the position in the generic code. An error of the [code analysis](../code-analysis.md#errors) only marks the instance.
- If a variable of a module has the name of a function, the error is reported at the function, but `definition_parser` marks the variable and its module as well: the type of the variable is unknown then.
- An instance takes over the marks of its template.
- Other code that uses a definition with an error is not marked for that reason.

The marks are set after all bodies have been parsed, and again after those of the instances. The body of an instance is not parsed if its template has an error, and an error in the body of an instance must mark the code that uses it.

`has_errors` tells that something is wrong. What is wrong follows from `is_valid` of a type, `is_signature_valid` of a function and `node_state` of an AST node. An `if` or loop does not have `compiler_error` if only a statement in its body is wrong.

A type can be unknown in a field, parameter or variable without a mark in two cases:

- An instance that is not created because of the [limits](struct-instances.md#limits). The struct or function that needs it is marked, but the field, parameter or variable may not be.
- A variable that is declared with `var` in a template, if its type depends on a generic parameter. It is known in each instance. The [code analysis](../code-analysis.md#which-code) also checks templates, but gives no error about an unknown type. Code generation skips them.

## Ownership and lifetime

The results of the parser refer to data that is owned by others:

| Owner | Data | Referred to by |
|---|---|---|
| The caller of the parser | the list of tokens | `ast_node::token` and all token positions |
| `parser` | the code map | `related_token_capture` of modules, types and functions |
| `compile_context` | the program structure and the diagnostics | `related_type` and `related_function_definition` of AST nodes |

- The list of tokens and the `parser` must exist for as long as the AST is used. The program structure can be used longer, but then only what [does not refer to them](../../integrations/lsp.md#what-stays-valid).
- `first_mapping_pass` clears the code map. Calling it again makes every `related_token_capture` invalid.
- A copy of an `ast_node` shares its children and arguments with the original.
