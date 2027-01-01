# Lexical structure

## Source files

- Shade source files use the extension `.shade`.
- A source file is encoded in UTF-8. Strings and comments can contain any character.
- A UTF-8 byte order mark at the start of the file is ignored.

## Whitespace

- Spaces, tabs and carriage returns separate tokens and have no other meaning.
- A newline has no meaning of its own: statements end with `;`, not at the end of a line.
- A newline separates tokens, like any other whitespace.

## Comments

```shade
// a line comment, up to the end of the line

/* a block comment,
   which can span lines */
```

- Comments produce no tokens.
- Comment markers inside a string literal are part of the string.
- Quotes inside a comment do not start a string.
- Block comments can be nested: every `/*` needs its own `*/`.
- A block comment that is never closed is a compile error, reported where the comment starts.

## Identifiers

Identifiers name modules, structs, functions, parameters, variables and fields.

An identifier must not be:

- empty
- a numeric or boolean literal
- a keyword
- the name of a primitive type or [SIMD type](types/simd.md)

An identifier consists of the letters `a`-`z` and `A`-`Z`, digits and `_`. It does not start with a digit. Any other character in an identifier is a compile error.

Identifiers are case-sensitive.

## Keywords

| Group | Keywords |
|---|---|
| Declarations | `import` `module` `struct` `enum` `func` `var` `constructor` `destructor` |
| Control flow | `if` `else` `for` `foreach` `in` `while` `break` `continue` `return` `exit` |
| Visibility | `private` |
| Creating objects | `new` |
| Size of a type | `sizeof` |
| Type modifiers | `owned` `const` `ref` `ptr` |
| Current value | `this` |
| Built-in functions | `lengthof` `byte_length` `substring` |
| Built-in functions for [SIMD](types/simd.md) | `simd_load` `simd_store` `simd_select` `simd_any` `simd_all` `simd_shuffle` `simd_cast` `simd_min` `simd_max` `simd_abs` `simd_sqrt` `simd_floor` `simd_ceil` `simd_trunc` `simd_round` `simd_sum` |
| SIMD types | `simd128` `simd256` |
| Literals | `true` `false` `null` |
| Primitive types | `bool` `char` `string` `u8` `u16` `u32` `u64` `i8` `i16` `i32` `i64` `f32` `f64` |

