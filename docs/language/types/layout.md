# Layout

The memory layout of a struct is the same as in C, so a struct can be exchanged with C directly.

- Fields are placed in declaration order.
- Each field is aligned to the alignment of its own type. For a primitive number this is its size.
- A [SIMD value](simd.md) takes 16 or 32 bytes, and its alignment is always 16. Its elements are stored in order, as in an array.
- An [alias](aliases.md) is stored as its original type, also for its alignment.
- The size of the struct is rounded up to its largest alignment.
- An empty struct takes 0 bytes, also as a field. Standard C has no empty struct; GCC and Clang do the same in C.
- Two variables never have the same address, also if they take 0 bytes. Two fields or elements of 0 bytes can have the same address, so `a.x :== a.y` can be true for them.

```shade
struct sample {
    u8  a;      // offset 0
    i32 b;      // offset 4
    u8  c;      // offset 8
}               // 12 bytes
```

A `string` and a dynamic array, owned or not, each take 16 bytes: an address and a length, as in a `ref`. The text or the elements are stored separately.

A type must fit in a 64-bit address space. A struct or fixed array that is larger is a compile error.

## Functions

A [function as a value](../functions.md#functions-as-values), such as a `ref func(i32) -> i32`, also takes 16 bytes: the address of the code that is called, and the address of an object.

- For a lambda, the object is the struct with its captured variables. It starts with the address of the code that releases it. An `owned ref func` uses that address, because its type does not tell which lambda it owns.
- For every other function, there is no object, and its address is null.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Type is too large | A struct or fixed array does not fit in a 64-bit address space | compile |

For a struct with an infinite size, see [Structs](../structs.md#errors). For a struct that does not match its counterpart in C, see [Functions](../functions.md#errors).
