# Texts in the compiler

`shade::cstring` in `shared` is the text type of the compiler: names, paths, the text of a token, the value of an AST node and error messages. It is not the string of a running program, see [Why not `cstring`](../runtime/strings.md#why-not-cstring).

## Storage

A `cstring` has one field: a `std::string`. The compiler has many texts, and most of them are short or empty. A `std::string` keeps such a text in itself, so that it needs no other memory:

| Standard library | Longest text without other memory | Size of a `cstring` |
|---|---|---|
| libc++ (Mac) | 22 characters | 24 bytes |
| MSVC (Windows) | 15 characters | 32 bytes, and more in a debug build |

- No code may depend on these numbers. They only make a difference in speed.
- An empty `cstring`, such as one that has just been created, never needs other memory.
- A copy only reserves what its own text needs, not what the original has reserved.
- Copying, moving and destroying are those of `std::string`.
- Nearly all functions are in the `.cpp` file. The exceptions are below.

## Functions in the header

These functions of `cstring` are in the header, as `constexpr`:

- `==`, for each of its four types
- `length` and `is_empty`
- `to_std_string_view` and `to_c_string`
- `is_digit`

They are called for nearly every character or token. The C++ compiler can only insert a function at the place of the call if it sees its code there. In the `.cpp` file, each of these small functions becomes a real call, which takes more time than the function itself.

Measured with them in the header and in the `.cpp` file (Mac, ARM64, release, the middle one of three measurements):

| Benchmark | In the header | In the `.cpp` file | Slower |
|---|---|---|---|
| `lexer`, `tokenize` | 231 ns for each line | 401 ns | 73% |
| `parser`, `first pass` | 112 ns | 120 ns | 6% |
| `parser`, `second pass` | 1,164 ns | 1,225 ns | 5% |

- Do not move these functions to the `.cpp` file.
- Only add another function here if a [benchmark](benchmarks.md) shows that it matters. All others belong in the `.cpp` file.

## Texts that are referred to

A pointer from `to_c_string` and a view from `to_std_string_view` are valid until the `cstring` changes, is **moved**, or is destroyed. A short text is a part of the `cstring` itself, so it gets another address when it is moved. Code that keeps a view must therefore make sure that the `cstring` stays in its place.

This also holds for a `cstring` in a `std::vector`, because the vector moves its elements when it grows.
