# Generic arguments

A type expression can contain generic arguments after the type name.

```shade
box<i32> numbers;
```

- The number of arguments must equal the number of generic parameters.
- Generic arguments can be nested: `box<box<i32>>`. No space is needed between the closing brackets.
- Generic types and functions are monomorphized: the compiler creates a separate version for each combination of arguments.

For the difference between generic arguments and a comparison with `<`, see [Shift operators and generics](../lexical-structure.md#shift-operators-and-generics).

## Allowed types

This section does not hold for [SIMD types](../types/simd.md), such as `simd128<f32>`: their argument is always a number type without modifiers.

Every type that a variable can have can be a generic argument, including its modifiers: primitive types, structs, enums, arrays, function types, and types with `ref`, `ptr`, `owned ref` or `const`. `var` is not a type, so it cannot be an argument.

```shade
box<color>                  // an enum
box<point[]>                // an array
box<owned ref node>         // a type with modifiers
box<ref func(i32) -> i32>   // a function type
box<var>                    // error
```

A [private](../modules.md#visibility) type can be an argument wherever its name can be used, also for a function or struct of another module. The private fields and methods of that type remain out of reach for the generic code.

```shade
module app {
    private struct secret { }
    lib::list<secret> items;    // ok: secret is visible here
}
```

## When two types are the same

Two generic types are the same if they are the same struct and all their arguments are exactly the same, including modifiers. This holds for the whole program, also across files. Different types are unrelated, and nothing is converted between them.

```shade
box<i32> a = { value = 5 };
box<i64> b = a;                     // error
box<const i32> c = a;               // error
box<i64> d = { value = a.value };   // ok: only the number is converted
```

## Combining modifiers

If a modifier is written before `T`, and the argument already has modifiers, they are combined into one valid type:

| Written | `T` is | Result |
|---|---|---|
| `ref T` | `point` | `ref point` |
| `ref T` | `ref point` | `ref point` |
| `ref T` | `ref func()` | `ref func()`, because a function value is already a reference |
| `ref T` | `owned ref node` | `ref node`, which refers to the owned object |
| `ref T` | `const point` | `const ref point` |
| `const T` | `ref point` | `const ref point` |
| `ref T` | `i32[]` or `owned i32[]` | `i32[]`, because a dynamic array is already a reference |
| `owned T[]` | `ref point` | `owned (ref point)[]`, which does not own the points |
| `owned T[]` | `owned ref node` | `owned ref node[]` |
| `T[]` | `owned ref node` | `const ref node[]`: without `owned`, an array in generic code never owns anything |

A combination that has no meaning is a compile error, such as `ref T` if `T` is `ptr point`. `ptr T` is an error if `T` is a `ref`, `owned ref`, array or `string`: there is no pointer to a reference, or to a value that needs its length. If `T` is a `ptr point`, `ptr T` is a [`ptr ptr point`](../types/references.md#pointers-to-pointers). See [Modifiers](../types/type-expressions.md#modifiers) for the valid types.

```shade
struct list<T> {
    func get(u64 i) -> ref T { }
}

list<point> a;              // get gives a ref point
list<owned ref node> b;     // get gives a ref node
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Wrong number of arguments | The number of generic arguments differs from the number of generic parameters of every struct with that name | compile |
| Arguments for something that is not generic | Generic arguments follow the name of a type that has no generic parameters, such as `i32<u8>` | compile |
| `var` as an argument | A generic argument is `var` | compile |
| Different types | A value of a generic type is used where the same struct with other arguments is required, as in `box<i64> b = a;` if `a` is a `box<i32>` | compile |
| Combination without a meaning | A modifier before `T` cannot be combined with those of the argument: `ref T` if `T` is a `ptr`, or `ptr T` if `T` is a `ref`, `owned ref`, array or `string` | compile |

For the use of a private type as an argument, see [Modules](../modules.md#errors).
