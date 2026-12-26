# Enums

How the parser handles an [enum](../../language/types/enums.md#enums): its registration, its integer type, and its names with their values. For enum values in expressions, see [Enum values](expressions.md#enum-values). For conversions and comparisons, see [Enums](../type-checker.md#enums) in the type checker.

## Code map

The rule `enums` in [range-parser.md](range-parser.md) captures:

```text
[ private ] enum [ type ] name [ <…> ] {…}
```

- The type before the name can be the name of any primitive type, not only of an integer type, so that pass 2 can report `enum f32 color` with a clear error. Any other name before the name of the enum does not match the rule, and gives the general error of the code map.
- The generic parameters are only captured so that pass 2 can report them: an enum cannot be [generic](../../language/generics/declarations.md).

## Registering

An enum is registered in step 1 of [pass 2](definitions.md#pass-2-program-structure-and-ast), in the same way as a struct: `add_type_definition` with the path of the module, `::`, and the name. `is_enum` is `true`, and `is_private` is set for `private`.

- An enum with the path of a module, function or variable is reported at the later one, as for every other [name conflict](definitions.md#registering-definitions). The message names the kind of the earlier one, such as "This name is already used for an enum." A variable is always the later one, because variables are registered in step 3.
- An enum and a struct are both types, and two types cannot have the same path. The later one gets "This name is already used for a struct." or "This name is already used for an enum.", and is not registered, as for two structs with the same path.
- Two enums with the same path give "An enum with this name already exists in this module." at the name of the later one, which is not registered.
- Generic parameters give "An enum cannot have generic parameters." at the `<`. The enum is registered without them.
- `check_declaration_access` checks a private enum in the same places as a private struct, see [Private declarations](definitions.md#private-declarations).

## Integer type

`enum_parser::parse_integer_type` reads the type when the enum is registered, because the size of the enum can be needed before its names are parsed. `type_definition::enum_type` is a `primitive_types`, `i32` if no type is written. A type that is not an integer type gives "The type of an enum must be an integer type." at that type, and `enum_type` stays `i32`, so that using the enum gives no further errors. `get_size` and `get_alignment` give those of `enum_type`.

## Names and values

`enum_parser::complete_entries` fills `enum_entries` of the `type_definition`. Each `enum_entry` has a `name`, its [`name_position`](definitions.md#positions-of-definitions) and a `value`: the bits of the value in `enum_type`, as a `uint64_t`, so that every value of a `u64` fits. `-1` in an `i8` is therefore stored as `0xFFFFFFFFFFFFFFFF`, as for every other signed integer.

Pass 2 calls `complete_entries` for every enum after the generic parameters of all structs, and before their fields. An enum value in the type of a field, as in `u8[i32(color::count)]`, can then be used. A value such as `a = sizeof(point)` can need the layout of a struct before its fields are parsed. That is handled by [`complete_layout`](definitions.md#sizes-that-are-needed-early), in the same way as for a field. `layout` of the enum is `in_progress` while its entries are parsed, and `known` afterwards. Two enums can need each other's values, as in `enum a { x = i32(b::y) }` and `enum b { y = i32(a::x) }`. The enum value of an enum that is `in_progress` then gives "The value of this name depends on itself." at that enum value.

The tokens between the braces are split at every `,` outside brackets:

1. No tokens at all give "An enum needs at least one name." at the `{`.
2. An empty part after the last `,` gives "There cannot be a comma after the last name." at that `,`. An empty part elsewhere gives "Expected a name." at the `,` after it.
3. Each part is a name, optionally followed by `=` and a value. A part that does not start with an identifier gives "Invalid name. Expected an identifier." Anything else after the name than `=` and a value gives "Unexpected token after the name. Only `=` with a value can follow it."
4. A name that is already in the list gives "This name already exists in this enum." The later one is left out.
5. A value is parsed with `constant_expression_parser::parse`, with a `declaration_scope` of the module of the enum as host, see [Constant expressions](type-expressions.md#constant-expressions). Its names are checked in the same way as in the size of an array, so an enum value of another enum can be used, but only through a conversion. `enum_definition` of the `declaration_scope` is the enum itself, so that an enum value of the same enum gives "The names of an enum cannot be used in its own values.", also inside a conversion.
6. A value that is not [constant](../type-checker.md#literals-and-constants), or that has no integer or enum type, gives "Expected a constant expression with an integer value." at its first token. This includes `i32(1.5)`, `1.5` and `true`.
7. A literal, or a calculation with only literals, takes `enum_type` if it fits. If it does not, as `300` in a `u8`, the error is "The value of this name does not fit in the type `u8` of the enum." at the name. Every other value needs the automatic conversion that `type_checker::can_convert` allows, as for a variable: a `sizeof` stays a `u64`, so `a = sizeof(point)` needs a `u64` enum, and an enum value needs an explicit conversion. If there is none, the error is `conversion_not_possible` at the `=`.
8. `constant_expression_parser::calculate_bits` determines the layouts that a `sizeof` needs, and `constant_evaluator::evaluate_bits` calculates the value in `enum_type`. Without a value, it is the previous one plus 1 from `constant_evaluator::get_next_value`, or 0 for the first name. If that does not fit in `enum_type`, as after `a = 255` in a `u8`, the error is the same as in step 7.

`check_assignment` is not used for the value: it only checks the operator, see [Assignments](../type-checker.md#assignments).

A name with an error stays in the list, with the value that it would have had without one, or the previous one plus 1. Using it then gives no further errors. The [error marker](ast.md#definitions-with-an-error) gives the enum `has_errors`, as a struct for an error in a field.

## Zero value

The zero value of an enum is its first name, whatever its value, see [Variables](../../language/variables.md). `get_zero_value_constructors` gives no constructors, and a `zero_value` node of an enum type means that first name.

## Errors

| Error state in the specification | Reported by |
|---|---|
| Empty enum, comma after the last name, name already exists | `enum_parser`, step 1, 2 and 4 |
| Invalid type | `enum_parser`, [Integer type](#integer-type) |
| Value does not fit | step 7 for a given value, step 8 for a counted one |
| Value is not constant | step 5 for names, step 6 for every other value |
| Unknown name | `expression_parser`, see [Enum values](expressions.md#enum-values) |
| Missing explicit conversion | the type checker, see [Enums](../type-checker.md#enums), in an operator, a comparison, an explicit conversion, the size of an array and the value of an enum. In an assignment, a declaration, an argument and after `return` it belongs to the checks of complete code, see [Scope](../type-checker.md#scope). |
| No name with this value | `check_explicit_conversion` for a constant, and the generated code for every other value |
