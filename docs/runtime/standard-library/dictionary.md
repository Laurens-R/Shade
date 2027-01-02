# Dictionary

A `dictionary<TKey, TValue>` contains values, each with a key to find it by. Finding a key takes about the same time in a large dictionary as in a small one. It is in the module `std::collections`, in `dictionary.shade`, and is written completely in Shade.

```shade
import "$lib/std/console.shade";
import "$lib/std/dictionary.shade";

std::collections::dictionary<string, i32> ages = std::collections::dictionary<string, i32>();

ages.set("anna", 41);
ages.set("bob", 35);
ages.set("anna", 42);           // replaces 41
ages.get("bob") += 1;     // changes the value in the dictionary

foreach (string name in ages.keys()) {
    std::console::print_line(name + " is " + ages.get(name));
}

if (ages.get("carol") :== null) {
    std::console::print_line("The age of carol is not known.");
}
```

```text
anna is 42
bob is 36
The age of carol is not known.
```

## Methods

| Method | |
|---|---|
| `set(const TKey key, const ref TValue value)` | Stores a copy of the value. If the key is already there, its value is replaced. |
| `get(const TKey key) -> ref TValue` | The value in the dictionary itself, not a copy. Null if the key is not there. |
| `has(const TKey key) -> bool` | whether the key is there |
| `remove(const TKey key) -> result` | Removes the key and its value. An error if the key is not there. |
| `keys() -> owned TKey[]` | a new array with a copy of each key, and exactly that length |
| `get_size() -> u64` | the number of keys |
| `clear()` | removes every key and value, and releases the memory that the dictionary has used for them |

- `dictionary<TKey, TValue>()` makes an empty dictionary.
- Test the result of `get` with `:== null` or `!== null`, which compare the address and not the value. Using a value that is null is a runtime error.
- `remove` returns a [result](results.md). If the key is not there, its code is `std::collections::errors::key_does_not_exists`, which is 5002.
- To use a value only if it is there, call `get` once and keep the `ref`. Calling `has` first searches twice:

```shade
ref i32 age := ages.get("anna");

if (age !== null) {
    age += 1;
}
```

- `keys()` has the keys in the order in which they were added. Replacing a value does not change that order. Only `remove` does: the last key takes the place of the removed one. The order is the same on every platform.
- The dictionary can be changed during a `foreach` over `keys()`, because that is a separate array.
- A dictionary can be [moved but not copied](../../language/structs.md#copying-and-moving).

### How long a value can be used

The `ref` of `get` refers to the value in the dictionary. Do not use it any more after a `set` with a new key, a `remove` or a `clear`, because these can move or release the values. Call `get` again, or make a copy:

```shade
i32 age = ages.get("anna");
```

`set` itself can take a value of the same dictionary: `ages.set("carol", ages.get("anna"))` works.

## Keys and values

The keys follow the [rules of a set](set.md#keys): a number, `bool`, `char`, enum or `string`.

`TValue` can be every type that can be copied and has a [zero value](../../language/variables.md#zero-value). Two kinds of types do not work:

- Something that can only be moved, such as a `file` or another dictionary, because `set` makes a copy. This is a compile error.
- A `ref`, because assigning to a reference changes what it refers to. `set` then ends with a runtime error. Use a struct with the `ref` as a field instead:

```shade
struct owner {
    ref person target;
}
```

## How it works

The keys are in the same [hash table](set.md#how-it-works) as those of a set. The values are in an array next to it, without gaps, each at the index of its key. `remove` therefore moves the last value to the place of the removed one, as the table does with the key.

## Tests

`dictionary_tests.shade` in `lib/std/shade/tests` tests each method, each kind of key, values of several types, changing a value through `get`, a struct with a reference as the value, the order of `keys`, growing, and a value of the dictionary that is given to `set`. One test sets and removes thousands of keys in a mixed order, and compares the dictionary with an array.

## Benchmarks

`dictionary_benchmarks.shade` in [`lib/std/shade/benchmarks`](benchmark.md#benchmarks-of-the-standard-library) measures `get`, `has`, `set` and `remove` with numbers and texts as keys. Each operation is a row, and each number of keys a column.
