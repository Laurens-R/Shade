# Strings in the runtime

This document describes the functions for text in the runtime, and strings in the [host interface](host-interface.md). How a string is stored and counted, and what the compiler generates, is in [Strings](../compiler/code-generation/strings.md).

## The block of a text

A text that is made while the program runs has a [block](memory.md#blocks) of its own. The value in that block is the count and the number of characters, of 8 bytes each, the text, and a null character. The memory manager does not know this: for it, a text is a block as every other one, and needs no new function.

- The address in a string is that of the text, 16 bytes after the address of the block.
- `end` and a runtime error give back the memory of all texts, as that of every other block.
- The size of the block, which also counts for the [memory limit](memory.md#showing-and-limiting-memory), is the length plus 17: the two numbers and the null character.
- A text that is left at the end in a debug build is shown with the line that made it.

## Functions for the generated code

`call_runtime` can call these. A *list* is the address of a number of strings after each other, each with an address and a length. Every length is in bytes.

| Function | Parameters | Result |
|---|---|---|
| `create_text` | address, length, number of characters | the address of a new text with a copy of the bytes, or null if there is no memory |
| `join_texts` | list, number of texts, total length, total number of characters | the address of a new text, or null if there is no memory |
| `equal_texts` | address, length, address, length | `bool` |
| `compare_texts` | address, length, address, length | an `i32`: negative, 0 or positive |
| `create_text_of_c` | place, address | whether there was memory. Checks the text of C, and stores a new string in the place, or null for a null address. |
| `get_character` | address, length, index | the character, as an `i32` |
| `get_character_bytes` | address, number of bytes that are left, number of characters | how many bytes these characters take |
| `read_character` | address, number of bytes that are left | an `i64`: the character in the lowest 32 bits, and its number of bytes in the highest |
| `write_character` | address of 32 bytes, character | the length of the text |
| `write_integer`, `write_unsigned`, `write_f32`, `write_f64` | address of 32 bytes, value | the length of the text, without a null character |

- The first two and `create_text_of_c` receive the memory manager and the position of the call, as `allocate` does. The count of a new text is 1. The others receive the memory manager too, because the [adapter](../compiler/code-generation/backend.md#checks) always passes it, but do not use it.
- Only `equal_texts` and the second parameter of `create_text_of_c` can be null. For all others, `check_null` comes first. An empty text is never null: it has a block with only the null character.
- If there is no memory, `create_text_of_c` stores null in the place.
- `join_texts` trusts the two totals. They cannot become too large for 64 bits: a text is smaller than 2<sup>47</sup> bytes, and a [function](../compiler/code-generation/limits.md) has at most 2<sup>15</sup> operands.
- 32 bytes is `loose_text_size` in `shared/limits.hpp`. The longest number takes 24 bytes, such as `-1.7976931348623157e+308`.
- `free_block` gives back a text, with the address of its block.
- `get_character` and `get_character_bytes` go through at least 8 bytes at a time, by counting the bytes that start a character.
- These two and `read_character` never read more than the bytes that are left, also if C has written an invalid text. `write_character` writes � for a number that is no character.
- `get_character` gives � for an index outside the text, and `get_character_bytes` gives all bytes that are left if there are fewer characters. The generated code checks both before the call, so this cannot happen in a correct program. `read_character` gives � and 0 bytes if no bytes are left.
- For bytes that are not valid, `get_character` and `read_character` give �. `read_character` then also gives the number of bytes that one � [replaces](#valid-utf-8).
- None of these functions gives a runtime error or an exception.

## Host

`shade::runtime_string` is the C++ type for a `string`. It takes 16 bytes.

| Member | Result |
|---|---|
| `length()` | the number of characters |
| `operator[]` | a character, as a `char32_t` |
| `get_text()` | a `std::string_view` of the bytes, without a copy |
| `operator bool` | whether it is not null |

- The first three throw a `shade::runtime_error` for a null string, and `operator[]` also for an index that is out of bounds.
- It can be copied and moved in C++. A copy shares the text and adds 1 to the count, and the destructor subtracts 1.
- If the count becomes 0, the destructor finds the memory manager through the header of the block, as the other [owned types](external-functions.md#creating-and-releasing) do. A literal has no block, but its count never becomes 0.
- `runtime.create_string(std::string_view)` makes a new text. Bytes that are not valid UTF-8 become �, see [Valid UTF-8](#valid-utf-8). If there is no memory, it throws a `shade::runtime_error`.
- A struct or fixed array with a string must be released, so it is passed by value as a `shade::value<T>`. C++ can copy such a struct, and then shares the texts in it.
- There is no pointer to a `shade::runtime_string`, because Shade has no [`ptr string`](../language/types/type-expressions.md#modifiers).
- After `end`, `exit` or a runtime error, the host can still read and copy a string that it has. Releasing it then gives back no memory: the destructor of the `runtime` does that. No string can be used after that destructor.
- The host has no line in the source, so a text that it creates and that is left at the end is shown without one.

### Why not `cstring`

`shade::cstring` is the [text type of the compiler](../compiler/texts.md). It is not the string of a running program:

| | `cstring` | `runtime_string` |
|---|---|---|
| Purpose | a text that C++ makes and changes | the `string` of the running program itself, which the generated code reads directly |
| Contents | can change and grow | never changes |
| Copy | copies all characters | shares the text, and adds 1 to its count |
| Memory | its own, from C++ | a block of the memory manager of the program |
| Size | that of a `std::string`: 24 bytes on the Mac | 16 bytes, as in Shade |
| Length | in bytes | in characters |
| Null | no | yes |

`cstring(s.get_text())` gives the host a copy of its own, which does not depend on the program.

A `char` is a `char32_t`. If a function of the host returns one that is no valid character, it becomes �. The same holds for one that the host passes to a function or constructor of Shade. A `char` inside a struct or array, or behind an address, is not checked, as for an [enum](../language/types/enums.md#enums).

## Valid UTF-8

Every text that is made in Shade is valid: literals are, joining valid texts gives a valid text, `substring` takes whole characters, and a `char` always is a character. Only text from C and from the host is checked, once, when a string is made of it.

- The check first only reads the text, and counts its characters. A valid one, which is nearly always the case, is then copied at once.
- Otherwise, each sequence of bytes that is not valid becomes one �, as Unicode recommends and C# does. Such a sequence is the longest start of a character that is not complete, or otherwise a single byte. The start `F0 9F 98` of an emoji therefore becomes one �, and the surrogate `ED A0 80` three.
- The size of the result is calculated first, so that the block has exactly the size that is needed.

## The command

The `shade` command and `shade-run` also register `print(string)` and `print(char)`. These write the bytes as they are, and a new line. Passing a string by value does not copy its text, so no version with a `const ref string` is needed. A null string is a runtime error.

## Classes

| Folder | Class | Responsibility |
|---|---|---|
| `shared` | `number_text` | The text of a number, now also for the compiler |
| | `unicode` | Exists already: the lexer uses it to read and write characters. It also gets the check of a complete text. |
| | `text_header` | In `shared/utils`, as the other two. Only data: the count and the number of characters in front of a text, and the way from a text to it |
| `runtime` | `runtime_string` | `shade::runtime_string` |
| `runtime/text` | `stored_string` | Only data: an address and a length, as a `string` is in memory |
| | `text_creator` | Creates and joins texts, and replaces invalid bytes |
| | `text_comparison` | Compares two texts |
| | `text_functions` | The functions for the generated code. They only call the classes above. |

## Tests

`tests/runtime/text` tests each function: the first and last character and one outside the text, texts with and without other characters than ASCII, characters of 1 to 4 bytes and the first and last one of each size, every kind of invalid UTF-8, null, an empty text, `\0` inside a text, bytes above 127, the memory limit at each request, and the smallest and largest number of each type. `tests/runtime` tests `shade::runtime_string` as a parameter, result, field and element, in both directions, also a literal that the host keeps, and a copy that is released after `end`.
