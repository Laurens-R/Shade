# Arrays

- `T[n]` is an array with a fixed number of elements. `n` is an integer value of at least 1 that is known during compilation: a literal, or a calculation with literals and `const` variables that have such a value.
- `T[]` is a dynamic array. Its size is chosen at runtime, when the array is created, and cannot change afterwards.

An array value is created in one of two ways:

```shade
i32[3] a = { 1, 2, 3 };
i32[]  b = { 1, 2, 3 };     // size 3
i32[]  c = i32[n];          // n elements with the value zero
```

- A list in braces gives the elements in order, without a comma after the last one. For a fixed array, the number of elements must equal the size of the array.
- `T[n]` creates a dynamic array of `n` elements, each with the [zero value](../variables.md#zero-value) of `T`. `n` can be any integer expression. A negative size is a runtime error, or a compile error if the compiler can see it. Size 0 gives an empty array, which is not `null`.
- If there is no memory left for a dynamic array, it is a runtime error.

An element is accessed with `items[i]`. The first element has index 0.

Access is always bounds-checked, in debug and release builds:

- An index that the compiler can see is out of bounds is a compile error.
- Any other index that is out of bounds stops the program with a runtime error.
- Access through a `ptr` is not checked, because a `ptr` has no size.

```shade
i32[5] items;
items[10];      // compile error
items[i];       // runtime error if i is greater than 4
```

`=` copies all elements, for fixed and dynamic arrays alike. `<-` moves an array without copying. An array whose elements cannot be [copied](../structs.md#copying-and-moving) can only be moved.

```shade
i32[] d = c;        // copy of all elements
i32[] e <- c;       // move; c cannot be used afterwards
```

An array is released automatically when it goes out of scope.

`length(items)` gives the number of elements of a fixed or dynamic array, as a `u64`. It also works for [strings](primitive-types.md#strings).

The elements of an array can be arrays themselves, with any number and combination of `[]` and `[n]`. Indexes follow the order in which the brackets are written.

```shade
i32[3][4] grid;     // 3 rows of 4 elements
grid[2][3];         // the last element

i32[][] rows;       // dynamic; every row can have its own size
i32[][4] lines;     // dynamic; every row has 4 elements
```

When an array value is created with `T[n]`, all brackets directly after the type name are sizes. Use parentheses to index a new array directly.

```shade
i32[][]  a = i32[n][m];     // n rows of m zeros
i32[][4] b = i32[n][4];     // n rows of 4 zeros
(i32[n])[4];                // element 4 of a new array
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Invalid fixed size | The size in a type `T[n]` is not an integer, is less than 1, or is not known during compilation | compile |
| Wrong number of elements | The list for a fixed array has more or fewer elements than the size of the array | compile |
| List for another type | A list of elements is used for a type that is not an array, such as a struct | compile |
| Array is not known | A list of elements is used in a place that does not determine the type, such as an operand or the initial value of a `var` | compile |
| Comma after the last element | The list ends with a `,` | compile |
| Invalid element | An element in the list cannot be [converted automatically](conversions.md#automatic-conversions) to the element type | compile |
| Invalid size of a new array | The size in an array value `T[n]` is not an integer expression | compile |
| Negative size | The size in an array value `T[n]` is less than 0 | compile, runtime |
| No memory left | There is no memory left for a new dynamic array or a copy of one | runtime |
| Index out of bounds | An index is negative, or not less than the number of elements | compile, runtime |
| Array cannot be copied | `=` is used with an existing array whose elements cannot be [copied](../structs.md#copying-and-moving) | compile |
| Invalid use of `length` | The value is not an array or a string | compile |

Not checked: access through a `ptr`.

For elements without a zero value, see [Variables](../variables.md#errors). For an array that is null or has been moved, see [Null and references](references.md#errors).
