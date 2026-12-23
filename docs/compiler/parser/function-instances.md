# Instances of generic functions

A generic function is a template too. Each combination of arguments that is used gives an instance: an ordinary `function_definition` without generic parameters. It is stored in the same place as every other function: in the module of the generic function, or for a method in its struct, and under its path in `program_structure`. No other place keeps information about instances. After pass 2, the later steps only have to skip the templates, for which `is_generic` is `true`.

| Field of an instance | Contents |
|---|---|
| `name` | The name with its arguments, in the same form as for a struct: `max<u8>`. The path follows from it: `m::max<u8>`. |
| `generic_function` | The function it was made from |
| `generic_arguments` | The arguments, in the order of the parameters |
| `origin` | The same as for an instance of a struct, see [Errors and limits](#errors-and-limits) |
| `generic_parameters` | Empty |
| `arguments`, `return_type`, `this_type` | Those of the generic function, filled in with `function_definition::fill_in_generics` |
| `related_token_capture`, `related_module`, `related_type`, `is_private` | The same as in the generic function |
| `variables`, `ast` | Empty, until its body is parsed |

Instances of different functions can have the same path. They are then overloads, as for every other function:

```shade
func print<T>(T x) { }
func print<T>(T[] x) { }

i32 a = 1;
owned i32[] b := { 1, 2 };
print(a);                   // print<i32>(i32)
print(b);                   // print<i32>(i32[])
```

A name in the source never contains `<`, so looking up `print` gives the two templates and not their instances.

## Finding or creating an instance

The type checker gives the generic function and its arguments. If they are [complete](struct-instances.md#instances-of-generic-structs), `instance_parser` looks for a function with the path of the instance that was made from the same `generic_function`. If there is none, it adds one to the program structure. The instance is registered before its body is parsed, so a function that calls itself with the same arguments finds itself.

Calls only occur in bodies. All signatures are known by then, so an instance of a function gets its signature immediately. It does not have to wait, as an instance of a struct does.

The node of the call refers to the instance in `related_function_definition`, and its type is the return type of the instance. The same holds for a function that is used as a value.

In the body of a template, no instance is created, even if the arguments are complete. The node then refers to the generic function, and has the return type with the arguments filled in.

## Methods with their own generic parameters

Such a method in a generic struct gets its arguments in two steps:

```text
m::box::map<U>                template, with T and U
m::box<i32>::map<U>           method of an instance: T is known, but it is still generic
m::box<i32>::map<string>      instance of that method: everything is known
```

Each step refers to the one before it in `generic_function`. The instance is a method of `m::box<i32>`, so it can use the private members of that struct.

## Bodies

The body is parsed again from the same tokens, in the same way and through the same queue as the [body of a method](struct-instances.md#method-bodies). The queue only contains the work that still has to be done. An instance is put in it when it is created, also if the function is only used as a value.

`generic_scope::find_argument` gives the argument for a name: first from the function, and then from its struct. A body therefore knows both `T` and `U` in the example above. If the template has an error in its signature or body, at any step of `generic_function`, the body is not parsed again.

## Errors and limits

Errors are reported at the place of use, as described in [Errors in an instance](struct-instances.md#errors-in-an-instance), with a name such as `m::max<point>`. Each body is parsed once for each combination of arguments, so an error is reported once for each of them.

Structs and functions count together for the [limit](../../language/generics/declarations.md#limits) of 64 levels, because they can need each other: `f<T>` can call `f<box<T>>`. `type_definition` and `function_definition` therefore both have an `origin`, with the same contents. The limit on the length of a name is also the same.
