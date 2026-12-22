# Type expressions and constant expressions

## Type expressions

`type_expression_parser::parse` handles every place where a type is written: parameters, return types, variables and fields. It receives a range of tokens, the path of the module in which the type is used, and the generic parameters that are visible there. A name is looked up as a generic parameter first, and then as a type.

The result is a `type_expression`:

| Field | Contents |
|---|---|
| `type` | The type it refers to. This is a placeholder for a generic parameter, an [instance](struct-instances.md#instances-of-generic-structs) for a generic struct with complete arguments, and empty for a function type. |
| `generic_arguments` | The arguments after the name, as a list of type expressions. Only for a struct whose arguments are not complete, such as `box<T>` in generic code. An instance has its own list. |
| `function` | For a function type: the types of the parameters and the return type. Otherwise empty. |
| `array_parts` | Every `[]` and `[n]` in the order in which they are written. A part is dynamic, has a fixed size, or has a [calculation](#sizes-with-a-generic-parameter) of which the result is not known yet. |
| `is_owned`, `is_const`, `is_ref`, `is_ptr` | The modifiers |
| `is_valid` | `false` if something is wrong with the type. The error has then already been logged. |


- The range can be longer than the type itself. The parser stops at the end of the type, and `token_index_to` is the first token after it. In a declaration, that is the name of the variable.
- `var` is not a type, so it is unknown here. Only the expression parser accepts it, see [Inferred types](expressions.md#inferred-types). A field or parameter with `var` is an error that tells to write the type.
- An unknown type gives a `type_expression_errors` value instead of a result. The parser does not log this, because it is not always an error: the expression parser uses it to tell a declaration from an assignment.
- `find_end` gives the first token after a type, without looking up names or logging errors. The expression parser uses it to see whether a statement can be a declaration. `parse` and `find_end` both use `capture_named_type` to decide what the name of a type can be, so that a type is recognised in the same way everywhere.
- An array size is a [constant expression](#constant-expressions) that gives an integer of at least 1. An array that does not fit in a 64-bit address space is an error.
- An empty list, as in `point<>`, is an error that tells to leave out the brackets, whether the type is generic or not.
- The number of generic arguments must be equal to the number of generic parameters of the type. If the arguments are complete, the result refers to the instance for them.
- The return type of a function type is a complete type expression. The array parts after it therefore belong to the return type: `ref func() -> i32[]` is a function that returns an array.
- The name of a struct that is [private](definitions.md#private-declarations) in another module is an error, and the type is invalid.

Which combinations of modifiers are valid is defined in [Types](../../language/types.md).

## Constant expressions

`constant_expression_parser::parse` parses an expression of which the compiler must be able to calculate the value, with the [expression parser](expressions.md#expressions), and gives its AST node. `constant_evaluator` in `compiler/meta` calculates the value of such a node, see [Literals and constants](../type-checker.md#literals-and-constants). The size of an array is calculated as an `i64`.

Every name is an error, except in a [default value with a list](definitions.md#default-values-with-a-list), between the parentheses of a `sizeof`, and the two names that can be part of a constant through an enum. `find_end_of_enum_name` looks them up from the module of the host:

- a path of which the part before the last `::` is an enum, such as `color::red` or `m::color::red`. Whether the enum has that name is checked when the value is parsed.
- the name of an integer type or an enum with a `(` after it, which is an explicit conversion, such as `i32(color::blue)` or `color(1)`. Other conversions, such as `f64(5)`, are still an error.

The name of a [constant](constants.md#using-a-constant), or a path to one, is accepted as well, and so is that of every other `const` variable, which then gives the error that its value is not known during compilation. The name of any other variable is an error. An enum value is not an integer, so in the size of an array it needs a conversion, as in `u8[i32(color::blue)]`. Without one, `constant_evaluator` gives `conversion_not_possible` to `i64`, the type in which the size is calculated.

In a body, the names in a `sizeof` are looked up in the code that contains the type. `type_expression_parser` therefore passes on the host of that code, so that a local variable comes before a type in `u8[sizeof(node)] a;`. In the type of a field, parameter, return value or module variable, the types of variables are not all known yet. Only a type can be used in the `sizeof` there, and an expression gives the error that it is not supported yet, see [implementation-gaps.md](../../../agent/implementation-gaps.md). For the type of a field, the size can be [needed early](definitions.md#sizes-that-are-needed-early).

### Sizes with a generic parameter

In generic code, `sizeof(T)` has no value yet. If the size of an array depends on it, the `array_part` keeps the AST node of the complete calculation in `calculation`, and has no size. `sizeof(T[])` and `sizeof(ref T)` do not depend on `T`, so these are calculated immediately.

- `has_generic_parameter` is `true` for a type with such a part. Every rule for a type that depends on a generic parameter then holds for it, and `box<u8[sizeof(T)]>` gets no instance yet.
- The calculation is a part of the name of the type, in a fixed form: the types with their full path, and parentheses around every operation, as in `u8[(sizeof(T) * 2)]`. Two parts with a calculation are the same if this text is the same. `has_same_parameters` fills in the same placeholders for both functions, so the name of the generic parameter makes no difference.
- `fill_in_generics` fills in `measured_type` of every `sizeof` in the calculation, in a copy of it. It only calculates the size if that needs no new instance and no layout that is not known yet: every type in it is a reference, or has no generic arguments and a `known` layout. `u8[sizeof(T)]` is then a `u8[4]` as soon as `T` is an `i32`, also for the [type checker](../type-checker.md#choosing-a-function), which cannot create instances. Otherwise the calculation stays, and so does a size that is less than 1 or gives an error.
- `instance_parser::use_instances` calculates the size, directly after it has created the instances for the types in the calculation. If a layout is not known yet, it is [completed first](definitions.md#sizes-that-are-needed-early). The part then gets its size and loses its calculation, so no later step sees the difference with an ordinary `[4]`. This is done before the name of an instance is made.
- A size that is less than 1 or cannot be calculated is an [error in the instance](struct-instances.md#errors-in-an-instance).

The body of a function needs none of this: it is parsed again for an instance, and `T` is then known. In the template, the size of a new array such as `i32[n][sizeof(T)]` is a calculation as well. If the type in a `sizeof` is only known in an instance, as in `sizeof(x.y)` for a `T x`, it is written as `sizeof(?)`.

An error in the calculation is logged at the place in the template, which the instance reports at the place of use. Outside an instance, such as for the signature of `g<none>` in a call, the error that the size is less than 1 is logged at that call, and an error in the calculation itself at the place in the template, see [implementation-gaps.md](../../../agent/implementation-gaps.md).
