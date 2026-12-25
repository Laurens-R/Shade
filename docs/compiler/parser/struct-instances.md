# Instances of generic structs

A generic struct is only a template. Each combination of arguments that is used gives an *instance*: a separate `type_definition` in which every generic parameter has been replaced, with its own fields, methods, size and layout. Creating one is called monomorphizing.

Arguments are *complete* if they contain no placeholder at any level, also not in the [size of an array](type-expressions.md#sizes-with-a-generic-parameter). `box<i32>` gives an instance. `box<T>` in a generic struct does not: it keeps referring to the template, with `T` in `generic_arguments`, until `T` is known.

## Finding or creating an instance

`type_expression_parser` asks `instance_parser` for the instance as soon as it has parsed a type with complete arguments. If `program_structure` already has it, that one is used. The type expression then refers to the instance, and has no `generic_arguments` of its own. There is therefore exactly one instance for each combination, and two types are the same if they point to the same `type_definition`.

| Field of an instance | Contents |
|---|---|
| `generic_type` | The template it was made from |
| `generic_arguments` | The arguments, in the order of the parameters |
| `generics`, `generic_parameters` | Empty |
| `is_generic_type` | `false` |
| `origin` | An `instance_origin`: the place of the first use, what needed the instance, and its level. See [Errors in an instance](#errors-in-an-instance) and [Limits](#limits). |
| `related_token_capture`, `related_module`, `is_private`, `attributes` | The same as in the template |

The name of an instance is written as in the source, with the full path of every type in it and in a fixed form: `m::box<ref a::x, i32[3]>`. The modifiers are in the order `owned const ref ptr`, there is one space after each modifier and each `,`, and the size of an array is a decimal number. Two combinations therefore have the same name only if they are the same. The path of a method follows from it: `m::box<i32>::get`. In `path_utils`, a `::` between `<` and `>` does not divide a path.

## Fields and signatures

`type_definition::monomorphize` makes the instance from the template. It uses `fill_in_generics` for the types of the fields, and for the parameters and return types of the methods. `fill_in_generics` also combines the modifiers, see [Generics](../../language/generics/arguments.md#combining-modifiers). A combination without a meaning is an error. The size of an array that depends on a generic parameter is calculated afterwards, see [Sizes with a generic parameter](type-expressions.md#sizes-with-a-generic-parameter).

An instance can be needed before its template is complete, because a field can use any struct. The work is therefore divided over pass 2:

1. While the fields of all structs are parsed, an instance is only registered, without contents. The only exception is an instance of which the [size is needed early](definitions.md#sizes-that-are-needed-early).
2. When the fields of all templates are known, the fields of these instances are filled in. Only then is the layout of all structs calculated.
3. When the signatures of all functions are known, those of the methods of these instances are filled in.
4. When the default values of all templates are known, the [default values with a list](definitions.md#default-values-with-a-list) of these instances are parsed.
5. From then on, a new instance is filled in immediately.

`instance_queue` in `program_structure` keeps the instances that still need one of these steps.

The types in the signature of a method only get instances of their own when the method is first called. A method such as `func wrap() -> box<box<T>>` would otherwise need a new type for each new type, also if it is never used.

An instance is always registered before its contents are filled in. A `node<i32>` with a field of the type `ref node<i32>` therefore finds itself, and does not start again.

An instance that is needed by another instance is one level deeper. At more than 64 levels, the error is logged once, and no more instances are created for other instances. The same happens if the name of an instance becomes longer than 65536 characters, because a name that doubles at each level would use all memory before level 64.

A struct that contains itself through an argument, as in `struct a { box<a> x; }`, is found in step 2 by `contains_by_value`, as for every other struct.

## Method bodies

The body of a method of a template is parsed once with the placeholders. This reports every error that does not depend on a generic parameter, also if the struct is never used. The AST of the template is only used by the [code analysis](../code-analysis.md#which-code), for the same purpose. No code is generated for it.

The body of a method of an instance is parsed again from the same tokens, with the same `function_parser::parse_body`. The only difference is what the name of a generic parameter means: `generic_scope` gives the argument of the instance instead of a placeholder. The modifiers and arrays around the name are combined with the argument in the same way as in `fill_in_generics`. All types in the body, including those of every part of a [chain](chains.md#chains), are then known. Names are looked up in the module of the template, because the instance has the same `related_module`.

This is only done for methods that are used:

- A method is used if a call to it is parsed in an ordinary function, in a method of an ordinary struct, or in a method of an instance. It does not matter whether that code is ever executed. A call in the body of a template does not count.
- The first use puts the method in a queue. The queue is processed after the bodies of all ordinary functions. A body from the queue can add new methods to it. Those are handled first, in the order of the source, so that code that keeps needing new instances reaches the [limit](#limits) quickly. This continues until the queue is empty.
- A destructor is put in the queue when its instance is created, because it is always checked.
- A constructor is used if it is called, or if a [zero value](expressions.md#zero-values) needs it.
- A method with generic parameters of its own is not parsed again for an instance alone: it also needs the arguments of a call, see [Instances of generic functions](function-instances.md#instances-of-generic-functions).
- The signature is known before the body is parsed, so methods can call each other and themselves.
- If the template has an error in its signature or body, the body is not parsed again for instances. The same error would otherwise be reported for each type.

## Errors in an instance

The error must be reported at the [place of use](../../language/generics/using-parameters.md#when-errors-are-found), but the parser only knows the position in the generic code. `compile_context` translates it, so the parsers do not have to know whether they work on an instance:

- Every instance, and every method in the queue, keeps the position of its first use. If that use is in an instance itself, it takes over the position of that instance. The position is therefore always outside generic code.
- While the contents of an instance are filled in or a body is parsed for it, this position and the name of the instance are set in `compile_context`.
- `log_error` then uses that position, and puts the name and the original position in the message:

```text
40:5  `list<point>::sort` cannot be used: This operator cannot be used with the type `point` (12:20).
```

If the generic code is in another file, the name of that file comes first: `(shapes/list.shade:12:20)`.

There is only one instance for each combination, and each body is parsed once for it. An error is therefore reported once for each type. It marks both the instance and the code that uses it, see [Definitions with an error](ast.md#definitions-with-an-error).

## Limits

Every instance keeps its level. An instance that is created in ordinary code has level 1. One that is created while another instance is filled in, or while a body is parsed for it, has the level of that instance plus one. Above 64, see [Limits](../../language/generics/declarations.md#limits), no instance is created, and an error names the types involved. An instance that already exists does not count again.
