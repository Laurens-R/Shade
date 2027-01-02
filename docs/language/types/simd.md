# SIMD types

A SIMD value holds several numbers of the same type. One operation calculates with all of them at the same time.

```shade
simd128<f32> a = { 1.0, 2.0, 3.0, 4.0 };
simd128<f32> b = a * 2.0 + a;       // 3, 6, 9, 12
```

- `simd128<T>` is 128 bits, and `simd256<T>` is 256 bits.
- `T` is the type of the elements: an integer or floating-point type, without modifiers. Any other type is a compile error. In generic code, `T` can be a generic parameter, and a call derives it from the argument.
- Two SIMD types are the same if both the size and the type of the elements are.

| Elements | In a `simd128` | In a `simd256` |
|---|---|---|
| `i8` `u8` | 16 | 32 |
| `i16` `u16` | 8 | 16 |
| `i32` `u32` `f32` | 4 | 8 |
| `i64` `u64` `f64` | 2 | 4 |

Every operation in this chapter gives the same result on every platform. Only the bits of a NaN can differ. An operation that one of the platforms does not have in its processor does not exist in the language, so that nothing is slow without being noticed.

A SIMD value is an ordinary value: it can be a variable, field, element of an array, parameter, return value and generic argument, and a `ref` or `ptr` can refer to it. It cannot be exchanged with [C](../functions.md#exchanging-values-with-c) or the [host](../functions.md#exchanging-values-with-the-host).

## Supported processors

On x64, every program needs a processor with AVX, and a program that contains SIMD types needs AVX2. Otherwise it [cannot be loaded](../../runtime/host-interface.md#checks-while-loading). ARM64 has no such requirement.

## Creating a value

| Form | Result |
|---|---|
| `{ 1.0, 2.0, 3.0, 4.0 }` | the elements in order, where the place determines the type. The number of elements must be right. |
| `simd128<f32>(x)` | each element is the number `x`, which is converted as in `f32(x)` |
| `simd128<f32>()` | each element is 0. This is also the [zero value](../variables.md#zero-value). |

- An element in a list follows the rules for [automatic conversions](conversions.md#automatic-conversions).
- A list, and the forms with parentheses, are [constant expressions](../functions.md#default-values) for a default value if every value in them is one.
- A number is not converted to a SIMD type automatically, except as an [operand](#operators).

```shade
simd128<i32> a = { 1, 2, 3 };       // error: 4 elements are needed
simd128<i32> b = 5;                 // error: write simd128<i32>(5)
simd128<i32> c = simd128<i32>(5);   // 5, 5, 5, 5
```

## Elements

`v[i]` is the element at index `i`. It can be read and changed. The index follows the rules of an [array](arrays.md#using-an-array), also for its bounds. `lengthof(v)` gives the number of elements, as a `u64`.

An element has no address, because the value is usually in a register. A `ref` or `ptr` can therefore not refer to it. `foreach` cannot be used.

```shade
simd128<f32> v;
v[0] = 1.5;
v[1] += 2.0;
v[4];                       // compile error
ref f32 r := v[0];          // error: an element has no address
```

Use these for a few elements. Changing each element separately is slower than using an array of numbers.

## Loading and storing

| Function | |
|---|---|
| `simd_load<simd128<f32>>(items, i)` | a value with the elements of `items` from index `i` |
| `simd_store(items, i, v)` | writes all elements of `v` to `items` from index `i`. It gives no value. |

```shade
func scale(f32[] items, f32 factor) {
    u64 i = 0;

    while (i + 4 <= lengthof(items)) {
        simd_store(items, i, simd_load<simd128<f32>>(items, i) * factor);
        i += 4;
    }

    while (i < lengthof(items)) {     // the last 3 elements at most
        items[i] *= factor;
        i++;
    }
}
```

- `items` is a fixed or dynamic array with exactly the same type of elements, or a `ptr` to such a number. `simd_store` cannot change a `const`.
- The index has any integer type, and does not have to be a multiple of something.
- For an array, all elements must be within its bounds. Otherwise it is a runtime error, or a compile error if the compiler can see it. This is checked once for the complete value, and before anything is written.
- For a `ptr`, the place is that of [`p[i]`](references.md#index-on-a-pointer), and the bounds are not checked.
- An array of SIMD values needs neither of the two: use `items[i]`.

## Operators

The operands have the same SIMD type, and the operator works on each element separately. The result has that type too, except for a [comparison](#comparisons-and-masks).

One of the operands can also be a number. It is converted to the type of the elements [automatically](conversions.md#automatic-conversions), and used for every element. A floating-point number next to integer elements is a compile error, because it would be rounded.

| Operators | Elements |
|---|---|
| `+` `-` | all |
| `*` | `i16` `u16` `i32` `u32` `f32` `f64` |
| `/` | `f32` `f64` |
| `-` before an operand | `i8` `i16` `i32` `i64` `f32` `f64` |
| `&` `\|` `^` `~` | all integers |
| `<<` | `i16` `u16` `i32` `u32` `i64` `u64` |
| `>>` | `i16` `u16` `i32` `u32` `u64` |
| `==` `!=` | all |
| `<` `>` `<=` `>=` | all except `u64` |

- Every other combination is a compile error, such as a division of integers. `%`, `++`, `--`, `&&`, `||` and `!` do not exist for SIMD values.
- The compound operators, such as `+=` and `<<=`, exist for the same elements.
- An integer that does not fit [wraps around](../expressions.md#overflow), and a division by 0 gives infinity or NaN, as for a single number. Neither is ever an error, also not if the compiler could calculate it.
- The right operand of a shift is one integer of any type, which holds for all elements. Only its [lowest bits](../expressions.md#bitwise-operators) count: 4 bits for elements of 16 bits, 5 for 32 and 6 for 64. `>>` keeps the sign of signed elements.
- The precedence is that of the same [operators](../expressions.md#precedence) for numbers.

```shade
simd128<i32> a = { 1, 2, 3, 4 };
simd128<i32> b = a << 2;            // 4, 8, 12, 16
a + 1.5;                            // error: would be rounded
a / 2;                              // error: no division of integers
2.0 / simd128<f32>(4.0);            // 0.5 for each element
```

## Comparisons and masks

A comparison gives a *mask*: a SIMD value of the same size, with unsigned integers of the same width. An element has all bits set if the comparison is true for it, and is 0 otherwise. Comparing two `simd128<f32>` gives a `simd128<u32>`, and two `simd256<i8>` a `simd256<u8>`. With NaN, only `!=` is true.

Masks are combined with `&`, `|`, `^` and `~`. A mask is not a `bool`, and is not converted to one.

| Function | Result |
|---|---|
| `simd_select(mask, a, b)` | the elements of `a` where the mask is true, and those of `b` where it is not |
| `simd_any(mask)` | `true` if the mask is true for at least one element |
| `simd_all(mask)` | `true` if the mask is true for every element |

```shade
simd128<f32> a = { 1.0, 5.0, 3.0, 8.0 };
simd128<u32> is_large = a > 2.0 & a < 6.0;              // error: & comes before >
simd128<u32> is_between = (a > 2.0) & (a < 6.0);        // false, true, true, false
simd128<f32> b = simd_select(is_between, a, simd128<f32>(0.0));     // 0, 5, 3, 0

if (a == b) { }                     // error: a mask is not a bool
if (simd_all(a == b)) { }           // ok
```

- `a` and `b` have the same type, and the mask has the type that a comparison of them gives. One of the two can be a number, as for an operator. Both are always calculated, unlike the branches of `? :`.
- A mask can also be made in another way. `simd_select` then chooses for each bit: that of `a` where the bit of the mask is 1, and that of `b` where it is 0. `simd_any` tells whether any bit is 1, and `simd_all` whether every bit is.

## Functions

These functions are built in. Their names are [keywords](../lexical-structure.md#keywords), so nothing else can have them, and they cannot be used as a value.

| Function | Elements | Result |
|---|---|---|
| `simd_min(a, b)` | all except `i64` and `u64` | `a < b ? a : b` for each element |
| `simd_max(a, b)` | all except `i64` and `u64` | `a > b ? a : b` for each element |
| `simd_abs(v)` | `i8` `i16` `i32` `f32` `f64` | without the sign. The smallest integer stays the same, because its opposite does not fit. |
| `simd_sqrt(v)` | `f32` `f64` | the square root. NaN for a negative number. |
| `simd_floor(v)` `simd_ceil(v)` `simd_trunc(v)` | `f32` `f64` | a whole number: downwards, upwards, and towards 0 |
| `simd_round(v)` | `f32` `f64` | the nearest whole number, and the even one if it is halfway |
| `simd_sum(v)` | all | the sum of all elements, as one number of their type |
| `simd_shuffle(a, positions)` `simd_shuffle(a, b, positions)` | all | see [Shuffling](#shuffling) |
| `simd_cast<simd128<u8>>(v)` | all | the same bits with other elements, see [Conversions](#conversions) |

- `a` and `b` have the same type. In `simd_min` and `simd_max`, one of the two can be a number, as for an operator.
- If an element is NaN, or both are 0 with another sign, `simd_min` and `simd_max` give `b`, as [`min` and `max`](../../runtime/standard-library/math.md) do.
- `simd_round` rounds as a [conversion](conversions.md#conversions) does. `round` of the standard library differs: it rounds away from zero if it is halfway.
- `simd_sum` adds neighbours first, then the neighbours of these results, and so on: `(v[0] + v[1]) + (v[2] + v[3])`. For floating-point numbers, the order matters for the rounding. Integers wrap around.

### Shuffling

`simd_shuffle` makes a value of elements at other positions.

```shade
simd128<i32> a = { 10, 11, 12, 13 };
simd128<i32> b = { 20, 21, 22, 23 };

simd_shuffle(a, { 3, 2, 1, 0 });        // 13, 12, 11, 10
simd_shuffle(a, { 0, 0, 0, 0 });        // 10, 10, 10, 10
simd_shuffle(a, b, { 0, 4, 1, 5 });     // 10, 20, 11, 21
```

- The positions are a list with one integer for each element of the result. With two values, those of `b` follow those of `a`.
- Each position is a constant expression, so that the compiler can choose the fastest instruction. One that does not exist is a compile error.

## Conversions

Nothing is converted between SIMD types automatically. These explicit conversions exist:

| Written | Result |
|---|---|
| `simd128<f32>(v)`, if `v` is a `simd128<i32>` or `simd128<u32>` | each number converted, rounded to the nearest `f32` |
| `simd128<i32>(v)` or `simd128<u32>(v)`, if `v` is a `simd128<f32>` | each number converted, with the same [rules](conversions.md#conversions) as a single one: rounded to the nearest integer, the nearest limit if it does not fit, and 0 for NaN |
| `simd_cast<simd128<u8>>(v)` | the same bits, read as other elements. The size must be the same. The lowest bits of an element come first. |

The same holds for `simd256`. Use `simd_cast` between a signed and an unsigned type of the same width, because that changes no bits.

```shade
simd128<f32> a = { 1.5, 2.5, -1.0, 9.0 };
simd128<i32>(a);                    // 2, 2, -1, 9
simd_cast<simd128<u32>>(a)[0];      // 1069547520: the bits of 1.5
```

## Calculating with arrays

One statement can calculate with all elements of arrays of SIMD values. The result goes directly into an array that exists already.

```shade
func add_scaled(simd256<f32>[] target, const simd256<f32>[] a, const simd256<f32>[] b, f32 factor) {
    target = a * factor + b;
    target += b;
    target = simd_select(a < b, a, b);
}
```

- The calculation is the complete value of `=`, or of a compound operator. The target is a fixed or dynamic array. With `=`, it can also be a fixed array that gets its first value: one that is being declared, or a field in an initializer list.
- At least one operand is an array. All arrays have the same number of elements, including the target. A difference is a runtime error, or a compile error if the compiler can see it.
- Every other operand is a single SIMD value or a number, which is used for each element.
- All [operators](#operators) can be used, and every function that gives a SIMD value: `simd_select`, `simd_min`, `simd_max`, `simd_abs`, `simd_sqrt`, `simd_floor`, `simd_ceil`, `simd_trunc`, `simd_round`, `simd_shuffle`, `simd_cast`, and the conversions between SIMD types. The rules for their types are the same as for single values.
- No other array is made, and no memory is requested: each element of the target is calculated completely before the next one.
- The target, the arrays and all other operands are evaluated once, from left to right, before the first element changes. The errors for `null` and for a different number of elements also come before that.
- The target can be used in the calculation too, as in `a = a * b`.
- Anywhere else, a calculation with an array is a compile error, because its result would need a new array.

```shade
owned simd128<f32>[] c := a * b;    // error: := needs an array that exists
simd128<f32>[8] d = a * b;          // ok, if a and b have 8 elements
total(a * b);                       // error
simd_sum(a);                        // error: use a loop
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Invalid type of the elements | The argument of `simd128` or `simd256` is not an integer or floating-point type, or has a modifier, as in `simd128<bool>` | compile |
| Missing type of the elements | `simd128` or `simd256` does not have exactly one generic argument | compile |
| Processor is not supported | A program is loaded on an x64 processor without AVX, or a program with SIMD types on one without AVX2 | while loading |
| Wrong number of elements | A list for a SIMD value has more or fewer elements than the type | compile |
| Number for a SIMD value | A number is used where a SIMD type is required, and is not an operand | compile |
| Different SIMD types | Two operands or values have different SIMD types, or a value has another SIMD type than is required | compile |
| Operator does not exist for these elements | The table in [Operators](#operators) does not have the combination, such as `/` for an `i32` | compile |
| Floating-point number next to integers | An operand is a floating-point number, and the elements are integers | compile |
| Invalid number of positions | The right operand of a shift is not an integer, such as a SIMD value | compile |
| Mask as a condition | A SIMD value is used where a `bool` is required | compile |
| Invalid mask | The first value of `simd_select` does not have the type that a comparison of the other two gives, or the value of `simd_any` or `simd_all` has no unsigned integers | compile |
| Function does not exist for these elements | The table in [Functions](#functions) does not have the combination, such as `simd_sqrt` for an `i32` | compile |
| Invalid value for a function | A function gets a value that is not a SIMD value, or another number of values | compile |
| Missing type of the result | `simd_load` or `simd_cast` does not have one SIMD type between `<` and `>` | compile |
| Invalid place for loading or storing | The first value of `simd_load` or `simd_store` is not an array or `ptr` with the same type of elements, or `simd_store` would change a `const` | compile |
| Elements out of bounds | An element that is loaded or stored is not in the array | compile, runtime |
| Invalid position | A position of `simd_shuffle` is not a constant integer, or does not exist | compile |
| Wrong number of positions | The list of `simd_shuffle` does not have one position for each element | compile |
| Different sizes | `simd_cast` is used between a `simd128` and a `simd256` | compile |
| No explicit conversion | A SIMD value is converted to a type that is not in the table in [Conversions](#conversions) | compile |
| Address of an element | A `ref` or `ptr` would refer to an element of a SIMD value | compile |
| Calculation with arrays in another place | A calculation with an array is not the value of `=` or a compound operator with an array as the target | compile |
| Different number of elements | The arrays in a calculation, or the target, do not have the same number of elements | compile, runtime |
| Exchanged with C or the host | A type with a SIMD value in it is used in an [external function](../functions.md#external-functions) | compile |

For the index of an element, see [Arrays](arrays.md#errors). For an array that is null, see [Null and references](references.md#errors).

## Not supported

These do not exist yet: calculations that stop at the largest value instead of wrapping around, loading and storing elements that are not next to each other, a multiplication and addition with one rounding, and converting between elements of different widths or between a `simd128` and `simd256`.
