# Expressions

An expression is built from operands and operators. Operands are literals, variables, function calls and expressions in parentheses.

Two operands must always be joined by an operator. `1 2` is an error.

## Precedence

Operators with a higher level bind more tightly.

| Level | Operators | Associativity |
|---|---|---|
| 13 | member access `.`, indexing `[ ]`, calls `( )`, postfix `++` `--` | left |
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

In an assignment, the parts of the target come first, then the value, and then the assignment itself:

```shade
items[a()] = b();       // first a, then b, and then the element changes
```

## Arithmetic operators

`+` `-` `*` `/` `%` add, subtract, multiply, divide and give the remainder.

A `-` before an operand negates it: `-20`, `-a`, `-(a + b)`. The operand must have a signed integer type or a floating-point type. On an unsigned type it is a compile error. There is no unary `+`.

```shade
u32 d = 5;
-d;                 // error: unsigned
i64 e = -i64(d);    // ok
```

`+` also joins [strings](types/primitive-types.md#strings).

[SIMD values](types/simd.md#operators) have rules of their own for the operators in this chapter: which ones exist, and that a comparison gives a mask.

A struct or an array cannot be an operand of an arithmetic operator, also not through a reference. This is a compile error; use a method or the separate elements instead. The only exception is a [calculation with arrays](types/simd.md#calculating-with-arrays) of SIMD values.

```shade
point p;
p + 1;              // error
p.x + 1;            // ok

i32[3] items;
items + 1;          // error
items[0] + 1;       // ok
```

### Overflow

If the result of an integer calculation does not fit in its type, the extra bits are cut off, so the value wraps around. This holds for signed and unsigned types. If the compiler can already calculate the result, it is a compile error.

```shade
u8 a = 255;
a += 1;             // 0

u8 c = 255 + 1;     // compile error
```

### Rounding of a division

- The quotient of two integers is rounded towards zero, also if one of them is negative.
- The result of `%` has the sign of the left operand. For integers, `(a / b) * b + a % b` is therefore always `a`.
- `%` also works on floating-point numbers, with the same rule for the sign.

```shade
i32 a = -7;
a / 2;              // -3
a % 2;              // -1

i32 b = 7;
b % -2;             // 1

f64 x = -7.5;
x % 2.0;            // -1.5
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
| two integers | the type of the operand in which the other one [fits](types/conversions.md#conversions); if neither fits in the other, it is a compile error |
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

The operands are integers. A `bool` next to an integer is converted to the type of that integer, as it is for `+`. This also holds for a shift. Every other operand is a compile error: a floating-point number, an enum, a struct, an array, and a `bool` without an integer next to it. This also holds through a reference. For SIMD values, see [their operators](types/simd.md#operators).

```shade
i32 a = 6;
bool t = true;
f32 f = 1.5;

a & t;              // i32: 0
t << a;             // i32: 64
t & t;              // error: use &&
~t;                 // error: use !
a & f;              // error
```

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

The result has the type of the left operand. The right operand can have any integer type, and does not affect the type of the result, unless the left operand is a `bool`. A literal on the left takes the [type that is required](types/conversions.md#types-of-literals) for the result.

```shade
i32 a = 1;
i64 n = 3;
a << n;             // i32
```

For the difference between a shift and the end of nested generic arguments, see [Shift operators and generics](lexical-structure.md#shift-operators-and-generics).

## Comparison operators

`==` `!=` `<` `>` `<=` `>=` compare the values of two operands, also if an operand is a reference. The result is a `bool`, or a [mask](types/simd.md#comparisons-and-masks) for SIMD values.

Two values of the same [enum](types/enums.md#enums) are compared by their integer values. An enum cannot be compared with a number or another enum without an explicit conversion.

Arrays and functions cannot be compared with each other, also not through a reference, except for arrays in a [calculation with SIMD values](types/simd.md#calculating-with-arrays). This is a compile error, as it is for [structs](structs.md#comparing). A comparison with [`null`](types/references.md#null) is allowed if the value can be null. A dynamic array is a reference, so that needs `:==`.

```shade
owned i32[] a := { 1, 2 };
owned i32[] b := { 1, 2 };
a == b;             // error
a[0] == b[0];       // ok
a :== null;         // ok
```

`:==` and `!==` compare addresses: whether two operands refer to the same thing, or whether a reference is `null`. See [Comparing references](types/references.md#comparing-references).

## Logical operators

`&&`, `||` and `!` are logical and, or, and not.

`&&` and `||` skip the right operand if the left one already decides the result.

```shade
if (n !== null && n.value > 0) { }  // n.value is skipped if n is null
```

The operands are [converted](types/conversions.md#automatic-conversions) to `bool` automatically, as in C: a number is `true` if it is not 0, and a pointer, string or array is `true` if it is not `null`. For a `ref` to a number or `bool`, the underlying value counts. Every other `ref` is `true` if it is not `null`.

```shade
i32 count = 5;
ref node n := null;

if (count && !n) { }    // true

bool done = false;
ref bool r := done;
if (r) { }              // false: the underlying value
if (r !== null) { }     // true: the address
```

## Conditional expression

A conditional expression chooses one of two values.

```shade
i32 largest = a > b ? a : b;
```

- The condition is the operand to the left of `?`.
- Exactly one of the two branches is evaluated.
- Each branch is a complete expression, independent of the operators around the conditional expression.
- Both branches must have a value. A function that returns nothing cannot be called in a branch: use an `if` to choose between two actions.

The type of the result depends on both branches:

| Branches | Result |
|---|---|
| the same kind of reference to the same type: both a `ref`, both a `ptr` or both an `owned ref` | that reference. It is `const` if one of the two is. |
| two dynamic arrays with the same elements | a `T[]`, or an `owned T[]` if both are. It is `const` if one of the two is. |
| one of those, and `null` | that reference |
| every other combination | a value. Different types are converted to one type with the same rules as the operands of `+`, see [operands of different types](#operands-of-different-types). If that is not possible, it is a compile error. |

```shade
point p;
ref point a := p;
ref point b := null;

ref point r := c ? a : b;       // r refers to what a or b refers to
ref point s := c ? a : null;
point q = c ? a : p;            // a copy of a value
ref point t := c ? a : p;       // error: the result is a value, and not a reference
string u = c ? 5 : "none";      // "5" or "none"
```

A branch can have no type of its own: a number literal, `null`, or a [list](structs.md#creating-a-struct-value) without a name. It gets its type from the other branch. If that has none either, the place where the result is used determines the type of both. It is a compile error if that does not require a type.

```shade
i32 x = c ? 1 : 2;              // both are an i32
u8 y = c ? 1 : 300;             // error: 300 does not fit in a u8
string v = c ? "text" : null;
point w = c ? { x = 1 } : p;
point z = c ? { x = 1 } : { y = 2 };

var n = c ? 1 : 2;              // i64, the default type
var o = c ? { x = 1 } : { };    // error: the type is not known
i32 i = c ? x : null;           // error: a number cannot be null
```

With `<-`, the value of the chosen branch is [moved](types/references.md#moving). A variable in either branch counts as moved afterwards, because it may have been. A branch can also be a `new` object, if the result is an `owned ref`.

If the result is a value, as in the last row of the table, a branch that is a variable is copied. This is a compile error if its type cannot be [copied](structs.md#copying-and-moving), also if a `const ref` refers to the result, as in `const ref file f := c ? a : file(1);`.

```shade
owned ref node d <- c ? e : f;                  // e and f cannot be used anymore
owned ref node g := c ? new node(1) : null;
```

## Assignment operators

`=` assigns a value. It is only allowed in a statement, not inside another expression. See [Variables](variables.md#assignment).

The other assignment operators follow the same rule: they are only allowed in a statement, and give no value.

| Operators | Meaning |
|---|---|
| `+=` `-=` `*=` `/=` `%=` `&=` `\|=` `^=` `<<=` `>>=` | apply the operator to the target and assign the result |
| `:=` | give a `ref` or `ptr` another address, see [Assigning to references](types/references.md#assigning-to-references) |
| `<-` | move: transfer the complete value without copying, see [Moving](types/references.md#moving) |

```shade
a += 1;
a <<= 2;
b = (a += 1);   // error: an assignment has no value
```

The result must fit in the target by the same rules as in `a = a + b`. An integer that [may not fit](types/conversions.md#examples-between-integers) needs an explicit conversion:

```shade
i32 a = 1;
i64 b = 2;
f64 c = 0.6;

b += a;         // every i32 fits in an i64
a += b;         // error: the result is an i64, which may not fit in an i32
a += i32(b);    // ok
a += c;         // the result is rounded, as in every automatic conversion
```

## Increment and decrement

`++` adds one to a variable and `--` subtracts one. They can be used inside an expression.

| Form | Value of the expression |
|---|---|
| `++i` `--i` | the new value |
| `i++` `i--` | the old value |

The operand must be a number, and something that can be [assigned to](variables.md#assignment): a variable, field or element, or the result of a call that returns a `ref` or `ptr`. It can have any integer or floating-point type. A `bool` is a compile error.

```shade
i32 i = 1;
i32 a = i++;        // a is 1, i is 2
i32 b = ++i;        // b is 3, i is 3
items[next()]++;    // next is called once

5++;                // error: a literal cannot be assigned to
i++ ++;             // error: neither can the result of ++

bool c = true;
c++;                // error: not a number
```

- The result is a value with the type of the operand, without `ref`, `ptr` or `const`.
- Through a `ref` or `ptr`, the value that it refers to changes. The address stays the same.
- If the new value does not fit in the type, it wraps around, as for every other [overflow](#overflow) at runtime.
- The postfix form binds more tightly than an operator before the operand: `-i++` is `-(i++)`.

```shade
ptr i32 p := i;
p++;                // i is one higher, and p still refers to i
```

## Function calls

See [Calling a function](functions.md#calling-a-function).

## Member access

`value.x` and `value.sum()` access a field and a method. Member access binds more tightly than every operator in the precedence table. See [Accessing members](structs.md#accessing-members).

## Indexing

`items[i]` accesses an element of an array or a [SIMD value](types/simd.md#elements), or a character of a string. It binds as tightly as member access. See [Arrays](types/arrays.md#arrays) and [Strings](types/primitive-types.md#strings).

## Chains

Member access, indexing and calls can follow each other in any order. Each part works on the result of everything before it, and has a type of its own:

```shade
scene.shapes[0].bounds().corner.x;
button.on_click(5);             // calls the function that is stored in a field
handlers[i](event);             // calls the function in an element
make_adder(1)(2);               // calls the function that is returned
```

Only a value with a function type can be called. A chain can have at most 128 parts after its first value. More is a compile error.

## Conversions

`i16(a)` converts a value to another number type. See [Conversions](types/conversions.md#conversions).

## Struct and array values

See [Creating a struct value](structs.md#creating-a-struct-value) and [Arrays](types/arrays.md#arrays). For `new`, see [Objects with their own memory](structs.md#objects-with-their-own-memory).

## Size of a type

`sizeof` gives the size in bytes of a type, or of the type of an expression, as in C. The result is a `u64` that is known at compile time. The expression itself is not evaluated.

```shade
sizeof(i32);        // 4
sizeof(ref point);  // 16

string s = "hello";
sizeof(s);          // 16: the size of the type string
lengthof(s);        // 5: the length of the text
```

For an expression, the complete type counts, including `ref`, `ptr` and `owned`. A variable therefore has the same size as the type in its declaration. A number literal has its [default type](types/conversions.md#types-of-literals).

```shade
struct point { i32 x; i32 y; }

point p;
ref point r := p;

sizeof(p);          // 8
sizeof(r);          // 16: the reference
sizeof(point);      // 8
sizeof(5);          // 8: an i64
```

The part between the parentheses is read as follows:

- A name is looked up in the same order as everywhere else in an expression: a variable comes before a type.
- The name of a type with brackets after it is always a type, and never a [new array](types/arrays.md#arrays). Its sizes must therefore be known during compilation.

```shade
owned ref node node := new node(5);
sizeof(node);       // 16: the variable

sizeof(i32[3]);     // 12: 3 elements
sizeof(i32[]);      // 16: a dynamic array
sizeof(i32[n]);     // error, if n is not a constant
```

The result is a constant, so it can be used in the [size of a fixed array](types/arrays.md#arrays) and in a [default value](functions.md#default-values). It is not a literal: it stays a `u64`, and follows the rules for [conversions between integers](types/conversions.md#automatic-conversions).

```shade
u8[sizeof(point)] bytes;            // a u8[8]

i32 a = sizeof(point);              // error: a u64 may not fit in an i32
i32 b = i32(sizeof(point));         // ok
```

A struct cannot need its own size to determine that size, directly or through other structs. A default value is not a part of the size, and neither is what a reference refers to.

```shade
struct a {
    u8[sizeof(a)] data;             // error: the size of a depends on itself
}

struct b {
    u8[sizeof(ref b)] data;         // ok: always 16
    u64 size = sizeof(b);           // ok
}
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Missing operator | Two operands follow each other without an operator, as in `1 2` | compile |
| Chained comparison | The result of a comparison is compared again without parentheses, as in `a < b < c` | compile |
| Invalid operand of `-` | The operand of a unary `-` does not have a signed integer type or a floating-point type | compile |
| Unary `+` | A `+` has no left operand | compile |
| Struct or array in a calculation | An operand of an arithmetic operator is a struct or an array, also through a reference, except for arrays of SIMD values | compile |
| Operand of a bitwise operator is not an integer | An operand of `&` `\|` `^` `~` `<<` `>>` is not an integer, and not a `bool` next to an integer | compile |
| No common type | The operands are two integers of which neither type fits in the other, or have types that cannot be converted to one type | compile |
| Calculation with two `bool`s | Both operands of an arithmetic operator are a `bool` | compile |
| Overflow | The compiler can calculate the result of an integer calculation, and it does not fit in its type. In any other case the value wraps around. | compile |
| Integer division by zero | The right operand of `/` or `%` is 0, and both operands are integers. A compile error if it is the literal `0`, and otherwise a runtime error. | compile, runtime |
| Invalid number of positions | The right operand of a shift is not an integer, or a `bool` next to an integer | compile |
| Values that cannot be compared | Arrays, functions or structs are compared with each other, also through a reference | compile |
| Operand is not a condition | An operand of `&&`, `\|\|` or `!`, or the condition of `? :`, cannot be converted to `bool` | compile |
| Branches without a common type | The two branches of `? :` cannot be converted to one type, or one is `null` and the other cannot be null | compile |
| Type of the branches is not known | Neither branch of `? :` has a type of its own, and the place where the result is used does not require one, as in `var a = c ? { } : { };` | compile |
| Branch cannot be copied | The result of `? :` is a value that is not moved with `<-`, and a branch is a variable of a type that can only be moved | compile |
| Branch without a value | A branch of `? :` calls a function that returns nothing | compile |
| Missing `:` | A `?` has no `:` with a second branch | compile |
| Assignment as a value | An assignment operator is used inside an expression, as in `b = (a += 1)` | compile |
| Invalid operand of `++` or `--` | The operand cannot be assigned to, as in `5++`, or is not a number, such as a `bool` | compile |
| Wrong number of values in `sizeof` | There is not exactly one type or expression between the parentheses | compile |
| Size is not known | The expression in `sizeof` has no type of its own, such as `null` or a list without a name, or is a call that returns nothing | compile |
| Size depends on itself | The size of a struct is needed to determine that same size, as in `struct a { u8[sizeof(a)] data; }` | compile |
| Value cannot be indexed | `[ ]` follows a value that is not an array, a SIMD value or a string | compile |
| Value cannot be called | `( )` follows a value that does not have a function type | compile |
| Chain is too long | A chain has more than 128 parts after its first value | compile |

Not an error: a floating-point division by zero, an overflow at runtime, and a shift by a number of positions that is negative or too large. Each of them has a defined result.

For SIMD values, see [SIMD types](types/simd.md#errors). For calls, see [Functions](functions.md#errors). For members and `new`, see [Structs](structs.md#errors). For indexes, see [Arrays](types/arrays.md#errors) and [Strings](types/primitive-types.md#errors). For `null`, `:==` and `!==`, see [Null and references](types/references.md#errors).
