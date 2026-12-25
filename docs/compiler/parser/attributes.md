# Attributes and external functions

How the parser handles [attributes](../../language/attributes.md) and [external functions](../../language/functions.md#external-functions).

## What is stored

`type_definition`, `function_definition` and `variable_definition` each have `attributes`: a list of `attribute_instance`, in the order of the source. It exists for every kind of declaration that can have attributes, also where no existing attribute fits yet.

| Field of an `attribute_instance` | Contents |
|---|---|
| `name` | The name after the `@`, such as `external_c` |
| `arguments` | A list of `attribute_argument`, in the order of the source. An argument that the parser fills in comes last. |
| `token_index` | The position of the `@`, which `error_marker` needs |

| Field of an `attribute_argument` | Contents |
|---|---|
| `name` | The name before the `=`, such as `library`. Empty if it is missing. |
| `value` | The value as text. For a string, the text without quotes. For an integer, `bool` or enum value, the result of the calculation. Empty if the value could not be determined. |
| `type` | The type that the value has by itself, such as `string`, `bool`, `i64` or `f64`. Empty if it is not known. |

The attributes that exist, and their arguments, are in one table in `attribute_parser`:

| Attribute | Arguments | Can be used for |
|---|---|---|
| `external_host` | none | an external function |
| `external_c` | `library`: `string`, `name`: `string`, optional, `platform`: `string`, optional | an external function |

The table also tells that `external_c` can be repeated. The names of the platforms are in [`shared/platform.hpp`](../code-generation/external-functions.md#platforms).

If `name` is left out, it is added with the name of the function in Shade, without the path of its module. A later step therefore always finds both arguments.

## Steps

The code map contains the attributes [before their declaration](code-map.md#constructs-per-scope), in the same list. `attribute_parser` works in two of the steps of [pass 2](definitions.md#pass-2-program-structure-and-ast):

1. **Step 1, registering**: all attributes directly before a declaration are connected to it. The name is checked, and whether the attribute is given twice, fits the declaration, and can be combined with the others.
2. **Step 3, declarations**: the arguments are parsed, after the constants of modules are known and before the signatures of functions.

The content between the parentheses is divided at each `,` outside brackets. Each part is a name, a `=` and a value. The value is parsed as a [constant expression](type-expressions.md#constant-expressions), in the module that contains the declaration. The value of a `string` argument is calculated with [`evaluate_string`](../type-checker.md#constant-strings). A number or `bool` alone is not converted to a `string` here: the argument then has the wrong type. A [constant](constants.md) can be declared anywhere in its module, as for a default value.

- An attribute with an error is still stored, with what is known of it.
- An error in an attribute marks the declaration after it with `has_errors`, although its position is before that declaration. Without a declaration, it marks the definition around it, as described in [Definitions with an error](ast.md#definitions-with-an-error).
- An instance of a generic struct or function has the attributes of its template. They are not parsed again.

## External functions

An external function is an ordinary `function_definition` with `is_external`, and is registered with `add_function_to_module`. `function_parser::parse_signature` parses it as every other function. Overloading, default values, `private`, name conflicts and [use as a value](../function-values.md) therefore need no rules of their own.

- It has no body: `ast` is empty, and `parse_body` is not called. A later step finds the implementation through `attributes`.
- `is_external` is `true` for every function without a body, also if its attribute is missing or wrong, so that calls give no further errors.
- For `external_c`, the type checker checks each parameter and the return type with [`check_external_type`](../type-checker.md#types-of-external-functions).
- Generic parameters do not match the rule for an external function in the code map, so they give a general error.
- `...` is a token of its own. `parse_signature` accepts it as the last part between the parentheses, and sets `has_variable_arguments`. It is not in the list of parameters.
- An argument for `...` is parsed as every other one. The parser then asks [`get_variable_argument_type`](../type-checker.md#types-of-external-functions) for its type, and adds a `conversion` node if that is another type. Later steps therefore need no rule for it.

A function with a body and one of these attributes is an ordinary function with an error. Its signature and body are still parsed.

## Errors

| Error state in the specification | Found by | Logged at |
|---|---|---|
| Unknown attribute, Attribute is given twice, Attributes do not fit together, Attribute does not fit the declaration | step 1 | the name of the attribute; for two attributes, the later one |
| Attribute is given twice, for the same platform | step 3, because the arguments must be known | the name of the later attribute |
| Unknown platform | step 3 | the argument |
| Wrong place of `...` | step 3, with the signature | the `...` |
| Too many values for C | step 3 for the parameters, and at the call for the arguments | the first one that is too many |
| Argument for `...` without a type, Argument for `...` cannot be exchanged | the call | the argument |
| Function with `...` as a value, C function with a `T[n]` as a value | the use | the name of the function |
| Attribute in the wrong place | step 1, if no declaration follows in the same scope | the `@` |
| Argument without a name, Argument is given twice, Argument is not constant, Wrong arguments, Empty argument | step 3 | the argument, or the name of the attribute if an argument is missing |
| Missing body | step 1, for a function without a body and without one of the two attributes | the name of the function |
| External function with a body | step 1 | the name of the function |
| Wrong declaration of an external function | step 1 | the `ref`, or the `func` if the `ref` is missing |
| External `main` | step 1 | the name of the function |
| Array or string from C, Array without the layout of C, Type cannot be exchanged | step 3, with the signature | the type |
