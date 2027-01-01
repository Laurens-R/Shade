# Arrays

- `T[n]` is an array with a fixed number of elements. `n` is an integer value of at least 1 that is known during compilation: a literal, a [`sizeof`](../expressions.md#size-of-a-type), an explicit [conversion](conversions.md#explicit-conversions) of such a value or of an [enum value](enums.md#enums) to an integer type, such as `i32(color::blue)`, or a calculation with these and with [constants](../variables.md#constants): `const` variables that have such a value. In generic code, it can [depend on a generic parameter](../generics/using-parameters.md#sizes-that-depend-on-a-generic-parameter).
- `T[]` is a dynamic array. Its size is chosen at runtime, when the array is created, and cannot change afterwards.

A fixed array is a value: its elements are stored in the variable or field itself. A dynamic array is always a reference to elements that are stored elsewhere, without writing `ref`. The modifiers before an array therefore belong to its elements, see [Modifiers](type-expressions.md#modifiers-of-an-array).

An array value is created in one of two ways:

```shade
i32[3] a = { 1, 2, 3 };
owned i32[] b := { 1, 2, 3 };       // size 3
owned i32[] c := i32[n];            // n elements with the value zero
```

- A list in braces gives the elements in order, without a comma after the last one. For a fixed array, the number of elements must equal the size of the array.
- `T[n]` creates a dynamic array of `n` elements, each with the [zero value](../variables.md#zero-value) of `T`. `n` can be any integer expression. A negative size is a runtime error, or a compile error if the compiler can see it. Size 0 gives an empty array, which is not `null`.
- If there is no memory left for a dynamic array, it is a runtime error.

The elements in a list follow the same rules as the arguments of a [call](../functions.md#passing-arguments). A `ref` element refers to the value, without any notation. An `owned ref` element needs `new`, `null`, a call that returns an `owned ref`, or a move with `<-`.

```shade
owned (ref node)[] a := { p, q };               // refers to p and q
owned ref node[] b := { new node(1), <- n };    // n cannot be used afterwards
owned ref node[] c := { n };                    // error: a move is required
owned ref node[] d := { make() };               // ok: there is no variable that is moved
```

For a new array of references, the modifiers of the elements come before the type name. All elements are null.

```shade
owned ref node[] a := owned ref node[n];
owned (ref node)[] b := ref node[n];
```

## Ownership

`owned T[]` owns the array: it is released automatically when its owner goes out of scope. `T[]` without `owned` only refers to an array that something else owns. The two differ in the same way as `owned ref` and `ref`.

A new array needs an owner, so it can only go to an `owned T[]`. The same holds for an `owned T[]` that a call returns. The exception is a parameter: a new array or a list can be passed to a `T[]`, and is released at the end of the statement.

```shade
func sum(i32[] items) -> i32 { }

owned i32[] a := i32[n];    // a owns the array
i32[] b := a;               // b refers to the same array
i32[] c := i32[n];          // error: the new array has no owner
owned const i32[] d := { 1, 2 };    // owned, and cannot be changed

sum(a);                     // no copy; a stays the owner
sum({ 1, 2, 3 });           // ok: released after the call
```

A `T[]` can also refer to a fixed array:

```shade
i32[5] values;
i32[] all := values;        // lengthof(all) is 5
```

`owned` holds for everything inside the array as well: `owned ref node[]` owns the array and its nodes, and `owned i32[][]` owns all rows. Only parentheses separate the two: `owned (ref node)[]` owns the array, but not the nodes.

An array with owned elements can only be lent as `const`: an `owned ref node[]` as a `const ref node[]`, and an `owned i32[][]` as a `const i32[][]`. Otherwise an element could be made to refer to something that the array does not own. A single row can be lent as an `i32[]`.

```shade
func draw(const ref node[] items) { }
func change(ref node[] items) { }

owned ref node[] nodes := { new node(1), new node(2) };
draw(nodes);                // ok; nodes stays the owner
change(nodes);              // error
```

## Using an array

An element is accessed with `items[i]`. The first element has index 0. The index must have an integer type. No other type is converted to one automatically, so write `items[i32(x)]` for a floating-point number.

Access is always bounds-checked, in debug and release builds:

- An index that the compiler can see is out of bounds is a compile error.
- Any other index that is out of bounds stops the program with a runtime error.

```shade
i32[5] items;
items[10];      // compile error
items[i];       // runtime error if i is greater than 4
```

The [operators](references.md#value-and-address) work as for every other value and reference:

- `=` copies the elements into the existing array. The numbers of elements must be equal: a difference is a runtime error, or a compile error if the compiler can see it. An element that is a `ref` or `ptr` is copied as a [field](../structs.md#copying-and-moving) is: it then refers to the same thing. Elements that cannot be copied can only be moved. A dynamic array can be copied to a fixed one, and the other way around.
- `:=` makes a `T[]` refer to another array. For an `owned T[]`, only a new array, a list and `null` are allowed after it.
- If the old elements have a destructor, they are destroyed after the new elements are in the array. A destructor that uses the array therefore sees the new ones.
- `<-` moves an array without copying. If the target is an `owned T[]`, `a <- make();` is therefore faster than `a = make();`, which puts each element in the existing array. Use `=` if other references to the array must see the new elements, because `<-` releases the old array.

As for every reference, `=` cannot be used in the [declaration](references.md#in-a-declaration) of a dynamic array.

```shade
owned i32[] d := i32[lengthof(c)];
d = c;                      // copies the elements
d := { 1, 2 };              // the old array is released
d = { 3, 4 };               // changes the elements
d = { 5 };                  // error: d has 2 elements
owned i32[] e <- c;         // move; c cannot be used afterwards
owned i32[] f := c;         // error: use <-
```

Arrays of [SIMD values](simd.md#calculating-with-arrays) can be calculated with as a whole, and so can those of an [alias](aliases.md) of such a type. No other array can.

`lengthof(items)` gives the number of elements of a fixed or dynamic array, as a `u64`. For a [string](primitive-types.md#strings), it gives the number of characters.

The elements of an array can be arrays themselves, with any number and combination of `[]` and `[n]`. Indexes follow the order in which the brackets are written.

```shade
i32[3][4] grid;     // 3 rows of 4 elements
grid[2][3];         // the last element

owned i32[][] rows;     // dynamic; every row can have its own size
owned i32[][4] lines;   // dynamic; every row has 4 elements
```

When an array value is created with `T[n]`, all brackets directly after the type name belong to the new array. Use parentheses to index it directly.

```shade
owned i32[][]  a := i32[n][m];      // n rows of m zeros
owned i32[][4] b := i32[n][4];      // n rows of 4 zeros
(i32[n])[4];                        // element 4 of a new array
```

The first size always gives a dynamic array. The brackets after it determine the type of its elements:

| Brackets | Elements |
|---|---|
| a size that is known during compilation, with the same rules as in a type | a fixed array, so `i32[n][4]` is always an `i32[][4]` |
| any other size | a new dynamic array of that size |
| `[]` | a dynamic array that is null |

After a `[]`, only another `[]` or a size that is known during compilation can follow. These are then only a part of the type, because the arrays that they describe do not exist yet. No elements are created behind a `[]`, so their type needs no zero value.

```shade
owned i32[][]    c := i32[n][4];    // error: it is an i32[][4]
owned i32[][]    d := i32[n][];     // n rows that are null
owned i32[][][4] e := i32[n][][4];  // n rows that are null
i32[n][][m];                        // error: m would not be used

d[0] := { 1, 2, 3 };                // every row gets its own size
d[1] := i32[10];
i32[] row := d[1];                  // refers to the row
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Invalid fixed size | The size in a type `T[n]` is not an integer, is less than 1, or is not known during compilation | compile |
| Wrong number of elements | The list for a fixed array has more or fewer elements than the size of the array | compile |
| List for another type | A list of elements is used for a type that is not an array, such as a struct | compile |
| Array is not known | A list of elements is used in a place that does not determine the type, such as an operand, the initial value of a `var` or a `foreach` with a `var` | compile |
| Comma after the last element | The list ends with a `,` | compile |
| Invalid element | An element in the list cannot be [converted automatically](conversions.md#automatic-conversions) to the element type | compile |
| Invalid size of a new array | The size in an array value `T[n]` is not an integer expression | compile |
| Missing size | The first brackets of an array value are empty, as in `i32[]` | compile |
| Negative size | A size in an array value `T[n]` is less than 0 | compile, runtime |
| Invalid size of the elements | A size after the first one in an array value is known during compilation, and is less than 1 | compile |
| Size is not used | A size that is not known during compilation follows a `[]`, as in `i32[n][][m]` | compile |
| No memory left | There is no memory left for a new dynamic array or a copy of one | runtime |
| Index is not an integer | The index of an array, [string](primitive-types.md#strings) or [`ptr`](references.md#index-on-a-pointer) has another type, such as an `f64`, `bool` or `char` | compile |
| Index out of bounds | An index is negative, or not less than the number of elements | compile, runtime |
| Array cannot be copied | `=` is used with an existing array whose elements cannot be [copied](../structs.md#copying-and-moving) | compile |
| Different number of elements | `=` is used with an array or list that has another number of elements than the target | compile, runtime |
| New array without an owner | A new array or a list goes to a `T[]` that is not `owned`, and is not a parameter | compile |
| `:=` for an array that has an owner | An existing array is assigned to an `owned T[]` with `:=` | compile |
| Array with owned elements is lent without `const` | An `owned ref T[]` is used for a `ref T[]`, or an `owned T[][]` for a `T[][]` | compile |
| Invalid use of `lengthof` | The value is not an array, a [SIMD value](simd.md#elements) or a string | compile |

For elements without a zero value, see [Variables](../variables.md#errors). For an array that is null or has been moved, see [Null and references](references.md#errors).
