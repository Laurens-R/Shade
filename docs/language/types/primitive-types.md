# Primitive types

Primitive types are always available, in every module.

| Type | Description | Size in bytes |
|---|---|---|
| `bool` | `true` or `false` | 1 |
| `u8` `u16` `u32` `u64` | unsigned integers | 1, 2, 4, 8 |
| `i8` `i16` `i32` `i64` | signed integers | 1, 2, 4, 8 |
| `f32` `f64` | floating point | 4, 8 |
| `string` | text, see [Strings](#strings) | 16, without the text itself |

There is no `void` keyword. A function without a return value has no return type.

## Strings

A `string` holds text as UTF-8 bytes.

- The text can be changed in place, as with a dynamic array of bytes.
- `=` copies the whole text. `<-` moves it without copying.
- One extra null character is always stored after the text, so that the string can be passed to C. It does not count in `length` and cannot be accessed.
- If there is no memory left for the text, it is a runtime error.

```shade
string a = "hello";
string b = a;       // copy
a[0] = 'j';         // a is "jello", b is still "hello"
```

Indexing and `length` count bytes, not characters. `s[i]` is a `u8`.

```shade
string s = "héllo";
length(s);          // 6: é takes two bytes
s[0];               // 104, the letter h
s[0] = '€';         // error: 8364 does not fit in a u8
```

Changing single bytes can produce invalid UTF-8. For example, `s[0] = 'é';` is valid, because 233 fits in a `u8`, but that byte is not the UTF-8 form of `é`. Working with whole characters is left to library functions.

These operators work on strings:

| Operators | Meaning |
|---|---|
| `+` | join two strings into a new one |
| `+=` | append to the string, which can grow |
| `==` `!=` | compare the text |
| `<` `>` `<=` `>=` | compare the text byte by byte |

A number or `bool` is [converted](conversions.md#automatic-conversions) to text automatically wherever a string is required, for example in `string s = 5;`. This also holds if one side of `+` is a string and the other a number or a `bool`. `+` is evaluated from left to right, so the position matters:

```shade
"total: " + 5;      // "total: 5"
1 + 2 + "a";        // "3a"
"a" + 1 + 2;        // "a12"
```

A character literal directly next to a string is joined as the character itself, and `string('b')` gives that character too. A variable is always joined as a number:

```shade
"a" + 'b';          // "ab"

u8 c = 'b';
"a" + c;            // "a98"
```

A floating-point number is written with the fewest digits that give exactly the same value when read back. It always has a decimal point or an exponent. Infinity is written as `inf` or `-inf`, and not a number as `nan`:

```shade
"" + 0.1;           // "0.1"
"" + 2.0;           // "2.0"
"" + 1.0 / 3;       // "0.3333333333333333"
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Operator not available for strings | A `string` is an operand of `-` `*` `/` `%`, a bitwise operator, a shift, `++`, `--`, or one of their compound assignments. Of these, only `+` and `+=` work on strings. | compile |
| Byte does not fit | A character or number literal that is assigned to `s[i]` does not fit in a `u8`, such as `'€'` | compile |
| Index out of bounds | The index in `s[i]` is negative, or not less than `length(s)`. The null character after the text cannot be accessed either. | compile, runtime |
| No memory left | There is no memory left for the text of a new, copied or extended `string` | runtime |

Not an error: changing single bytes so that the text is no longer valid UTF-8.

For a string that is null, see [Null and references](references.md#errors).
