# Expressions

An expression is built from operands and operators. Operands are literals, variables, function calls and expressions in parentheses.

Two operands must always be joined by an operator. `1 2` is an error.

## Precedence

Operators with a higher level bind more tightly.

| Level | Operators | Associativity |
|---|---|---|
| 13 | member access `.`, indexing `[ ]`, postfix `++` `--` | left |
| 12 | unary `!` `~` `-`, prefix `++` `--` | right |
| 11 | `*` `/` `%` | left |
| 10 | `+` `-` | left |
| 9 | `<<` `>>` | left |
| 8 | `&` | left |
| 7 | `^` | left |
| 6 | `\|` | left |
| 5 | `==` `!=` `<` `>` `<=` `>=` `:==` `!==` | none, cannot be chained |
| 4 | `&&` | left |
| 3 | `\|\|` | left |
| 2 | `? :` | right |
| 1 | `=`, `return` | right |

Operators of the same level with left associativity are grouped from left to right: `10 * 20 / 12` equals `(10 * 20) / 12`.

Parentheses override the precedence: `(1 + 2) * 3`.

Two consequences to be aware of:

- Bitwise operators bind more tightly than comparisons, as in Rust and Python, but unlike C. `a & b == c` means `(a & b) == c`.
- All comparisons have the same level, and cannot be chained: `a < b < c` and `a < b == c` are compile errors. Write `a < b && b < c`, or use parentheses: `(a < b) == c`.

## Order of evaluation

Operands and arguments are evaluated from left to right. The compiler may use another order only if that makes no difference to the result.

```shade
f(a(), b());            // first a, then b

i32 i = 1;
i32 x = i++ + i++;      // 1 + 2 = 3
```

## Arithmetic operators

`+` `-` `*` `/` `%` add, subtract, multiply, divide and give the remainder.

A `-` before an operand negates it: `-20`, `-a`, `-(a + b)`. The operand must have a signed integer type or a floating-point type. On an unsigned type it is a compile error. There is no unary `+`.

```shade
u32 d = 5;
-d;                 // error: unsigned
i64 e = -i64(d);    // ok
```

