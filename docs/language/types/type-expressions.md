# Type expressions

A type expression is used wherever a type is written: variable declarations, parameters, return types and fields.

```ebnf
type_expression = [ "owned" ] [ "const" ] [ "ref" ] [ "ptr" ]
                  type_name [ generic_arguments ]
                  { "[]" | "[" array_size "]" } ;
```

The modifiers are optional, but their order is fixed: `const` or `owned` comes before `ref` or `ptr`. `ref const i32` is an error. The grammar accepts more than is valid; see [Modifiers](#modifiers) for the allowed combinations.

Examples:

| Type expression | Meaning of the parts |
|---|---|
| `i32` | plain type |
| `const i32` | constant |
| `ref i32` | reference |
| `ptr i32` | pointer |
| `const ref i32` | constant, reference |
| `const ptr i32` | constant, pointer |
| `owned ref i32` | owning, reference |
| `i32[5]` | array with a fixed size of 5 elements |
| `i32[]` | dynamic array |
| `ref i32[5]` | reference to an array with a fixed size of 5 elements |

The type name can be a primitive type, or the [path](../modules.md#paths) of a struct or an enum. For the type of a function, see [Functions as values](../functions.md#functions-as-values).

## Modifiers

**`owned`** means unique ownership.

- A value has exactly one owner.
- The value is released automatically when its owner goes out of scope.
- `<-` transfers ownership, and `:=` only accepts `new` and `null`. See [Assigning to references](references.md#assigning-to-references) for what happens to the source.

**`ref`** is a safe reference.

- It refers to a valid value, or is [null](references.md#null).
- It is used like the value itself.
- It consists of an address and a size, 128 bits in total. The size makes safety and bounds checks possible.

**`ptr`** is a raw pointer.

- It is a raw 64-bit address, without a size, so access through it cannot be bounds-checked.
- It can be null.
- It is meant for low-level code and for working with C. `ref` is the safer alternative.

**`const`** means that nothing about the variable can change.

- The value cannot be changed.
- For `const ref` and `const ptr`, this applies to both parts: the value cannot be changed through it, and it cannot be pointed at something else.
- Only a `const ref` or `const ptr` can refer to a `const` variable. This also holds for an argument that is passed to a `ref` or `ptr` parameter.
- A `const` variable cannot be moved with `<-`, and neither can a field or element of it.
- A `const` field gets its value where it is declared, in an [initializer list](../structs.md#creating-a-struct-value) or in a constructor, see [Fields in a constructor](../structs.md#fields-in-a-constructor).

```shade
const i32 c = 1;
const ref i32 r := c;   // ok
ref i32 s := c;         // error: c could be changed through s
i32 d <- c;             // error: c cannot be moved
```

**Valid combinations** are `const`, `ref`, `ptr`, `const ref`, `const ptr` and `owned ref`. Every other combination is a compile error, including `owned T`, `owned ptr T`, `owned const ref T` and `ref ptr T`.

**With an array**, `ref`, `ptr` and `owned ref` apply to the array as a whole, not to its elements: `ref i32[5]` is one reference to an array of 5 elements, and takes 16 bytes.

## Inferred types

`var` takes the place of the complete type in a variable declaration, including the modifiers. It cannot be combined with `const`, `ref`, `ptr` or `owned`. An initial value is required.

The operator decides the kind of type:

| Declaration | Type |
|---|---|
| `var a = b;` | a plain value of the type of `b`, without `const`; if `b` is a reference, the type of its underlying value |
| `var a := b;` | a `ref` to the type of `b`, see below |
| `var a := new b(5);` | `owned ref b`, because a new object needs an owner |
| `var a := () { };` | `ref func()`, see [Lifetime of a lambda](../functions.md#lifetime-of-a-lambda) |
| `var a <- b;` | the complete type of `b`, such as `owned ref node` |
| `foreach (var a in b)` | a `ref` to the element type of `b`, see [foreach](../statements.md#foreach) |

```shade
var total = 10;     // i64
var r := total;     // ref i64
var n := new node(5);   // owned ref node
var none;           // error: no initial value
var empty = null;   // error: null has no type
```

With `:=`, the `ref` is [combined](../generics/arguments.md#combining-modifiers) with the modifiers of `b`, in the same way as `ref T`: a `const i32` gives a `const ref i32`, an `owned ref node` gives a `ref node`, and a `ptr` is an error. Write the type for a `ptr`. A function is always a reference, so `var f = twice;` is an error, and `var f := twice;` is not.

`var` cannot be used as the type of a struct field or as the element type of an array. Those types are always written out.

```shade
struct point {
    var x;          // error: write the type
}

var[3] values;      // error: write the element type
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Unknown type | The type name is not a primitive type, a visible generic parameter, or the path of a struct or enum | compile |
| Wrong order of modifiers | `ref` or `ptr` comes before `const` or `owned`, as in `ref const i32` | compile |
| Invalid combination of modifiers | The modifiers are not one of `const`, `ref`, `ptr`, `const ref`, `const ptr` and `owned ref` | compile |
| Change of a `const` | A `const` variable gets a new value after its declaration, the value is changed through a `const ref` or `const ptr`, or that reference is pointed at something else. A constructor can give a value to a [`const` field](../structs.md#fields-in-a-constructor). | compile |
| `var` with a modifier | `var` is combined with `const`, `ref`, `ptr` or `owned` | compile |
| `var` without an initial value | A declaration with `var` has no initial value | compile |
| No type to infer | The initial value of a `var` has no type of its own, such as `null` or an address from `ptr(...)` | compile |
| `var` for a `ptr` | `var a := b;` is used, and `b` is a `ptr` | compile |
| `var` in the wrong place | `var` is used for something other than a variable declaration or the variable of a `foreach`, such as a struct field, the element type of an array or a generic argument | compile |

For a reference to a `const` variable, and for moving one, see [Null and references](references.md#errors). For the size of an array, see [Arrays](arrays.md#errors). For the type of a function, see [Functions](../functions.md#errors).
