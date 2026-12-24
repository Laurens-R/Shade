# Closed questions: types, strings and conversions

| # | Question | Answer | Date |
|---|---|---|---|
| Q11 (part) | Which type does a number literal get? | The type required by its context, if the value fits. Otherwise it is a compile error. | 2026-12-19 |
| Q11 (part) | Which default type does a number literal get when no type is required? | `i64` for integers, `f64` for floating point. | 2026-12-19 |
| Q11 (part) | Which conversions between number types are implicit? | Conversions in which every value fits exactly in the target type. Extended by Q40: an integer becomes floating point in a mixed calculation, and a floating-point value assigned to an integer is rounded. | 2026-12-19 |
| Q11 (part) | What is the syntax of an explicit conversion? | The type name used like a function: `i16(a)`. | 2026-12-19 |
| Q11 (part) | What is the result of an explicit conversion when the value does not fit? | Integers keep their lowest bits. Floating-point values outside the range go to the nearest limit. | 2026-12-19 |
| Q14 (part) | How is `string` represented, and can it be modified? | UTF-8 bytes that can be changed in place, like a dynamic array of bytes. `=` copies the whole text. | 2026-12-19 |
| Q14 (part) | What do indexing and `length` count in a string? | Bytes. `s[i]` is a `u8`. Whole characters are left to library functions. | 2026-12-19 |
| Q14 (part) | Which operators does `string` support? | `+` and `+=` join, `==` and `!=` compare the text, `<` `>` `<=` `>=` compare byte by byte. `+` converts a number or `bool` to text if the other side is a string. | 2026-12-19 |
| Q14 (part) | What is the result of `"a" + 'b'`? | `"ab"`. A character literal directly next to a string is joined as the character. A variable is joined as a number. | 2026-12-19 |
| Q14 (part) | How are floating-point numbers written as text? | With the fewest digits that give the same value when read back, always with a decimal point or an exponent. | 2026-12-19 |
| Q16 (part) | Does the language guarantee the memory layout of a struct? | Yes, the same as in C: declaration order, each field aligned to its own type. | 2026-12-19 |
| Q16 (part) | What is the size of a `string` and a dynamic array? | 16 bytes each: an address and a length. | 2026-12-19 |
| Q17 (part) | Will there be enums, and with which syntax? | Yes: `enum color { red, green, blue = 10 }`. Named integers, an `i32` by default, and a type of their own that needs an explicit conversion. | 2026-12-19 |
| Q17 (part) | Can an enum use another integer type than `i32`? | Yes, written before the name: `enum u8 color { }`. | 2026-12-19 |
| Q17 (part) | What does converting a number to an enum do if no name has that value? | A compile error if the compiler can see it, otherwise a runtime error. | 2026-12-19 |
| Q18 (part) | Can `var` be combined with modifiers, and is an initial value required? | No modifiers: `var` stands for the complete type, and the operator decides. `=` gives a value, `:=` a `ref`, `<-` the type of the source. An initial value is required. | 2026-12-19 |
| Q55 (part) | What happens when NaN is converted to an integer? | It becomes 0. | 2026-12-19 |
| Q55 (part) | Does `f64` convert to `f32` automatically? | Yes, to the nearest `f32`. | 2026-12-19 |
| Q55 (part) | Is a floating-point literal for an integer rounded too? | No, it is always a compile error, also for `2.0`. Write `2` or convert explicitly. (Revised; the first answer was yes.) | 2026-12-19 |
| Q55 (part) | Does an explicit conversion round in the same way? | Yes, `i32(1.6)` is 2, the same as an automatic conversion. | 2026-12-19 |
| Q55 (part) | How is a value exactly halfway between two integers rounded? | To the even integer, as in IEEE 754: 2.5 becomes 2, 3.5 becomes 4. | 2026-12-19 |
| Q55 (part) | Where do the automatic conversions apply? | Everywhere. Core design: every expression results in a type, and that type follows one set of conversion rules. This is a property of the type system and a required, unified approach; no part of the language has rules of its own. | 2026-12-19 |
| Q56 | Does a number or `bool` convert to a `string` automatically everywhere? | Yes, so `+` is no longer an exception. Text to a number is never automatic. | 2026-12-19 |
| Q57 (part) | What does a `ref` to a number or `bool` mean in a condition? | Its underlying value. A `ref` to another type, such as a struct, is a check for null. A `ptr` is always a check for null. | 2026-12-19 |
| Q57 (part) | Does a `bool` convert to a number automatically? | Yes, as in C: `false` is 0 and `true` is 1. | 2026-12-19 |
| Q64h | Is the order of the modifiers fixed? | Yes: `const` or `owned` before `ref` or `ptr`. | 2026-12-19 |
| Q18 (part) | Where can `var` not be used? | As the type of a struct field or the element type of an array. Those types are always written out. | 2026-12-19 |
| Q12 (part) | What does `owned` mean? | Unique ownership. One owner, released automatically when the owner goes out of scope, transferred with `<-`, which makes the source unusable. | 2026-12-19 |
| Q12 (part) | What does `const` apply to? | Both the value and the reference or pointer itself. Nothing about a `const` variable can change. | 2026-12-19 |
| Q12 (part) | Which combinations of modifiers are valid? | Only `const`, `ref`, `ptr`, `const ref`, `const ptr` and `owned ref`. All others are compile errors. | 2026-12-19 |
| Q12 (part) | What does `=` do for struct values? | It copies all fields. For a struct that contains an `owned ref`, directly or nested, it is a compile error; such a struct must be moved with `<-`. | 2026-12-19 |
| Q12 (part) | What does `==` do for struct values? | Compile error for now. Use a method. Can be relaxed later. | 2026-12-19 |
| Q12 (part) | How do `ref` and `ptr` differ? | `ref` is used like the value itself, and refers to a valid value or is null (revised, see Q15; the first answer was "never null"). It is an address plus a size (128 bits), so safety and bounds checks are possible. `ptr` is a raw 64-bit address that can be null, for low-level code and C. `ref` is the safer alternative. | 2026-12-19 |
| Q101 | Is `ref i32[5]` a reference to an array, or an array of five references? | **Replaced by Q104 and Q257.** Was: one reference to the array, so 16 bytes. The same holds for `owned ref`, and for `ptr` with 8 bytes. See [Modifiers](../../docs/language/types/type-expressions.md#modifiers). | 2026-12-19 |
| Q105 | What is the size of an empty struct? | 0 bytes, also as a field, as GCC and Clang do in C. See [Layout](../../docs/language/types/layout.md#layout). | 2026-12-19 |
| Q126 | What is `d * (1 / 2)` if `d` is an `f64`? | With 1 / 2 as 0.5: the literals take the required type before the calculation. See [Types of literals](../../docs/language/types/conversions.md#types-of-literals). | 2026-12-19 |
| Q138 | Which explicit conversions exist, and what does `i32("12")` do? | Every automatic conversion, and those between numbers and between numbers and enums. Text to a number is a compile error; use a library function. See [Explicit conversions](../../docs/language/types/conversions.md#explicit-conversions). | 2026-12-20 |
| Q146 | Is there a maximum size for types and names? | Yes, both are compile errors: a type must fit in a 64-bit address space, and the full name of a generic instance has at most 65536 characters. See [Layout](../../docs/language/types/layout.md#layout) and [Limits](../../docs/language/generics/declarations.md#limits). | 2026-12-20 |
| Q147 | What happens with a literal that does not fit in its default type? | A compile error. See [Types of literals](../../docs/language/types/conversions.md#types-of-literals). | 2026-12-20 |
| Q153 | Does a literal in an explicit conversion take the target type? | Yes, if it fits: `f64(1 / 2)` is 0.5. Otherwise it gets its default type first, and is then converted. See [Explicit conversions](../../docs/language/types/conversions.md#explicit-conversions). | 2026-12-20 |
| Q154 | What is `string('b')`? | The character itself, `"b"`. A variable still gives its number. See [Explicit conversions](../../docs/language/types/conversions.md#explicit-conversions). | 2026-12-20 |
| Q171 | Which type does `var a := new node(5);` give? | `owned ref node`, because a new object needs an owner. See [Inferred types](../../docs/language/types/type-expressions.md#inferred-types). | 2026-12-20 |
| Q203 | What can follow the `=` of a name in an enum? | A constant expression with an integer value: literals, `sizeof` and calculations with these. The other names of the enum cannot be used, because an enum value is not a number. See [Enums](../../docs/language/types/enums.md#enums). | 2026-12-20 |
| Q314 | Can `=` copy a dynamic array to a fixed one, as in `i32[5] a; a = d;`? | Yes. A different number of elements is a runtime error. See [Automatic conversions](../../docs/language/types/conversions.md#automatic-conversions). | 2026-12-23 |
| Q364 | Can two things of 0 bytes have the same address? | Two variables never do, fields and elements can. See [Layout](../../docs/language/types/layout.md). | 2026-12-23 |
| Q369 | What does a `ptr bool` give where a `bool` is required? | In a condition and for `!`, `&&` and `||`, whether the address is not `null`. Everywhere else, the value. See [Automatic conversions](../../docs/language/types/conversions.md#automatic-conversions). | 2026-12-23 |
| Q370 | Who checks that an enum of C or of the host has a name? | The generated code checks it for a result, and not inside a struct, array or behind an address. See [Enums](../../docs/language/types/enums.md). | 2026-12-23 |
