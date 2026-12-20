# Type expressions and constant expressions

## Type expressions

`type_expression_parser::parse` handles every place where a type is written: parameters, return types, variables and fields. It receives a range of tokens, the path of the module in which the type is used, and the generic parameters that are visible there. A name is looked up as a generic parameter first, and then as a type.

The result is a `type_expression`:

| Field | Contents |
|---|---|
| `type` | The type it refers to. This is a placeholder for a generic parameter, an [instance](struct-instances.md#instances-of-generic-structs) for a generic struct with complete arguments, and empty for a function type. |
| `generic_arguments` | The arguments after the name, as a list of type expressions. Only for a struct whose arguments are not complete, such as `box<T>` in generic code. An instance has its own list. |
| `function` | For a function type: the types of the parameters and the return type. Otherwise empty. |
| `array_parts` | Every `[]` and `[n]` in the order in which they are written. A part is dynamic, or has a fixed size. |
| `is_owned`, `is_const`, `is_ref`, `is_ptr` | The modifiers |
| `is_valid` | `false` if something is wrong with the type. The error has then already been logged. |


- The range can be longer than the type itself. The parser stops at the end of the type, and `token_index_to` is the first token after it. In a declaration, that is the name of the variable.
- `var` is not a type, so it is unknown here. Only the expression parser accepts it, see [Inferred types](expressions.md#inferred-types). A field or parameter with `var` is an error that tells to write the type.
- An unknown type gives a `type_expression_errors` value instead of a result. The parser does not log this, because it is not always an error: the expression parser uses it to tell a declaration from an assignment.
- `find_end` gives the first token after a type, without looking up names or logging errors. The expression parser uses it to see whether a statement can be a declaration. `parse` and `find_end` both use `capture_named_type` to decide what the name of a type can be, so that a type is recognised in the same way everywhere.
- An array size is a [constant expression](#constant-expressions) that gives an integer of at least 1. An array that does not fit in a 64-bit address space is an error.
- The number of generic arguments must be equal to the number of generic parameters of the type. If the arguments are complete, the result refers to the instance for them.
- The return type of a function type is a complete type expression. The array parts after it therefore belong to the return type: `ref func() -> i32[]` is a function that returns an array.
- The name of a struct that is [private](definitions.md#private-declarations) in another module is an error, and the type is invalid.

Which combinations of modifiers are valid is defined in [Types](../../language/types.md).

## Constant expressions

`constant_expression_parser::parse` parses an expression of which the compiler must be able to calculate the value, with the [expression parser](expressions.md#expressions), and gives its AST node. `constant_evaluator` in `compiler/meta` calculates the value of such a node, see [Literals and constants](../type-checker.md#literals-and-constants). The size of an array is calculated as an `i64`.

Every name is an error, except in a [default value with a list](definitions.md#default-values-with-a-list), because the parser does not know the values of constants and enums yet. See [implementation-gaps.md](../../../agent/implementation-gaps.md).
