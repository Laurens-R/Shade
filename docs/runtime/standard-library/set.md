# Set

A `set<TKey>` contains keys, each at most once. Finding a key takes about the same time in a large set as in a small one. It is in the module `std::collections`, in `set.shade`, and is written completely in Shade.

```shade
import "$lib/std/set.shade";

std::collections::set<string> names = std::collections::set<string>();

names.add("anna");          // true
names.add("anna");          // false: it is already there
names.has("anna");          // true
names.remove("bob");        // false: it is not there
```

## Methods

| Method | |
|---|---|
| `add(const TKey key) -> bool` | Adds a copy of the key. False if it is already there; then nothing changes. |
| `remove(const TKey key) -> bool` | Removes the key. False if it is not there. |
| `has(const TKey key) -> bool` | whether the key is there |
| `keys() -> owned TKey[]` | a new array with a copy of each key, and exactly that length |
| `get_size() -> u64` | the number of keys |
| `clear()` | removes every key, and releases the memory that the set has used for them |

- `set<TKey>()` makes an empty set.
- `keys()` has the keys in the order in which they were added. Only `remove` changes that order: the last key takes the place of the removed one. The order is the same on every platform.
- The set can be changed during a `foreach` over `keys()`, because that is a separate array.
- A set can be [moved but not copied](../../language/structs.md#copying-and-moving).

## Keys

| `TKey` | Two keys are the same if |
|---|---|
| integer, `bool`, `char`, enum | they have the same value |
| `f32`, `f64` | they have the same value, so 0.0 and -0.0 are one key |
| `string` | they have the same characters |

- Every other type is a compile error at the place where the set is used. Structs have no `==`, so the set cannot compare them. Use one of their fields as the key.
- NaN is not equal to anything, also not to itself. Do not use it as a key: `has` never finds it, `remove` cannot remove it, and every `add` adds another one.
- A `string` that is null is a runtime error for `add`, `remove` and `has`. The error has the line in `key_table.shade`, because that is where the text is used.

## How it works

The keys are in a `key_table`, a private struct in `key_table.shade` that a [dictionary](dictionary.md) uses too. It has three arrays:

| Array | Contents |
|---|---|
| `items` | the keys, without gaps |
| `hashes` | the hash of the key at the same index in `items` |
| `slots` | the hash table: for each slot, the index in `items` plus 1, or 0 if the slot is empty |

- The hash is that of [`hash_fast`](hashing.md#choosing-a-function). For a `char` or enum, it is that of its value as a `u64`.
- The number of slots is a power of two, and starts at 16. The lowest bits of the hash give the first slot to look at. If that has another key, the next slot follows, and after the last slot the first one.
- The keys are only compared if their hashes are equal, because two keys can have the same hash.
- At most three quarters of the slots are used. The number of slots is doubled before there would be more. The keys do not have to be hashed again, because `hashes` has the results. Only `clear` makes the arrays smaller.
- `remove` moves later slots back to fill the gap, so that no mark for a removed key is needed. Removing many keys therefore does not make the set slower.
- The order of the keys does not depend on the hashes, because `hash_fast` can be different on another platform.

## Tests

`set_tests.shade` in `lib/std/shade/tests` tests each method, each kind of key, the order of `keys` with and without removing, and growing. One test adds and removes thousands of keys in a mixed order, and compares the set with an array of `bool`.

`tests/standard_library` tests what would end the other tests in Shade: a null text, a struct as a key and copying a set. It also tests NaN.

## Benchmarks

`set_benchmarks.shade` in [`lib/std/shade/benchmarks`](benchmark.md#benchmarks-of-the-standard-library) measures `has`, `add` and `remove` with numbers and texts, for sets from 10 to a million keys. Each operation is a row, and each number of keys a column. It also measures a search in an array, which is what a set has to be faster than.
