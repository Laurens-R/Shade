# Hashing

The module `std::hashing` calculates a *hash*: a value of a fixed size that is made from any amount of data. The same data always gives the same hash, and other data almost always gives another one. It is in `hashing.shade`.

```shade
import "$lib/std/console.shade";
import "$lib/std/hashing.shade";

u8[32] hash = std::hashing::secure::hash_sha256("abc");
std::console::print_line(std::hashing::to_hex(hash));
// ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
```

## Choosing a function

| Module | Functions | Result | Use |
|---|---|---|---|
| `secure` | `hash_sha256`, `hash_sha512` | `u8[32]`, `u8[64]` | Nobody can find other data with the same hash. For checking that data was not changed, also on purpose. |
| `weak` | `hash_sha1`, `hash_md5` | `u8[20]`, `u8[16]` | It is known how to make other data with the same hash. Only for existing formats and protocols that require them. |
| `realtime` | `hash_fast` | `u64` | As fast as possible, for finding data in memory, such as in a table. Not for security. |

- **None of them is meant for passwords.** They are fast, so somebody can try very many passwords in a short time. Use [`hash_password`](crypto.md#passwords).
- The functions of `secure` and `weak` are standards. They give the same hash on every platform and in every other program.
- **`hash_fast` only has a meaning while the program runs.** It can give another hash on another platform, or in a program that was built with another version of Shade. Do not store it in a file, or send it to another computer.
- Different data can have the same `hash_fast`, so always compare the data itself as well. Somebody who chooses the data can do this on purpose.

## The data

Each function has three overloads, and `hash_fast` also has [some for numbers](#numbers):

| Parameters | What is hashed |
|---|---|
| `(string data)` | the bytes of the text as UTF-8, without the null character after it |
| `(const u8[] data)` | all elements |
| `(const u8[] data, u64 size)` | the first `size` elements, such as the part of a buffer that [`read`](files.md#the-struct-file) filled |

- A text gives the same hash as an array with the same bytes.
- Texts that look the same can have different bytes, such as `é` as one character or as an `e` with an accent after it. They then have different hashes.
- Nothing to hash is allowed: an empty text, an empty array and a `size` of 0 all give the hash of no data.
- `null` is a runtime error, and so is a `size` that is larger than the length of the array. The error has the line of the call in the program, because these functions are themselves [functions of the host](../host-interface.md#host-functions).

### Numbers

`hash_fast(value)` also takes every number type and `bool`. It is written in Shade, because a call of the host would take longer than the calculation.

- Equal values have the same hash, also if their types are different: the `i32` 5 and the `u64` 5 do, and the `f32` 1.5 and the `f64` 1.5 too. 0.0 and -0.0 are equal as well.
- An integer and a floating-point number with the same value have different hashes, except for 0 and 0.0. A number also has another hash than its text.
- Two different `u64` values never have the same hash. The same holds for two values of every other number type, except for NaN.
- Every bit of the value can change every bit of the hash, so a table can use only the lowest bits.
- An [enum](../../language/types/enums.md) needs a conversion, as everywhere: `hash_fast(u64(color::red))`.

## Results

A hash of `secure` and `weak` is a fixed array of bytes, in the order of the standard. It does not fit in a number.

`to_hex(const u8[] bytes) -> string` writes each byte as two hexadecimal digits, with lower case letters. This is how hashes are usually written. It works for every array of bytes, and gives an empty text for an empty one. `null` is a runtime error.

Arrays have no `==`. Compare two hashes as text:

```shade
if (std::hashing::to_hex(std::hashing::secure::hash_sha256(contents)) == expected) {
    // the contents are what they should be
}
```

## In C++

The STL only has `std::hash`, and none of the standards above. Every operating system that Shade supports does have them, so Shade has no implementation of its own, and needs no other library.

| Function | Uses |
|---|---|
| `hash_fast` | `std::hash<std::string_view>`, for texts and bytes. The one for numbers is in `hashing.shade`. |
| all others on macOS | CommonCrypto, a part of the system library |
| all others on Windows | the Cryptography API: Next Generation (`bcrypt`), from Windows 10 |

| Class in `lib/std/native` | Responsibility |
|---|---|
| `hashing_functions` | The host functions. It checks `size`. |
| `hex_text` | Makes the text of `to_hex`. |
| `digest` | Calculates SHA-256, SHA-512, SHA-1 and MD5 of a `std::span` of bytes, as a `std::array`. Each operating system has its own implementation in `platform`. |

- Both systems use an unsigned integer of 32 bits for the number of bytes. `digest` therefore passes larger data in parts.
- A failure of the operating system is a `std::runtime_error`, and therefore a runtime error in Shade. It is not a [`result`](results.md), because it does not depend on the data, and a program cannot do anything about it.
- CommonCrypto marks MD5 as deprecated, because it is not secure. The warning is only turned off around these calls. That it is not secure is why the function is in `weak`.

## Tests

`hashing_tests.shade` in `lib/std/shade/tests` tests each function with the examples of its standard (FIPS 180-4 and RFC 1321), no data, data around the size of a block, one million bytes, a text and an array with the same bytes, a part of an array, and characters outside ASCII. For `hash_fast`, it tests that the same data gives the same hash and other data another one, and never an exact value. For numbers, it also tests each type, and how well the lowest bits are spread if only a few bits of the numbers are different.

`tests/standard_library` tests each runtime error with its line, because that would end the other tests in Shade. It also tests that `digest` gives the same hash if the data is passed in parts.

## Benchmarks

`hashing_benchmarks.shade` in [`lib/std/shade/benchmarks`](benchmark.md#benchmarks-of-the-standard-library) measures every function for texts and bytes with several sizes, and `hash_fast` for numbers.
