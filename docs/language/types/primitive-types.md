# Primitive types

Primitive types are always available, in every module.

| Type | Description | Size in bytes |
|---|---|---|
| `bool` | `true` or `false` | 1 |
| `u8` `u16` `u32` `u64` | unsigned integers | 1, 2, 4, 8 |
| `i8` `i16` `i32` `i64` | signed integers | 1, 2, 4, 8 |
| `f32` `f64` | floating point | 4, 8 |
| `char` | one Unicode character, see [Characters](#characters) | 4 |
| `string` | text, see [Strings](#strings) | 16, without the text itself |

There is no `void` keyword. A function without a return value has no return type.

`simd128<T>` and `simd256<T>` hold several numbers, see [SIMD types](simd.md).

## Characters

A `char` holds one Unicode character: a code point from 0 to 0x10FFFF, except for 0xD800 to 0xDFFF, which are no characters. Its zero value is `'\0'`.

```shade
char c = 'é';
char d = '😀';
c == 'é';           // true
u32(c);             // 233
char(233);          // 'é'
```

- A `char` is not a number, so it cannot be used in a calculation. It is only [converted](conversions.md#explicit-conversions) to and from an integer explicitly. `char(n)` gives the replacement character `'\u{FFFD}'`, shown as �, if `n` is no valid character.
- `==` `!=` `<` `>` `<=` `>=` compare two characters by their code points.
- It is converted to a `string` automatically, as the character itself.
- A [character literal](conversions.md#types-of-literals) is a `char`, unless it is used as a number.
- What a reader sees as one character can consist of several, such as an emoji of a family, or an `e` followed by a separate accent. Combining these is left to library functions, as are upper and lower case.

## Strings

A `string` holds Unicode text as UTF-8 bytes.

- The text is always valid UTF-8. Text from [C](conversions.md#texts-of-c) or the host is checked when a string is made of it. Each part that is not valid becomes the replacement character �.
- A text never changes. Every operation that gives another text makes a new one.
- A variable can get another string with `=`. This does not affect other variables that had the same text.
- `=` does not copy the text: both strings use the same one. Its memory is released when no string uses it anymore. A string therefore never has to be passed as a `const ref` to avoid a copy.
- One extra null character is always stored after the text, so that the string can be passed to C. It does not count in `lengthof` and cannot be accessed.
- If there is no memory left for the text, it is a runtime error.

```shade
string a = "hello";
string b = a;       // the same text, nothing is copied
a += "!";           // a is "hello!", b is still "hello"
a[0] = 'j';         // error: a text cannot be changed
```

`lengthof`, an index and `substring` count whole characters. `s[i]` is a [`char`](#characters):

```shade
string s = "héllo";
lengthof(s);        // 5
s[1];               // 'é'
byte_length(s);     // 6: é takes two bytes
```

- `s[i]` is a value, and not a place in the text. A `ref` or `ptr` cannot refer to it, except for a `const ref`, which gets a [copy](references.md#assigning-to-references).
- `lengthof` takes the same time for every text. So do `s[i]` and the search for the start of a `substring`, if the text only has ASCII characters. In any other text, they read from the start to that character. Use [`foreach`](#characters-of-a-string) to go through a long text.
- `byte_length(s)` gives the number of bytes as a `u64`, without the null character. It is meant for C, together with the [bare address](references.md#the-bare-address-of-a-string-or-array) from `ptr(s)`, which also gives access to the single bytes.

### Characters of a string

[`foreach`](../statements.md#foreach) goes through the whole characters of a string:

```shade
string result = "";

foreach (char c in "héllo") {
    if (c != 'l') {
        result += c;
    }
}

result;                 // "héo"
```

### A part of a string

`substring(text, start, count)` gives a new string with `count` characters of the text, from the one at `start`:

```shade
string s = "héllo";

substring(s, 0, 2);     // "hé"
substring(s, 5, 0);     // ""
substring(s, 4, 9);     // runtime error: there are not enough characters
```

`start` and `count` can have any integer type, as an index.

### Operators

These operators work on strings:

| Operators | Meaning |
|---|---|
| `+` | join two strings into a new one |
| `+=` | `s += x;` means `s = s + x;`, so the variable gets a new string |
| `==` `!=` | compare the text |
| `<` `>` `<=` `>=` | compare the text byte by byte |

A number, `bool` or `char` is [converted](conversions.md#automatic-conversions) to text automatically wherever a string is required, for example in `string s = 5;`. This also holds if one side of `+` is a string and the other a number, `bool` or `char`. `+` is evaluated from left to right, so the position matters:

```shade
"total: " + 5;      // "total: 5"
1 + 2 + "a";        // "3a"
"a" + 1 + 2;        // "a12"
```

A `char` and a character literal are joined as the character itself, and `string('b')` gives that character too. A variable with a number type is always joined as a number:

```shade
"a" + 'b';          // "ab"

u8 c = 'b';
"a" + c;            // "a98"
"a" + char(c);      // "ab"
```

A floating-point number is written with the fewest digits that give exactly the same value when read back. If more than one number with that many digits does, it is the one that is closest to the value. A number that is typed with at most 15 digits, or 6 for an `f32`, is therefore always written as that same number.

- From 0.0001 up to 10,000,000,000,000,000 (`1e16`), without a sign, the number is written in full, with a decimal point and at least one digit after it. The places between the digits and the point are filled with zeros.
- A number of 1e16 or more, or below 0.0001, is written with an exponent of at least two digits, as in `1e+16`. The digits have a decimal point if there is more than one.
- Zero is written as `0.0`, or `-0.0` if it is negative. Infinity is written as `inf` or `-inf`, and not a number as `nan`.

```shade
"" + 0.1;           // "0.1"
"" + 2.0;           // "2.0"
"" + 1.0 / 3;       // "0.3333333333333333"
"" + 100000.0;      // "100000.0"
"" + 0.0001;        // "0.0001"
"" + 0.00001;       // "1e-05"
"" + 1.5e20;        // "1.5e+20"

f32 a = 123456789;
"" + a;             // "123456790.0": an f32 does not have enough digits
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Operator not available for strings | A `string` is an operand of `-` `*` `/` `%`, a bitwise operator, a shift, `++`, `--`, or one of their compound assignments. Of these, only `+` and `+=` work on strings. | compile |
| Operator not available for characters | A `char` is an operand of an arithmetic or bitwise operator, a shift, `++`, `--`, or one of their compound assignments, and the other operand of a `+` is not a string | compile |
| Text is changed | A character of a string is the target of an assignment, `++` or `--` | compile |
| Reference to a character of a string | A `ref` that is not `const`, or a `ptr`, would refer to `s[i]` | compile |
| Constant text is too long | A text that the compiler calculates from [constants](../variables.md#constants) is longer than 16 MiB | compile |
| Index out of bounds | The index in `s[i]` is negative, or not less than `lengthof(s)`. The null character after the text cannot be accessed either. | compile, runtime |
| Part does not exist | `start` or `count` of `substring` is negative, or the text has fewer characters | runtime |
| Invalid use of `byte_length` | It does not have one argument, or that is not a string | compile |
| Invalid use of `substring` | It does not have three arguments, the first one is not a string, or one of the others is not an integer | compile |
| No memory left | There is no memory left for a new text, such as the result of `+`. Copying a string needs no memory. | runtime |

For a string that is null, see [Null and references](references.md#errors).
