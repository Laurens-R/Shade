# SIMD in the parser

This document describes how the parser, the type checker and the code analysis handle [SIMD types](../../language/types/simd.md). What the emitter and the backend do is in [SIMD](../code-generation/simd.md).

## The same path as all other code

SIMD has no path of its own through the compiler. Every step that exists handles it, as one more type, one more built-in function or one more case:

| Step | What handles SIMD | What is added |
|---|---|---|
| Lexer | The existing tokens: the keywords are a `name`, and `<` and `>` are separate symbols | Nothing |
| `spelling.hpp`, `symbol_utils` | The constants of the keywords, and the list of reserved words | The names |
| Pass 1, the [code map](code-map.md) | The statement rule, because every use of SIMD is in a statement, or in the signature of a function | Nothing |
| [`range_parser`](range-parser.md) | `type_expressions` captures `simd128<f32>` as it does `box<i32>`. `sub_expressions` captures the values of a function. | No rule, and no loop over tokens |
| `type_expression_parser` | `parse_named_type` finds the type, and `instance_parser` its instance | The check of the element |
| `expression_parser` | `find_built_in_function` for the functions, `parse_new_value` for conversions and zero values, `apply_array_list` for lists | `parse_simd_call`, next to `parse_length` and `parse_substring` |
| `type_checker` | The same methods as for numbers and arrays | The rules, and one method for the functions |
| Code analysis | `code_walker` visits the nodes | The case for `simd_call`, and one check |
| Emitter, optimizer, backend | See [SIMD](../code-generation/simd.md#the-same-path-as-all-other-code) | |

If a step seems to need a second way to do something for SIMD, the step itself is changed instead.

## Types

`simd128` and `simd256` are keywords, and built-in types with one generic parameter. `program_structure` registers both, next to the primitive types.

- `program_structure` also registers the 20 instances from the start, one for each combination of a size and a type of the elements. `instance_parser::find_or_create` therefore always finds the instance by its full name, as it finds a `box<i32>` that was used before. Nothing is monomorphized, and there are no fields or methods.
- `is_primitive` is `true`, and `primitive_type` has the new value `simd`. `simd_type` in `compiler/frontend/meta` gives the size, element and number of elements of a definition.
- `find_or_create` reports an argument that is not a number type without modifiers, before it looks for the instance. This is the same place for a type in the source and for one in an instance of generic code.
- In a template, `simd128<T>` keeps `T` in `generic_arguments`, as `box<T>` does.
- `derive_generic_arguments` gets `T` from a `simd128<f32>` for a parameter `simd128<T>`, as it does for a `box<T>`.
- The full name is that of the source, such as `simd128<f32>`, so [comparing types](type-expressions.md#comparing-types) needs no change.
- `find_generic_arguments_end` only accepts a `<` after an identifier, and a keyword is none. It also accepts `simd128`, `simd256`, `simd_load` and `simd_cast`. The [rule](../../language/lexical-structure.md#shift-operators-and-generics) for what follows the `>` is the same.
- The size is 16 or 32, and the alignment 16. `type_definition` has these from the start, as for a primitive type.

## Nodes

| Source | Node |
|---|---|
| `simd_sum(v)` and the other functions | `simd_call`, with a `simd_function` that tells which one. The children are the values, in order, as for a `substring`. |
| `simd_shuffle(a, b, { 0, 4 })` | the same. The positions are in the node as a list of numbers, and are no children. |
| `{ 1.0, 2.0, 3.0, 4.0 }` | [`array_list`](expressions.md#array-lists), with the SIMD type |
| `simd128<f32>(x)`, or a number as an operand | `conversion` to the SIMD type |
| `simd128<i32>(v)` | `conversion` from the one SIMD type to the other |
| `simd128<f32>()` | the node of every other [zero value](expressions.md#zero-values) |
| `v[i]` | `subscript`, with the type of the element |
| operators | `operation`, as for numbers |

`simd_function` is an `enum` with a table that has, for each function: its keyword, the number of values, the elements that it accepts, whether it needs a type between `<` and `>`, and whether it can be used in a [calculation with arrays](#calculating-with-arrays). The parser and the type checker both use it.

- `find_built_in_function` gives `parse_simd_call` for each keyword in the table, and `parse_nodes` calls it in the same place as `parse_length`. For `simd_load` and `simd_cast`, a `<` can come between the keyword and the `(`. `parse_generic_arguments` reads that type.
- `simd128<f32>(x)` and `simd128<f32>()` need no case: `parse_new_value` and `apply_new_value` make a `conversion` or a `zero_value` for every type with `is_primitive`, as for `T(x)` in an instance.
- A list gets its type in `apply_array_list`, so it is allowed in the same places as the list of an array: a default value, a field, an argument and a `return`. Only `is_new_array` of the type checker then has to look at the type too, because the list of a SIMD value is no array.
- `simd_call` gets a case in `code_walker` and `ast_printer`. It is the only new kind of node.
- The positions are read by `parse_list` and calculated by `constant_evaluator`. If one [depends on a generic parameter](type-expressions.md#sizes-with-a-generic-parameter), the template keeps its expression, as an argument node, and the instance calculates it. The same happens if the type of the values is not known yet, because the number of positions depends on it.

## Type rules

The parser asks `type_checker`, as for every other type, and calls the same methods. The tables for SIMD are in a class of their own, `simd_rules` in `compiler/frontend/meta`, only to keep `type_checker` readable. Nothing else uses that class.

| Method of `type_checker` | For SIMD |
|---|---|
| `get_operation_type` | The types of both operands and of the result, from the table of [operators](../../language/types/simd.md#operators). For a number next to a SIMD value, the operand must get the SIMD type, so the parser puts a `conversion` around it. A literal gets the type of the elements first. For a shift, the right operand keeps its own integer type. |
| `get_simd_call_type` (new) | The same for a `simd_call` |
| `check_explicit_conversion` | The table of [conversions](../../language/types/simd.md#conversions) |
| `can_convert` | Only between equal types. There is no conversion to `bool`. |
| `get_element_type`, `check_index` | The type of the elements. The number of elements is known, so a constant index is always checked. |
| `check_length` | Accepts a SIMD value |
| `check_list_elements` | Compares with the number of elements |
| `check_reference` | `simd_element_referenced` for a `ref` or `ptr` to `v[i]` |
| `get_foreach_type`, `get_increment_type` | No type |
| `check_external_type` | Not allowed, also inside another type. This now holds for functions with `@external_host` too. |
| `can_be_constant_type` | No: a `const` SIMD variable cannot be used in a constant expression |
| `get_zero_value_constructors` | Has a zero value without constructors |

- `v[i]` can be the target of an assignment if `v` can. It counts as a part of `v` for `const`, for a moved variable and for the events of the [code analysis](../code-analysis.md#uses-of-a-variable), as an element of a fixed array does.
- If a type depends on a generic parameter, the answer is `depends_on_generic`, as everywhere else.
- Calculations with SIMD values are never done by the compiler, so `constant_evaluator` does not know them, except that it accepts a list, and a `conversion` of a constant, as a default value. `is_simd_calculation` of the type checker refuses an operator or an element there, as in `simd128<i32>(1) + 2`.

## Calculating with arrays

An operand with a type such as `simd128<f32>[]` or `simd128<f32>[8]` makes the `operation`, `simd_call` or `conversion` around it a *calculation with arrays*.

- Its type is a dynamic array of the type that the same calculation has for single values: `a < b` has the type `simd128<u32>[]`. The rules for the elements are therefore not written twice: the type checker replaces each array by a node for one of its elements, and asks itself for the types again.
- A single value or number in it has no array type, and is used for each element. A number still gets a `conversion` to the SIMD type.
- An array of a generic parameter, such as `T[]`, can become an array of SIMD values, so the answer is `depends_on_generic`.
- If two sizes are known and differ, the type checker reports it, also if one is that of the target.
- `type_checker::is_array_calculation` tells whether a node is one. A variable, field or call with an array type is not: it is an operand, or an ordinary array.
- The new check `array_calculation_check` of the [code analysis](../code-analysis.md#checks-in-the-first-version) reports every calculation with arrays that is not the complete value of `=` or a compound operator, or an operand of another one. That is one rule in one place, also for `var`, arguments and `return`.
- `check_assignment` gives the same error for `:=`, `<-` and the declaration of a dynamic array, because its other errors would suggest an operator that is not possible either. Both use `check_array_calculation_place`.

## Language server and editor

`simd128`, `simd256` and the functions are in the list of `symbol_utils::get_reserved_words`. The grammar of the [extension](../../integrations/vscode.md#colours) gets them too, which its test requires.

## Tests

| File | Subject |
|---|---|
| `tests/meta/simd_rules_tests.cpp` | Each operator and function with each type of elements: the exact result, or the exact error |
| `tests/analysis/value_type_check_tests.cpp`, `reference_target_check_tests.cpp`, `constant_method_check_tests.cpp` | Assigning and passing a value of another type, a mask where a `bool` is needed, a reference to an element, and a method that stores in a field. These are checked by the code analysis, as for every type. |
| `tests/parser/simd_type_tests.cpp` | The types, also nested, in generic code, as an argument and with every error. Size, alignment and layout of a struct. |
| `tests/parser/simd_expression_tests.cpp` | The AST of lists, numbers as operands, elements, calls, positions and conversions, with every error |
| `tests/parser/simd_array_calculation_tests.cpp`, `tests/analysis/array_calculation_check_tests.cpp` | The AST of calculations with arrays, and every place where they are not allowed |
