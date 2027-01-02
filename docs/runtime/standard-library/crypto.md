# Cryptography

The module `std::crypto` encrypts data, stores passwords safely, and signs data. It is in `crypto.shade`. For a hash without a key, see [Hashing](hashing.md). For numbers that nobody can guess, see [Random numbers](random.md).

```shade
import "$lib/std/console.shade";
import "$lib/std/crypto.shade";

owned u8[] encrypted <- std::crypto::encrypt("meet me at noon", "a long password");
std::result<string> text = std::crypto::decrypt_text(encrypted, "a long password");

if (text.is_ok()) {
    std::console::print_line(text.value);       // meet me at noon
}

const string stored = std::crypto::hash_password("hunter2");
std::crypto::verify_password("hunter2", stored);    // true
```

## Choosing a function

| To | Use |
|---|---|
| keep data secret | `encrypt` and `decrypt` |
| check a password when somebody logs in | `hash_password` and `verify_password`. Never store the password itself, also not encrypted. |
| see whether data was changed, if it can be read by everybody | `sign` and `verify` |

## Encryption

| Function | |
|---|---|
| `encrypt(data, key) -> owned u8[]` | encrypts a `string` or `const u8[]` |
| `decrypt(const u8[] data, key) -> result<owned u8[]>` | the original bytes |
| `decrypt_text(const u8[] data, key) -> result<string>` | the same as a text, for a text that was encrypted |
| `create_key() -> u8[32]` | a new key that nobody can guess |

`key` is one of these, and `decrypt` needs the same one:

| Type | |
|---|---|
| `const u8[32]` | A key of `create_key`. Use this if the program keeps the key itself. |
| `string` | A password that a person remembers. This is slow on purpose, so that trying many passwords takes very long. See [Passwords](#passwords). |

- If the key or password is wrong, or if a single bit of the data was changed, `decrypt` gives an error, and never wrong data. The code is `std::crypto::errors::cannot_decrypt`, which is 6000. It is not possible to see which of the two it was.
- Encrypting the same data twice gives other bytes each time, so nobody can see that it was the same.
- The size is not secret: the result is 65 to 80 bytes longer than the data with a key, and 81 to 96 with a password.
- Data that is encrypted with a key cannot be decrypted with a password, and the other way around.
- Whoever has the key can decrypt everything. A key that is written in the source of a program can be found in the program.
- If the key or password is lost, the data is lost.

## Passwords

| Function | |
|---|---|
| `hash_password(string password) -> string` | a text to store, for example in a file or database |
| `verify_password(string password, string stored) -> bool` | whether the password belongs to the stored text |

- Nobody can calculate the password from the stored text. Somebody who steals it can only try passwords one by one.
- Each call gives another text for the same password, because it contains a random *salt*. Two people with the same password are therefore not visible, and a list that was calculated in advance has no use. Always compare with `verify_password`, and not with `==`.
- Both are slow on purpose: about a tenth of a second. Do not call them in a loop that draws a screen.
- The stored text contains the method and the number of rounds. If a later version of Shade uses more rounds, the old texts keep working.
- `verify_password` gives false for a text that `hash_password` did not make.
- The password is used as it is, with its spaces and capitals. An empty password is allowed: the program decides what is long enough.

## Signing

| Function | |
|---|---|
| `sign(data, const u8[] key) -> u8[32]` | the signature of a `string` or `const u8[]` |
| `verify(data, const u8[32] signature, const u8[] key) -> bool` | whether the signature was made from the same data and key |
| `equals(const u8[] a, const u8[] b) -> bool` | compares two secret values |

- Without the key, nobody can make the right signature. It therefore shows that data, such as a saved game or a message, comes from somebody with the key and was not changed.
- Signing does not hide the data.
- The same key signs and verifies. Everybody who can verify can therefore sign too.
- The signature is an HMAC-SHA256, which many other programs and services use as well. The key can have any length for that reason, but not 0, which is a runtime error. Use `create_key` for a new one.
- An old signature stays right. If an old message must not be accepted again, put a number or time in the data.
- `equals` and the two `verify` functions take the same time wherever the first difference is. With `==` in a loop, somebody who measures the time could find a secret value byte by byte. Only a different length is visible.

## Errors

- `null` is a runtime error, and so is a failure of the operating system. They are not a [`result`](results.md), because a program cannot do anything about them.
- A `u8[]` can be assigned to a `u8[32]`, for example to use a key that was read from a file. Another length is a [runtime error](../../language/types/arrays.md).

## How it works

Shade has no implementation of its own. The operating system does the calculations:

| | macOS | Windows |
|---|---|---|
| AES, HMAC, PBKDF2 and random bytes | CommonCrypto | the Cryptography API: Next Generation (`bcrypt`), from Windows 10 |

### Encrypted data

| Bytes | Contents |
|---|---|
| 1 | the format: 1 for a key, 2 for a password |
| 16 | the salt, only for a password |
| 16 | the first block for AES (*IV*), random for each call |
| a multiple of 16 | the data, encrypted with AES-256 in CBC mode, with PKCS #7 padding |
| 32 | the HMAC-SHA256 of everything before it |

- A password first becomes a key of 32 bytes with PBKDF2, HMAC-SHA256, the salt and 600,000 rounds.
- The key is not used directly. The HMAC-SHA512 of the text `shade encryption` with that key gives 64 bytes: the first 32 are for AES, and the others for the HMAC. The same key can therefore also be used for `sign`.
- `decrypt` first compares the HMAC, and only then decrypts. Changed data never reaches AES.
- Every platform gives the same format, so data can be exchanged.
- AES-GCM does all of this at once, but macOS does not have it in the public headers for C. The format has a number so that it can be added later.

### Stored passwords

`pbkdf2-sha256$600000$`, the salt of 16 bytes, `$` and the result of 32 bytes. Both are written with two hexadecimal digits for each byte. 600,000 rounds is what OWASP advises for PBKDF2 with HMAC-SHA256.

### In C++

| Class in `lib/std/native` | Responsibility |
|---|---|
| `crypto_functions` | the host functions |
| `data_encryption` | the format of encrypted data |
| `password_hash` | the text of a stored password |
| `system_crypto` | the calculations of the operating system. Each one has its own implementation in `platform`. |
| `secret_memory` | compares without showing the difference in time, and overwrites memory |
| `hex_text` | bytes as hexadecimal digits, and back. Also for `std::hashing`. |

Keys that are derived, and decrypted data that is copied to the program, are overwritten in C++ as soon as they are not needed. The key, password and data of the program itself are not: they stay in memory until something else uses that memory.

This is not in Shade, because overwriting and comparing must not depend on what an optimizer removes.

## Tests

`crypto_tests.shade` in `lib/std/shade/tests` tests each function. HMAC is compared with the examples of RFC 4231. Data and a password that were encrypted with OpenSSL and Python must be decrypted, so a mistake that `encrypt` and `decrypt` both make is found too. Every bit of encrypted data is changed once, and the data is cut off at every length.

`tests/standard_library` tests the runtime errors, because these would end the other tests in Shade.

## Benchmarks

`crypto_benchmarks.shade` in [`lib/std/shade/benchmarks`](benchmark.md#benchmarks-of-the-standard-library) measures encrypting, decrypting and signing with a key for several sizes, and the time of a password.