Keywords are case-sensitive, except `true` and `false`. See [Boolean literals](#boolean-literals).

## Literals

### Integer literals

| Form | Example |
|---|---|
| Decimal | `100` |
| Hexadecimal | `0xFF`, `0xff` |
| Binary | `0b1010` |

- The prefixes `0x` and `0b` are lower case. Hexadecimal digits can be upper or lower case.
- `_` can group the digits of every number literal, including floating-point literals: `1_000_000`, `0xFF_FF`, `1_000.5`. Only a single `_` between two digits is allowed, so `1000_`, `0x_FF` and `1_.5` are not valid.
- A literal never contains a sign. `-20` consists of two tokens, `-` and `20`, which the parser combines.

### Floating-point literals

```shade
3.5
1.5e-3
2e+8
```

- A decimal point with digits on both sides.
- An optional exponent: `e` or `E`, an optional sign, and at least one digit.
- `.5` and `5.` are not valid. This is deliberate, for readability.

### Boolean literals

`true` and `false`, in any casing: `true`, `True` and `TRUE` mean the same. None of these spellings can be used as an identifier.

### Character literals

```shade
'c'
'\n'
```

- A character literal holds exactly one character or one escape sequence. `''` is not valid.
- The character cannot be a newline in the source. Use `'\n'`.
- Its value is the Unicode code point of the character: 99 for `'c'` and 8364 for `'€'`.
- It is a [`char`](types/primitive-types.md#characters), unless it is [used as a number](types/conversions.md#types-of-literals). `u8 c = 'c';` is 99, and `u8 c = '€';` is a compile error.

### String literals

```shade
"this is some string value"
```

- A string literal is enclosed in double quotes.
- It can span source lines. The newline itself is **not** part of the value; all other characters are, including the indentation of the next line. Use `\n` for a newline in the value.
- A carriage return directly before the newline belongs to that newline, so the value is the same for Windows and Unix line endings.
- `""` is the empty string.
- A string that is never closed is a compile error, reported where the string starts.

```shade
"this is some
 string value"      // equal to "this is some string value"
```

### Escape sequences

These are valid in both string and character literals.

| Sequence | Value |
|---|---|
| `\n` | newline |
| `\t` | tab |
| `\r` | carriage return |
| `\0` | null character |
| `\\` | backslash |
| `\"` | double quote |
| `\'` | single quote |
| `\x41` | the ASCII character with this code, written as exactly two hexadecimal digits from `00` to `7F` |
| `\u{20AC}` | the Unicode character with this code point, written in hexadecimal digits |

Any other escape sequence, such as `\q`, is a compile error.

### Null literal

`null` means that there is no value. See [Null](types/references.md#null).

## Operators and punctuation

When several tokens can match, the longest one wins.

| Purpose | Tokens |
|---|---|
| Grouping | `(` `)` `{` `}` `[` `]` |
| Separators | `,` `;` |
| Path separator | `::` |
| Return type | `->` |
| Dynamic array | `[]` |
| Member access | `.` |
| [Variable arguments](functions.md#variable-arguments) | `...` |
| Attribute | `@` |
| Assignment | `=` |
| Compound assignment | `+=` `-=` `*=` `/=` `%=` `&=` `\|=` `^=` `<<=` `>>=` |
| Increment, decrement | `++` `--` |
| Arithmetic | `+` `-` `*` `/` `%` |
| Shift | `<<` `>>`, each read as two tokens, see below |
| Bitwise | `&` `\|` `^` `~` |
| Comparison | `==` `!=` `<` `>` `<=` `>=` |
| Reference comparison | `:==` `!==` |
| Logical | `&&` `\|\|` `!` |
| Conditional | `?` `:` |
| Reference assignment | `:=` |
| Move | `<-` |
| Compiler directive | `#` followed by a name, see below |

The meaning of each operator is covered in [Expressions](expressions.md).

### Shift operators and generics

The lexer always produces separate `<` and `>` tokens. Inside an expression, the parser combines `<<` or `>>` into a shift operator if there is nothing between the two characters. In a type expression they stay separate, so nested generic arguments such as `box<box<i32>>` need no space. This also holds for generic arguments inside an expression, as in `empty<box<i32>>()`.

Inside an expression, `<` after a name, or after `simd128`, `simd256`, `simd_load` or `simd_cast`, can start generic arguments or be a comparison. They are generic arguments if the `<` is followed by a valid list of types and a `>`, and the next token is one of `(` `)` `{` `[` `]` `,` `;`. Otherwise it is a comparison. The meaning of the names plays no part in this. Use parentheses for the rare case in which comparisons are meant:

```shade
f(a < b, c > (d));      // one argument: a<b, c>(d)
f(a < b, c > d);        // two comparisons
f((a < b), c > (d));    // two comparisons
```

### Compiler directives

`#` followed by a name is reserved for instructions to the compiler. No directives exist yet, so using one is a compile error.

### Consequences to be aware of

- `x<-1` is read as `x`, `<-`, `1`: a move. Inside an expression, such as `if (x<-1)`, that is a compile error. A comparison with a negative number needs a space: `x < -1`.
- `[]` is a single token. `[ ]`, with a space, is two tokens and does not denote a dynamic array.
- `:` and `::` are separate tokens that always end an identifier. Spaces around them are optional: `a::b` equals `a :: b`, and `c ? a:b` equals `c ? a : b`.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Invalid encoding | The source file is not valid UTF-8 | compile |
| Unclosed block comment | A `/*` has no `*/` of its own, also if it is nested. Reported where the comment starts. | compile |
| Unclosed string | A string literal has no closing `"`. Reported where the string starts. | compile |
| Unknown character | A character outside strings and comments does not belong to any token, such as `$` | compile |
| Invalid identifier | A name contains another character than `a`-`z`, `A`-`Z`, digits and `_`, starts with a digit, or is a keyword, a primitive type or a boolean literal in any casing | compile |
| Invalid digit separator | A `_` in a number is not between two digits, or there is more than one in a row: `1000_`, `0x_FF`, `1_.5`, `1__0` | compile |
| Invalid integer literal | The prefix is in upper case (`0XFF`), has no digits after it (`0x`), or is followed by a digit that its notation does not have (`0b12`) | compile |
| Invalid floating-point literal | There is no digit on one side of the decimal point (`.5`, `5.`), or no digit in the exponent (`2e+`) | compile |
| Invalid character literal | It is empty (`''`), holds more than one character or escape sequence, contains a newline itself, or is not closed | compile |
| Unknown escape sequence | The character after `\` is not in the [table](#escape-sequences), such as `\q` | compile |
| Invalid character code | `\x` is not followed by exactly two hexadecimal digits from `00` to `7F`, or `\u{ }` does not contain the code point of a Unicode character in hexadecimal digits | compile |
| Compiler directive | `#` is followed by a name. No directives exist yet. | compile |
| Space in `[]` | A dynamic array is written as `[ ]` | compile |
| Comparison read as a move | A comparison with a negative number inside an expression has no space, as in `if (x<-1)` | compile |
| Comparison read as generic arguments | A `<` after a name is followed by a valid list of types, a `>` and one of `(` `)` `{` `[` `]` `,` `;`, but the name does not belong to something generic | compile |

For a literal whose value does not fit, see [Literals and conversions](types/conversions.md#errors).
