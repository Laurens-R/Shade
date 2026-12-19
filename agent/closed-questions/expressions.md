# Closed questions: expressions and operators

| # | Question | Answer | Date |
|---|---|---|---|
| Q38 (part) | How do `++` and `--` work? | As in C: prefix and postfix, usable inside expressions. The prefix form gives the new value, the postfix form the old one. | 2026-12-19 |
| Q38 (part) | Which compound assignment operators exist? | `+=` `-=` `*=` `/=` `%=` `&=` `\|=` `^=` `<<=` `>>=`. Like `=`, they are only allowed in a statement and give no value. | 2026-12-19 |
| Q37 | On which operands does unary `-` work, and does unary `+` exist? | On every expression with a signed integer or floating-point type; a compile error on unsigned types. There is no unary `+`. | 2026-12-19 |
| Q40 (part) | What happens when an integer calculation overflows? | The value wraps around, for signed and unsigned types. A compile error if the compiler can already calculate it. | 2026-12-19 |
| Q40 (part) | What happens on a division by zero? | Integers: a runtime error, or a compile error for a literal 0. Floating point: infinity or NaN, as in IEEE 754. | 2026-12-19 |
| Q40 (part) | What is the type of a calculation with two different number types? | Integers: the type in which the other fits, otherwise a compile error. Integer with floating point: the integer is converted to the floating-point type first. A floating-point result assigned to an integer is rounded to the nearest integer. All of this is implicit. | 2026-12-19 |
| Q40 (part) | What does a shift do with a number of positions that is negative or too large? | Only the lowest bits of the number count, as on most processors: `a << 40` equals `a << 8` for an `i32`. | 2026-12-19 |
| Q40 (part) | Does `>>` keep the sign of a negative number? | As in C++ since C++20: a signed type keeps its sign, an unsigned type is filled with zeros. | 2026-12-19 |
| Q40 (part) | Which type does a shift have if its operands have different types? | The type of the left operand. The right operand can have any integer type. | 2026-12-19 |
| Q40 (part) | What happens when an array is created with a negative size, and with size 0? | Negative: a runtime error, or a compile error if the compiler can see it. Size 0: an empty array, which is not null. | 2026-12-19 |
| Q41 (part) | Do `&&` and `\|\|` skip the right operand when possible? | Yes, if the left one already decides the result. | 2026-12-19 |
| Q41 (part) | Does a number or reference convert to `bool` automatically? | Yes, as in C, and everywhere: a number is `true` if it is not 0; a reference, pointer, string or array is `true` if it is not null. | 2026-12-19 |
| Q42 | Can comparisons be chained, as in `a < b < c`? | No, a compile error, as in Rust. With parentheses, a result can still be compared: `(a < b) == c`. | 2026-12-19 |
| Q43 | In which order are operands and arguments evaluated? | From left to right. | 2026-12-19 |
| Q44 | Is `? :` part of the language, and which type does it have? | Yes. The branches are converted to one type with the same rules as the operands of `+`, otherwise it is a compile error. | 2026-12-19 |
| Q63 | What is the type of a calculation or comparison with a `bool`? | With a number, the `bool` becomes the type of that number. A calculation with two `bool`s is a compile error; comparing them is allowed. | 2026-12-19 |
| Q64a | Do `&`, `^` and `\|` bind more tightly than comparisons? | Yes, as in Rust and Python: `a & b == c` means `(a & b) == c`. | 2026-12-19 |
| Q64 | Are the other, obvious rules marked `[Derived]` correct? | Yes, marked as `[Defined]` after the notable ones were answered one at a time (Q64a to Q64j). | 2026-12-19 |
| Q114 | How long can a chain such as `a.b[0].c().d` be, and what can be in it? | At most 128 parts after the first value. Members, indexes and calls can follow each other in any order, and every part has a type. Any value with a function type can be called, such as one in a field, an element or a result. See [expressions.md](../../docs/language/expressions.md#chains). | 2026-12-19 |
| Q125 | Can a struct be an operand of an arithmetic operator? | No, a compile error, also through a reference. See [Arithmetic operators](../../docs/language/expressions.md#arithmetic-operators). | 2026-12-19 |
| Q127 | Can arrays and functions be compared with `==`? | No, a compile error, as for structs. Comparing with `null` is allowed. See [Comparison operators](../../docs/language/expressions.md#comparison-operators). | 2026-12-20 |
| Q129 | Can arrays be operands of an arithmetic operator, and structs and arrays operands of a bitwise operator? | No, a compile error. See [Arithmetic operators](../../docs/language/expressions.md#arithmetic-operators) and [Bitwise operators](../../docs/language/expressions.md#bitwise-operators). | 2026-12-20 |
| Q139 | Which operands can bitwise operators and shifts have? | Integers. A `bool` next to an integer is converted to the type of that integer, as for `+`. Two `bool`s and floating point are compile errors. See [Bitwise operators](../../docs/language/expressions.md#bitwise-operators). | 2026-12-20 |