`+` also joins [strings](types.md#strings).

### Overflow

If the result of an integer calculation does not fit in its type, the extra bits are cut off, so the value wraps around. This holds for signed and unsigned types. If the compiler can already calculate the result, it is a compile error.

```shade
u8 a = 255;
a += 1;             // 0

u8 c = 255 + 1;     // compile error
```

### Division by zero

This concerns both `/` and `%`.

- Integers: a runtime error, or a compile error if the divisor is the literal `0`.
- Floating point: infinity or NaN ("not a number"), as in the IEEE 754 standard.

```shade
i32 a = 10;
i32 b = 0;
a / b;              // runtime error
a / 0;              // compile error

f64 x = 10.0;
x / 0.0;            // infinity
```

### Operands of different types

If the operands have different number types, one of them is converted automatically. This also holds for comparisons, but not for [shifts](#bitwise-operators).

| Operands | Converted to |
|---|---|
| two integers | the type of the operand in which the other one [fits](types.md#conversions); if neither fits in the other, it is a compile error |
| an integer and a floating-point number | the floating-point type of the other operand, before the calculation |
| `f32` and `f64` | `f64` |

```shade
i32 a = 1;
i64 b = 2;
u32 c = 3;
f32 f = 1.5;

a + b;              // i64
a + c;              // error: neither fits in the other
i64(a) + c;         // ok, i64
a * f;              // f32: a is converted first
```

If one operand is a number and the other a `bool`, the `bool` is converted to the type of the number: `false` is 0 and `true` is 1. A calculation with two `bool`s is a compile error; comparing them is allowed.

```shade
i64 n = 5;
n + true;           // i64: 6
n == true;          // false: 5 is not equal to 1
true + true;        // error
```

## Bitwise operators

`&` `|` `^` `~` are bitwise and, or, exclusive or, and not. `<<` and `>>` shift left and right.

A shift uses only the lowest bits of the number of positions: 3 bits for an 8-bit type, 4 for 16 bits, 5 for 32 bits and 6 for 64 bits. A number that is negative or too large is therefore not an error.

```shade
i32 a = 1;
u32 n = 40;
a << n;             // 256, the same as a << 8
```

`>>` follows the type of the left operand, as in C++ since C++20: a signed type keeps its sign, and an unsigned type is filled with zeros.

```shade
i32 a = -8;
a >> 1;             // -4

u32 b = 4294967288; // the same bits as a
b >> 1;             // 2147483644
```

The result has the type of the left operand. The right operand can have any integer type, and does not affect the type of the result.

```shade
i32 a = 1;
i64 n = 3;
a << n;             // i32
```

For the difference between a shift and the end of nested generic arguments, see [Shift operators and generics](lexical-structure.md#shift-operators-and-generics).

## Comparison operators

`==` `!=` `<` `>` `<=` `>=` compare two operands. The result is a `bool`.

`:==` tells whether two references or pointers refer to the same thing, and `!==` whether they do not. See [Comparing references](types.md#comparing-references).

## Logical operators

`&&`, `||` and `!` are logical and, or, and not.

`&&` and `||` skip the right operand if the left one already decides the result.

```shade
if (n != null && n.value > 0) { }   // n.value is skipped if n is null
```

The operands are [converted](types.md#automatic-conversions) to `bool` automatically, as in C: a number is `true` if it is not 0, and a pointer, string or array is `true` if it is not `null`. For a `ref` to a number or `bool`, the underlying value counts. Every other `ref` is `true` if it is not `null`.

```shade
i32 count = 5;
ref node n = null;

if (count && !n) { }    // true

bool done = false;
ref bool r := done;
if (r) { }              // false: the underlying value
if (r != null) { }      // true
```

## Conditional expression

A conditional expression chooses one of two values.

```shade
i32 largest = a > b ? a : b;
```

- If the branches have different types, both are converted to one type with the same rules as [operands of different types](#operands-of-different-types). If that is not possible, it is a compile error.
- The condition is the operand to the left of `?`.
- Exactly one of the two branches is evaluated.
- Each branch is a complete expression, independent of the operators around the conditional expression.

## Assignment operators

`=` assigns a value. It is only allowed in a statement, not inside another expression. See [Variables](variables.md#assignment).

The other assignment operators follow the same rule: they are only allowed in a statement, and give no value.

| Operators | Meaning |
|---|---|
| `+=` `-=` `*=` `/=` `%=` `&=` `\|=` `^=` `<<=` `>>=` | apply the operator to the target and assign the result |
| `:=` | make a `ref` refer to something else, see [Assigning to references](types.md#assigning-to-references) |
| `<-` | move: transfer the complete value without copying, see [Assigning to references](types.md#assigning-to-references) |

```shade
a += 1;
a <<= 2;
b = (a += 1);   // error: an assignment has no value
```

## Increment and decrement

`++` adds one to a variable and `--` subtracts one. They can be used inside an expression.

| Form | Value of the expression |
|---|---|
| `++i` `--i` | the new value |
| `i++` `i--` | the old value |

The operand must be something that can be [assigned to](variables.md#assignment).

## Function calls

See [Calling a function](functions.md#calling-a-function).

## Member access

`value.x` and `value.sum()` access a field and a method. Member access binds more tightly than every operator in the precedence table. See [Accessing members](structs.md#accessing-members).

## Indexing

`items[i]` accesses an element of an array. It binds as tightly as member access. See [Arrays](types.md#arrays).

## Conversions

`i16(a)` converts a value to another number type. See [Conversions](types.md#conversions).

## Struct and array values

See [Creating a struct value](structs.md#creating-a-struct-value) and [Arrays](types.md#arrays). For `new`, see [Objects with their own memory](structs.md#objects-with-their-own-memory).

## Size of a type

`sizeof` gives the size in bytes of a type, or of the type of an expression, as in C. The result is a `u64` that is known at compile time. The expression itself is not evaluated.

```shade
sizeof(i32);        // 4
sizeof(ref point);  // 16

string s = "hello";
sizeof(s);          // 16: the size of the type string
length(s);          // 5: the length of the text
```
