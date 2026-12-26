# Generated definitions

A generated definition is a struct or function that the compiler makes itself, because a construct in the source needs it. The first use is the struct behind a [lambda](../language/functions.md#functions-as-values). The mechanism knows nothing about lambdas, so that other constructs, such as attributes, can use it later.

## Principles

- A generated definition is an ordinary `type_definition` or `function_definition`, stored in the program structure in the same place as every other one. Later steps handle it without knowing that it was generated.
- It is built directly, and not by writing Shade source and parsing that. Types are already resolved, so they never have to be written as text, and the tokens and positions of the source stay valid.
- It only contains what the language has. A generated struct has fields and methods, and follows the normal [layout](../language/types/layout.md).
- Errors in the source are found by the parser of the construct, before it generates anything from that part. The builder only throws a `compiler_exception`, for a mistake in the compiler.

It follows the same path as an [instance](parser/struct-instances.md): register first, then fill in. An instance is not a generated definition itself, because it is made from a template in the source.

## Parts

| Part | Location | Responsibility |
|---|---|---|
| `generated_origin` | `compiler/frontend/meta` | Data: why a definition exists |
| `definition_builder` | `compiler/frontend/meta` | Creates, fills in and completes a generated definition |
| The parser of a construct | `compiler/frontend/parser/parsing` | Decides which fields and functions are needed, and parses a body from the source |

`definition_builder` does not use the parser. It can therefore be tested by itself.

## Origin

`type_definition` and `function_definition` both have an optional `generated_origin` in `generated_from`. It is empty for everything that is in the source.

| Field | Contents |
|---|---|
| `kind` | The construct that needed it, as an `enum class`: `lambda`, or `external_function_value` for the function around an [external function](code-generation/functions-as-values.md#external-functions) that is used as a value. |
| `position` | The position of that construct in the source. For an `external_function_value`, that of the declaration, because all uses share one function. |
| `surrounding_function` | The function with the construct in its body. Empty in a module-level statement, and for an `external_function_value`. |
| `external_function` | The function that an `external_function_value` is around. Empty for every other kind. The name and the messages for the user need it, and so does the mark for an error in its declaration. |

A method of a generated struct has no origin of its own: it uses that of its struct. A generated definition in the body of another one refers to that one, so the function from the source is found by following `surrounding_function`. `function_definition::get_generated_origin` and `get_surrounding_function` give the right one for functions and methods.

## Name

The name of a lambda contains the kind, the position and the full path of the surrounding function. That of a function around an external one contains the full path of that function. No other function has the same path, because a function that shares its name cannot be used as a value:

```text
<lambda 12:20 of m::max<u8>>
<lambda 30:5>                       in a module-level statement
<value of abs>                      the function around an external one
```

- A name in the source never contains `<`, so it cannot conflict with one, and cannot be found by looking up a name.
- `path_utils` does not divide a path between `<` and `>`.
- The position starts with the number of the [part](source-loading.md#files-and-parts) if that is not 0, as in `<lambda 2:12:20>`. Two files can both have a lambda at 12:20.
- The path of the function is needed, because every instance of a generic function parses the same position again.

The definition belongs to the module of the surrounding function, or of the external function, as its `related_module`. Names in its body are therefore looked up in the same place as in the code around it.

## Building

The builder has these steps:

1. **Create** the definition from its origin with `create_struct` or `create_function`, and register it in `program_structure`. It has a fixed address from then on, so AST nodes can refer to it.
2. **Add fields** with `add_field`, each with a name and a type. This can also be done while the body of a method is parsed, for example if a lambda without a capture list uses another variable.
3. **Add methods** with `add_method`, each with its signature. The signature is complete at once, because its types are already resolved.
4. **Give each function its body**, see below.
5. **Complete** a struct with `complete`: the layout is calculated. No field can be added afterwards.

A definition with the same name cannot exist already. The builder throws if it does, because the same code has then been parsed twice.

For now, a definition can only be generated while bodies and module-level statements are parsed. All fields, signatures and default values in the source are known by then. A construct that needs one earlier in [pass 2](parser/definitions.md), such as an attribute that adds something to a struct, needs an addition to this design.

## Bodies

| Source of the body | How | Example |
|---|---|---|
| Tokens in the source | The parser of the construct uses `body_parser::parse_body` for that part of the code map, with the generated function as the host | the body of a lambda |
| Generated | The AST is built from nodes, in the form that is described in [AST nodes](parser/ast.md#ast-nodes) | a function that only passes a call on, as the one around an external function |

Both give the same `ast` in `function_definition`. A body from the source is parsed immediately, and not through the queue of the instances: it can use the variables that are visible at that point.

## Generic code

Nothing has to be filled in for a generated definition. The body of a generic function is parsed again for every instance, so each instance generates its own definition with complete types.

The template generates one as well, with placeholders in its types. It is a template itself: `function_definition::is_generic` and `type_definition::is_template` follow `surrounding_function`, its layout is not calculated, and code generation skips it. The [code analysis](code-analysis.md#which-code) does check it. `generic_scope` also follows `surrounding_function`, so a body can use `T`.

## Access to private members

A generated definition has the same access as the code around it. `type_checker::can_access_private` therefore checks the function itself, and then each `surrounding_function`. Otherwise a lambda in a method could not use the private members of its struct.

## Errors

- The tokens of a body from the source have their own positions, so an error in it is reported there. In an instance, it is reported at the [place of use](parser/struct-instances.md#errors-in-an-instance), as for all other code in it.
- An error is logged once, and marks the surrounding function or module with `has_errors`.
- A generated definition takes over that mark, in the step in which an instance takes over the marks of its template. Later steps then skip both. The function around an external one takes over the mark of that function.
- The user never sees the name of the function around an external one. A message about it contains the name of the external function.

## Changes to existing code

These parts were changed for this mechanism:

| Code | Change | Reason |
|---|---|---|
| `type_definition::fields` | A `deque` instead of a `vector` | AST nodes keep pointers to the types of fields, and a field can be added while a body is parsed. `variables` is a `deque` for the same reason. |
| `type_definition`, `function_definition` | The optional `generated_origin` | |
| `function_definition::is_generic`, `generic_scope` | Follow `surrounding_function` | [Generic code](#generic-code) |
| `type_checker::can_access_private` | Follows `surrounding_function`. The fields in an initializer list use it as well. | [Access to private members](#access-to-private-members) |
| `error_marker` | Takes over the marks | [Errors](#errors) |
| Every use of `related_token_capture` | Must not be reached for a generated definition, for which it is empty | There is no construct in the source with that struct or function |

## Tests

`tests/parser/generated_definition_tests.cpp` parses a body from the source for a generated method, with its fields, private members, generic parameters and errors. `tests/parser/function_value_builder_tests.cpp` tests the function around an external one. `tests/meta/definition_builder_tests.cpp` tests the builder without the parser:

- A struct with fields and a method is registered, and has the layout of the same struct in the source.
- Pointers to the types of fields stay valid when fields are added.
- A second definition with the same name, and a field after completing, give a `compiler_exception`.
- A name in the source does not find a generated definition.
- Access to private members, and `is_generic`, follow the surrounding function, also through several levels.
