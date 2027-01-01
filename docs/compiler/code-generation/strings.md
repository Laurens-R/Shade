# Strings

This document describes part 5 of the [order of building](translation.md#order-of-building). The rules of the language are in [Strings](../../language/types/primitive-types.md#strings). The functions for text and the types of the host are in [Strings in the runtime](../../runtime/strings.md).

## Principles

- A text never changes after it has been made. Every operation that gives another text makes a new one.
- Several strings can therefore use the same text. A copy of a string only copies its address and length.
- A text counts how many strings use it. When the last one is gone, its memory is given back at once.
- A text cannot refer to anything else, so there can be no circles. This is why counting works for strings, while [objects](objects-and-ownership.md) have one owner instead.

## How a string is stored

A `string` is two registers: the address of the first byte and the length as an `i64`. In memory, the address is at offset 0 and the length at offset 8, as in a `T[]`. A null string has the address 0.

The length is that in bytes. In front of the text, there are two numbers of 8 bytes: how many strings use it, and how many characters it has:

```text
string:  address, length in bytes
            |
            v
| count | characters | h é l l o \0 |
```

The number of characters is determined once, when the text is made, because a text never changes. If it is the same as the length in bytes, the text only has ASCII characters. Every character is then one byte.

| Text | Where | Count at the start |
|---|---|---|
| made while the program runs | in a block of the [memory manager](../../runtime/memory.md), with exactly the size that it needs | starts at 1 |
| literal, or a text that the compiler calculates | in the [constant data](bytecode.md#parts-of-a-program), once for each different text | starts at 2<sup>62</sup>, so it never becomes 0 |

Because of that high number, the generated code never has to know whether a text is a literal. The constant data belongs to one `runtime` object, as all memory of a program, so its counts are never used by two threads.

`string s = "hello";` therefore requests no memory.

The text is always [valid UTF-8](../../runtime/strings.md#valid-utf-8). The generated code relies on that, and never checks it again.

### Characters

A `char` is one register of type `i32` with the code point. Its comparisons are unsigned, and its conversions to and from integers are those of a `u32`. `char(n)` also compares `n` with the limits of a [character](../../language/types/primitive-types.md#characters), before it is made smaller, and takes � if it is outside them. If the value of such a conversion is [known during compilation](../type-checker.md#literals-and-constants), it is one `constant`, without that check.

## Sharing and releasing

Two functions in the bytecode do the counting. `text_count_emitter` makes them, only if they are used:

| Function | What it does |
|---|---|
| share a text | If the address is not null: adds 1 to the count. |
| release a text | If the address is not null: subtracts 1, and calls `free_block` if the count is 0. |

They are ordinary functions, so that each use only needs a call. The optimizer can later put them at the place of the call, or remove a pair that has no effect.

| Statement | What happens |
|---|---|
| `string s = t;` | share the text of `t`, store its address and length |
| `string s = a + b;` `string s = f();` | store the new string. It already has a count for `s`. |
| `s = t;` | read `t`, share its text, release the text of `s`, store. This order is also correct for `s = s;`. |
| `s = a + b;` `s = f();` | calculate the new string, release the text of `s`, store |
| `s <- t;` | read `t` and make it null, release the text of `s`, store. The count of the moved text does not change. This order is also correct for `s <- s;`, which keeps the text. A `t` that is a variable, field or element becomes null, so it needs no [flag](objects-and-ownership.md#flags). |
| `s = null;` | release the text of `s`, store null |
| argument for a `string` parameter | share. The function releases its own parameters. |
| `return s;` with a local variable | a move, also in a branch of a `? :` |
| end of a block | release |

- A text that is known during compilation is not shared when it is stored, but the place that has it does release it. Its count can therefore become lower than 2<sup>62</sup>, but it never gets near 0.
- A `const string` with such a text is not released, because nothing has counted it. The same holds for a temporary value with one, as in `const ref string r := "x";`.
- For a temporary value, only the address is stored, because a release does not need the length.
- A copy never needs memory, so it cannot fail.
- A release never runs code of the program, so a target cannot be [lost](objects-and-ownership.md#lost-targets).
- The result of a call or `+` that is not stored is a [temporary value](objects-and-ownership.md#temporary-values), and is released at the end of the statement.

### Reading a text

An operand of `+` or a comparison, an index, `lengthof`, `byte_length`, `substring` and an argument for C only read a text. They do not change the count.

There is one exception. Operands are read [from left to right](../../language/expressions.md#order-of-evaluation), so in `a + f()` the function can give `a` another text, and release the one that was read. The same holds for `s[f()]` and `substring(s, f(), 1)`. If a later operand or argument contains a call or moves a variable, a text that comes from a variable, field or element is therefore shared, as a temporary value. This costs no copy. A `new`, a list and the zero value of a struct count as a call, because they can run a constructor.

## Joining

`a + b + c` is one operation, and not two. Otherwise, the first text would be copied again for each `+`.

1. `text_join_emitter` collects all operands of the `+` operators with the type `string` that are directly inside each other.
2. Each operand is read from left to right. Its address and length are stored in a list in a stack slot. Neighbours that are constant are one text, unless it would be longer than the [limit](#limits). An empty constant is left out. If code of a later operand can give another text to a string, such as a call, the statement shares the text of the string until it ends.
3. The two operands of a `+` get `check_null` directly after the right one has been read, at the position of that `+`. The error therefore comes at the same moment as if each `+` was calculated on its own.
4. `join_texts` receives the list, the total length in bytes and the total number of characters, requests one block, and copies all texts to it. `check no_memory_left` follows.

`s += x;` does the same as `s = s + x;`, but calculates the place of `s` only once. The old text of `s` is read before `x`, as for [numbers](translation.md#assignments). The old text is only released after the new one has been made, and is read from the place again for that, because `x` can have replaced it. Each `+=` makes a new text, so adding many small texts one by one copies the complete text each time. A separate type for building a text can solve this later, see [Later](#later).

## Comparing

| Operator | Bytecode |
|---|---|
| `==` `!=` | `equal_texts`. Null is allowed: it only equals null. The same address and length are equal at once. |
| `==` `!=` with `null` | a comparison of the address with 0 |
| `<` `>` `<=` `>=` | `check_null` for both operands, `compare_texts`, and a comparison of the result with 0 |

Bytes are compared as unsigned numbers. If one text is the start of the other, the shorter one is less.

## Indexes, `lengthof` and conversions

| Code | Bytecode |
|---|---|
| `lengthof(s)` | `check_null`, and a `load` of the number of characters in front of the text |
| `byte_length(s)` | `check_null`, and the length |
| `s[i]` | `check_null`, and `check_bounds` with the number of characters. If that is equal to the length in bytes, a `load` of the byte. Otherwise `get_character`. |
| a `string` as `bool` | a comparison of the address with 0. A `ref string` is followed first, because the string itself can be null. |
| `ptr(s)` | the address |
| a `bool` to text | the literal `true` or `false` |
| a number to text | `write_integer`, `write_unsigned`, `write_f32` or `write_f64` writes the text to a stack slot of 32 bytes. The result is the length. Smaller integers are extended first. |
| a `char` to text | `write_character`, in the same way. A constant one is a constant text. |
| `string(raw)` with a `ptr u8` | `create_text_of_c`, which writes the new string to a temporary place, and `check no_memory_left` |

- A number and a `char` give a *loose text*: an address and a length, but without a count in front of it. `+` and the comparisons can read it directly, so `"total: " + 5` only requests memory for the result. The number of characters is known: that of a number is its length, and that of a `char` is 1. Everywhere else, `create_text` first makes a real text of it, because the place that receives it can share it. Each loose text has a stack slot of its own, so an expression can have several.
- The text of a constant is known, also after an explicit conversion like `string(5)`. The language does not call that a constant expression, but the program does not have to make the text. No memory is requested for it.
- The text of an `f32` is not that of the same number as an `f64`: `0.1` as an `f32` must give `0.1`, and not `0.10000000149011612`.

## Characters of a string

`foreach (char c in s)` shares the text of `s` before the loop and releases it after the loop, also at `break` and `return`. The position starts at 0. Each pass does this:

1. End the loop if the position, which is in bytes, is the length.
2. Read the byte at the position. If it is less than 128, it is the character, and its size is 1. This needs no call.
3. Otherwise, `read_character` gives the character and its size.
4. Add the size to the position, and run the body.

The position increases before the body, so `continue` goes to step 1.

The variable can also be a `string`, because a `char` is [converted](../../language/types/conversions.md) to one automatically. Each pass then makes a new text, and releases it at the end of the pass, also at `continue` and `break`. A `foreach` through an array of numbers, `bool` or `char` values does the same for a `string` or a `const ref string`.

## A part of a string

`substring(s, start, count)`:

1. `check_null` for `s`. `start` and `count` are extended to an `i64` with their own sign.
2. `check text_part_out_of_bounds`: `start` is at most the number of characters, and `count` at most that number minus `start`, compared as unsigned numbers. A negative number is then too large.
3. The place and size of the part in bytes. If the text only has ASCII characters, these are `start` and `count`. Otherwise, `get_character_bytes` gives the size of the characters before the part, and then that of the part itself.
4. `create_text`, and `check no_memory_left`.

## Strings inside other types

Until this part, a type that must be released could never be [copied](../../language/structs.md#copying-and-moving). A struct with a string can do both, so `release_rules` and `can_be_copied` become independent answers.

- A string has 1 [step](objects-and-ownership.md#what-must-be-released): it stores null, and releases the text.
- `share_function_emitter` makes one function for each struct with strings that is copied. It shares every text in a value, at any depth. For the elements of an array, it makes one function with a loop, which gets the length. Arrays of every length, and a `T[]`, use the same one.
- A new place, such as a variable, a parameter or an element of a list, first gets the bytes. The texts in it are then shared.
- `p = q;` shares all texts of `q`, releases those of `p`, and then copies the bytes. That is also correct if both have the same texts. If both are the same *place*, which is only known while the program runs, nothing happens: the step would store null in the value that is copied. The same holds for `=` between arrays that exist already.
- The release of these types never runs a destructor, because a struct with a destructor cannot be copied. No temporary place is therefore needed, also not for each element of an array.
- After `return`, a local variable or a parameter is moved, also as a branch of a `? :`. Every other value that exists already is copied.
- The elements of a new array or a list are moved to the place that they are copied to. The elements of every other array are shared.
- A `foreach` variable that is a value gets a copy of the element, which is released after each pass. A `ref` refers to the element itself.
- A variable of a module that a function uses has its [zero value](structs-and-references.md#zero-values) again after it has been released at the end of the program. A field with a text as its default value gets that text, because it is part of the constant data.

## C

A `string` parameter gets the address of the text, and null is an address of 0. The text of a temporary value exists until the end of the statement. C may only read it: other strings can use the same text. This is not checked.

- C does not count or release anything. The statement therefore keeps every text that C uses, and shares it if a [later argument](#reading-a-text) can replace it.
- A `ref string` passes the address of the 16 bytes, as every `ref`.
- An argument for `...` with the type `string` or `ref string` passes the address of the text too.
- For a struct with strings, C gets a copy of the bytes that is not counted. C can change that copy, so the statement does not release it, but only the value that it was made of.
- The strings in a struct that C returns are shared directly after the call. They must be null, or strings that C received from Shade: a text of C itself has no count in front of it. A field for a text of C is a `ptr u8`. This is not checked.

## In the bytecode

- The constant data contains the count and the number of characters in front of each text. `data_address` gives the address of the text itself.
- `runtime_function` gets the [functions for text](../../runtime/strings.md#functions-for-the-generated-code).
- `runtime_error_kind` gets `text_part_out_of_bounds`.
- No new instruction is needed, and no new operation in the machine layer.

## Limits

| Limit | Value | If it is exceeded |
|---|---|---|
| A text that the compiler calculates | 16 MiB | a compile error at the `+` |

Without this limit, a list of constants that each double the previous one could use all memory of the compiler: `const string b = a + a; const string c = b + b;`. A text that the program makes itself has no limit of its own.

## Classes

| Folder in `compiler/frontend/emit` | Class | Responsibility |
|---|---|---|
| `texts` | `emitted_text` | Only data: an address and a length, the number of characters of a loose text, and whether it can be null |
| | `text_emitter` | An expression with the type `string`: only read, or for a place that keeps it |
| | `text_count_emitter` | The functions *share a text* and *release a text* |
| | `share_function_emitter` | The functions that share all texts in a struct, or in the elements of an array |
| | `text_join_emitter` | `+` and `+=` |
| | `text_comparison_emitter` | The comparisons |
| | `loose_text_emitter` | The text of a number, `bool` or `char`, and a real text of a loose one |
| | `character_emitter` | `s[i]`, `lengthof` and `byte_length` |
| | `substring_emitter` | `substring` |
| | `character_loop_emitter` | `foreach` with a string |
| | `constant_texts` | The constant data, with each text once |

`conversions` gets a `character_conversion_emitter`. The existing emitters for places, assignments, lists, `foreach`, conditions, arguments and declarations only get a case for a `string`. In `type_translator`, a `string` has its own `storage_kind`, so that no other code can treat it as a value of one register.

## Order of building

1. The specification in the lexer, parser and type checker: the type `char`, the types of character literals, `byte_length`, `substring`, `foreach` with a string, and `s[i]` as a value of the type `char`. With `char` in the emitter, for the host and in `print`, because it needs no memory.
2. The count in the constant data, and the functions for text in the runtime.
3. Literals, local variables, parameters, results, sharing, moving, releasing, `lengthof`, an index, null, and `string(raw)`, which gives the tests texts that are made while the program runs.
4. Joining, comparing, `substring`, `foreach`, and the text of numbers and characters. `number_text` moves to `shared`, so that the compiler can also calculate `"a" + 0.5`.
5. Structs, arrays and variables of modules with strings.
6. C, the types of the host, and `print`.
7. A separate review of the complete part.

## Tests

| Folder | Tests |
|---|---|
| `tests/emit` | One file for each class, with the text of the bytecode |
| `tests/programs` | Every example and every error of the specification. A function that replaces a text while it is read, `s = s`, `s += s`, `\0` inside a text, an empty text, characters of 1 to 4 bytes, null in every operation, a nested struct with strings, and no memory left at each kind of request. After each program, no block may be left. |

The tests also count the requests for memory: none for a literal or a copy, and one for a complete expression with `+`.

## Later

- **Remembered positions.** `s[i]` in a long text with other characters than ASCII reads from the start, so a `for` with `s[i]` over such a text of 100,000 characters takes in the order of a second. The runtime could remember the position of, for example, every 64th character. That does not change the language. It is only built if a measurement shows that it is needed.
- **A type for building a text**, with memory that can change and grow, as the `StringBuilder` of C# and Java. It is separate from `string`, and has no specification yet.
- **The optimizer** can remove counting that has no effect.
