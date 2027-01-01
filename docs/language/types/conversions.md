# Literals and conversions

## Types of literals

A number literal takes the type that its context requires, if its value fits in that type. If it does not fit, it is a compile error.

```shade
u8  a = 10;     // 10 is a u8
u8  b = 300;    // error: 300 does not fit in a u8
f32 c = 1.5;    // 1.5 is an f32
i32 d = 1.5;    // error: floating-point literal for an integer
i32 e = 2.0;    // error, also without a fraction
i32 f = i32(1.5);   // 2
```

A floating-point literal cannot be used where an integer is required. The automatic [rounding](#automatic-conversions) only applies to values that are not literals.

In a calculation with only literals, every literal takes the required type before the calculation. If a floating-point type is required, a division therefore keeps its fraction:

```shade
f64 d = 3.0;
d * (1 / 2);        // 1.5: 1 / 2 is 0.5

i32 n = 3;
n * (1 / 2);        // 0: 1 / 2 is 0
```

A shift has the type of its left operand, so a literal there takes the type that is required for the result. The right operand plays no part:

```shade
i32 n = 3;
i32 bit = 1 << n;       // 1 is an i32
u8 flags = 0;
flags |= 1 << n;        // 1 is a u8
var b = 1 << n;         // 1 is an i64: no type is required
```

A `bool` in a calculation [takes the type of the number next to it](../expressions.md#operands-of-different-types), so it does not determine a type. If that number is a literal, both get the required type:

```shade
bool t = true;
i32 a = t * 10;         // t and 10 are an i32
var b = t * 10;         // t and 10 are an i64: no type is required
```

If the context does not require a type, as with `var`, the literal gets a default type:

| Literal | Default type |
|---|---|
| Integer, in any notation | `i64` |
| Floating point | `f64` |
| `true`, `false` | `bool` |
| Character | `char` |
| String | `string` |

A character literal takes a number type if the context requires that. In a calculation, it is always a number, as an integer literal with the code point of the character:

```shade
var a = 'b';            // a char
char b = 'b';           // a char
u8 c = 'b';             // 98
u8 d = '€';             // error: 8364 does not fit in a u8
u8 e = c - 'a';         // 1: 'a' is a u8
var f = 'a' + 1;        // 98, an i64
char g = 98;            // error: write char(98)
```

A literal that does not fit in its default type is a compile error. Write the type instead:

```shade
var a = 0xFFFFFFFFFFFFFFFF;     // error: does not fit in an i64
u64 b = 0xFFFFFFFFFFFFFFFF;     // ok
```

## Conversions

### One set of rules

Every expression results in a value with a type. If the place where that value goes requires another type, the rules in this section decide whether and how it is converted.

These rules are a property of the type system. They are the same everywhere in the language: for an initial value, an assignment, an argument, a `return`, a field, an array element and an operand. No part of the language has conversion rules of its own. An operator only decides which type its operands need, see [Operands of different types](../expressions.md#operands-of-different-types).

### Automatic conversions

| From | To | Automatic? |
|---|---|---|
| integer | integer | if every value of the type fits in the target type |
| integer | floating point | always; precision can be lost |
| floating point | integer | always, except for a [literal](#types-of-literals); the value is rounded to the nearest integer |
| `f32` | `f64` | always |
| `f64` | `f32` | always; the value becomes the nearest `f32`, or infinity if it is too large for one |
| `char` | `string` | always; the character itself |
| number, `bool` | `string` | always, except for a `ptr u8`; the value becomes text, see [Strings](primitive-types.md#strings) |
| `string` | number | never, because the text may not contain a valid number |
| number | `bool` | always; `true` if the number is not 0 |
| `bool` | number | always; `false` is 0 and `true` is 1 |
| `ptr`, `string`, `T[]` | `bool` | always; `true` if the value is not `null` |
| `ref` | `bool` | always; follows the underlying value if that converts to `bool`, and is otherwise `true` if the reference is not `null` |
| `T[]` | `T[n]` with the same elements | always; the elements are [copied](arrays.md#using-an-array). A different number of elements is a runtime error. |

A `ptr bool` can be both a value and an address where a `bool` is required. In a condition, and as an operand of `!`, `&&` and `||`, it tells whether the address is not `null`, as every other `ptr`. Everywhere else, it gives the value:

```shade
bool x = false;
ptr bool p := x;
if (p) { }          // true: p refers to something
bool b = p;         // false: the value of x
```

Every other conversion must be written explicitly.

Between integers, this means:

| From | Converts automatically to |
|---|---|
| `u8` | `u16` `u32` `u64` `i16` `i32` `i64` |
| `u16` | `u32` `u64` `i32` `i64` |
| `u32` | `u64` `i64` |
| `i8` | `i16` `i32` `i64` |
| `i16` | `i32` `i64` |
| `i32` | `i64` |
| `u64` `i64` | none |

```shade
i32 count = 3;
f64 price = 1.2;

i32 total = count * price;      // 3.6 is rounded to 4

func show(i32 x) { }
show(price);                    // 1.2 is rounded to 1
```

A value exactly halfway between two integers is rounded to the even one, as is the default in IEEE 754: 1.5 and 2.5 both become 2, and 3.5 becomes 4.

An explicit conversion rounds in the same way: `i32(1.6)` is 2.

NaN ("not a number") becomes 0.

### Examples between integers

```shade
i32 a = 10;
i64 b = a;      // every i32 fits in an i64
i16 c = a;      // error: the value may not fit
u32 d = a;      // error: the value may be negative
```

### Explicit conversions

An explicit conversion uses the name of the target type, followed by the value in parentheses:

```shade
i16 c = i16(a);
f32 x = f32(a + b) / 2;
```

Besides every [automatic conversion](#automatic-conversions), these can be written explicitly:

- between all number types
- between numbers and [enums](enums.md#enums)
- between integers and `char`. `char(n)` gives � if `n` is no valid [character](primitive-types.md#characters). A floating-point number must be converted to an integer first.
- from an integer to a `ptr`, as a [raw address](references.md#raw-addresses). A floating-point number or a `bool` must be converted to an integer first: `ptr(u64(f))`.
- from a `string` or an array to a `ptr`, as its [bare address](references.md#the-bare-address-of-a-string-or-array)
- from a `ptr u8` to a `string`, see [Texts of C](#texts-of-c)

[SIMD values](simd.md#conversions) have explicit conversions of their own. An [alias](aliases.md#conversions) is converted to and from its original type automatically.

Every other explicit conversion is a compile error. Text cannot be converted to a number, because it may not contain a valid one. Use a library function, which can report that.

```shade
string s = string(5);   // "5"
i32 n = i32("12");      // error
```

A literal, or a calculation with only literals, takes the target type if it fits in that type. Otherwise it gets its default type first, and is then converted. A character literal becomes the character itself in a `string`.

```shade
f64(1 / 2);                 // 0.5
u64(0xFFFFFFFFFFFFFFFF);    // ok: fits in a u64
u8(300);                    // 44: an i64 that keeps its lowest bits
i32(1.5);                   // 2
string('b');                // "b"

u8 c = 'b';
string(c);                  // "98"
```

The result always has the target type, so it is no longer a literal: `i32(5) + u` is an error if `u` is a `u32`.

When the value does not fit:

- An integer keeps its lowest bits: `u8(a)` gives 44 if `a` is 300.
- A floating-point value outside the range of an integer type becomes the nearest limit of that type.

### Texts of C

A text in C is a `char *`: the address of the first byte, without a length. In Shade, that is a `ptr u8`. `string(...)` copies such a text to a new `string`:

```shade
ptr u8 raw := getenv("HOME");
string home = string(raw);      // a copy of the text
string first = string(raw[0]);  // the first byte as a number, such as "47"

string s = raw;                 // error: write string(raw) or raw[0]
"home: " + raw;                 // error
```

- The text ends before the first null character. Without one, the result is not defined.
- A `string` is always valid UTF-8. Each sequence of bytes that is not valid becomes one replacement character �. To keep such bytes as they are, copy them to an array of `u8`.
- If the address is null, the string is null too.
- The original is not changed or released.
- A `ptr u8` is never converted to a `string` automatically, because it is not clear whether the text or the first byte is meant. This only holds for a `ptr u8`, including a `const` one. Every other `ptr` to a number behaves as that number.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Text of C without `string( )` | A `ptr u8` is used where a `string` is required, or next to a string with `+` | compile |
| Literal does not fit | The value of a number or character literal does not fit in the type that the context requires, as in `u8 b = 300;` | compile |
| Literal does not fit in its default type | No type is required, and the literal does not fit in an `i64` or `f64` | compile |
| Floating-point literal for an integer | The context requires an integer, also if the literal has no fraction, as in `i32 e = 2.0;` | compile |
| Integer may not fit | An integer is used where another integer type is required that does not contain every value of its type, as in `i16 c = a;` if `a` is an `i32`. Also for the result of a [compound operator](../expressions.md#assignment-operators), as in `c += a;` | compile |
| Text for a number | A `string` is used where a number is required | compile |
| Missing explicit conversion of a character | A `char` is used where a number is required, or a number that is not a character literal where a `char` is required | compile |
| No conversion to `bool` | A struct, enum, `char` or `T[n]` is used where a `bool` is required | compile |
| No automatic conversion | A value has another type than is required, and the [table](#automatic-conversions) has no row for the two types | compile |
| No explicit conversion | A value is converted explicitly, and no conversion exists between the two types, as in `i32("12")` | compile |
| Wrong number of values | There is more than one value between the parentheses, as in `i32(1, 2)` | compile |

Not an error: an explicit conversion of a number that does not fit, the loss of precision, and the conversion of NaN to an integer. Each of them has a defined result.

For the conversion of a number to an enum, see [Enums](enums.md#errors).
