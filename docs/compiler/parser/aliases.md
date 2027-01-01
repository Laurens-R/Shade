# Aliases in the parser

How the compiler handles [aliases](../../language/types/aliases.md), which are structs with the attribute `@alias`.

**An alias exists only up to the emitter.** The bytecode only contains the original type, so the optimizer, the backend and the file format do not know aliases. A `vec4` can therefore be in a register wherever a `simd128<f32>` can.

| Step | For an alias |
|---|---|
| `attribute_parser` | Parses the [type between the parentheses](attributes.md#a-type-as-the-argument) |
| `alias_attribute` | The rules for the original type, the fields and the methods |
| `type_definition` | `original_type`: empty for every type that is no alias. An instance of a generic alias has its own, with the arguments filled in. |
| `type_checker` | The existing rules, which [look through an alias](#the-type-rules). No rule is written twice. `can_convert` has the [conversions](../../language/types/aliases.md#conversions). |
| `expression_parser` | `a.x`, and `x` in a method, become a `subscript` with a constant index. The code analysis and the emitter then handle it as `a[0]`. |
| Lists | A list with names keeps the order of the source for the evaluation. Each value gets the index of its element. |
| Code analysis | Nothing for the fields, because they are elements |
| Emitter | `type_translator` gives the original type for an alias of a SIMD type. See [Emitting an alias](#emitting-an-alias). |
| [Language server](../../integrations/lsp.md) | The names are ordinary fields of a struct, also for a generic alias. |

## The original type

The original type determines the alignment, so it must be known before the [layout](definitions.md#stored-sizes) of the struct. It can also contain the size of another struct, as in `@alias(u8[sizeof(header)])`. `struct_parser::complete_fields` therefore determines it, directly after the fields, also if that is [earlier than usual](definitions.md#sizes-that-are-needed-early). A `sizeof` of the alias itself in its own original type gives the error that exists for a field.

1. `attribute_parser::complete_struct` parses the type, in the module of the struct and with its generic parameters.
2. `alias_attribute::complete_struct` checks it with `can_have_alias` of the type checker, and stores it in `original_type`. If it is not allowed, the struct stays an ordinary one, so that using it gives no further errors.
3. It compares the fields. An error in one field does not hide that in another.

- If the original type [depends on a generic parameter](type-expressions.md#sizes-with-a-generic-parameter), the rules that need the parameter are not checked in the template, but in each instance. The other rules are checked in the template, and only there.
- The number of fields is not checked if a field was left out because of an error. `has_missing_fields` of the template keeps this for its instances.
- `get_alignment` of a `type_definition` gives the alignment of the original type. The offsets and the size follow from the fields, as for every struct, and are the same as those of the elements.
- The constructors and the destructor are checked by `alias_attribute::check_methods`, when the signatures of all functions are known.

### Instances of a generic alias

1. `instance_parser::fill_fields` fills in the arguments in the original type of the template, directly after the fields. An error in it, such as a `simd128<bool>`, leaves an ordinary struct.
2. `alias_attribute::complete_instance` checks the rules that the template could not check. For `@alias(T[2]) struct pair<T>`, the number of fields is known in the template, but whether `T` is a number is not.
3. `instance_parser::fill_methods` calls `check_methods` for the instance. A constructor that is already a conversion in the template gives no second error.

In generic code, `vector<U>` refers to the template, and its arguments are in the type expression. `find_original_type` in the type checker fills them in, so the original type is a `simd128<U>`.

## The type rules

- `simd_type::find`, and the methods of the type checker that ask whether a type is a SIMD type or what its elements are, give the answer for the original type. The rules for operators and functions therefore accept an alias, and the result keeps the type of the operand.
- `find_shared_type` gives the type of two operands together: an alias and its original type give the alias, and two different aliases give nothing. It is used wherever two types must be the same, also for the branches of `? :`.
- `get_original_type` gives the original type with the modifiers of the alias, for rules about arrays. A `ptr` to an alias of an array stays as it is, because there is no `ptr` to an array.
- `get_exchanged_type` is the same for values that go to C or the host, and for arrays of an alias. A `ref` or `ptr` to one value does not change there.
- An automatic conversion adds no node: the value keeps its own type. An explicit one is a `conversion`, as for a number. `is_conversion_to_alias` decides whether `vec4(v)` is that, or calls a constructor.
- An `owned ref` to an alias is not one to the original type. Only a `ref` and a `ptr` are converted.

The index of a field has the name of the field as its token, so an error has the right position. A field of a `ptr p` is an element of `p[0]`.

`vec4(2.0)` and `vec4()` can be a [default value](../../language/functions.md#default-values) if the alias has no constructor. The same holds for `vector<f32>(2.0)`. Such a value is parsed again later, as a list is, because the original type must be known first.

### Arrays

- Two types of arrays are compared with `remove_alias`, which replaces the type of the elements: `vec4[]` becomes `simd128<f32>[]`, and `version[8]` becomes `u32[8][4]`. Only the comparison uses this. An element of a `vec4[]` is a `vec4`, so `points[7].y` works.
- An array with an owner can also be moved to the other type: `owned simd128<f32>[] b <- a`.
- The elements of a `ref vec4[]` are addresses, and not aliases. It is therefore not an array of `ref simd128<f32>`.
- A [calculation with arrays](simd.md#calculating-with-arrays) asks for the types of one element, so it follows the rules above without any change. `color(points)` converts each element. If `color` has a constructor of which the first parameter is an array, it calls that one.
- A fixed `vec4[2]` can be lent to a `vec4[]` and a `simd128<f32>[]`. For [overloading](../type-checker.md#choosing-a-function), the first is better.
- `T` can be derived from an alias in `simd128<T>[]` and `T[][4]`. For `T[]`, it is the alias itself.

## Emitting an alias

- An alias of a SIMD type is in one register. A list with names, and the default values of the fields, are written in the same way as a list without names: the numbers that are known form a constant, and every other number is inserted.
- A constructor always writes to memory, because `this` is a reference. The result is loaded from there afterwards.
- An alias of an array is stored as a struct, which has the same bytes. The emitters of arrays use `get_original_type`. A field has no check of its bounds, because its index is known.
- A conversion gives no instruction.

## Errors

| Error state in the specification | Logged at |
|---|---|
| Invalid original type | the type between the parentheses |
| Wrong number of fields | the name of the struct |
| Wrong type of a field | the type of the field |
| Protected field | the name of the field |
| Destructor in an alias | the keyword `destructor` |
| Constructor that is a conversion | the keyword `constructor` |
| Different aliases | the operator or value, as for two other types that do not fit together |

## Order of building

Each step is complete with its tests before the next one starts.

1. **The attribute** with a type as its argument, and the rules for the struct.
2. **One value:** fields, lists, operators, functions, methods, constructors and conversions.
3. **Arrays:** the conversion of arrays, and calculations with them.
4. **Generic aliases.**
5. **The rest:** the language server, a repeated program that compares a `vec4` with four separate fields, and `large_program`.

A `vec4` must be as fast as a `simd128<f32>`, because its bytecode is the same. This must also be measured for a method, because `this` is a `ref`: the value only stays in a register if the call is replaced by the code of the method.
