# Random numbers

The module `std::random` makes random numbers. It is in `random.shade`, and has two modules with the same functions.

```shade
import "$lib/std/console.shade";
import "$lib/std/random.shade";

const i64 die = std::random::fast::rnd(1, 6);               // 1, 2, 3, 4, 5 or 6
const f32 speed = std::random::fast::rnd(0.5, 1.5);
const i64 session = std::random::secure::rnd();

// always the same number, because it has a seed
std::console::print_line(std::random::fast::rnd(1, 100, 42));
```

## Choosing a module

| Module | For |
|---|---|
| `fast` | games, simulations and everything creative. Somebody who sees some of the numbers can calculate the next ones. |
| `secure` | what nobody may be able to guess, such as the key of a session. It is slower. |

## Functions

| Function | |
|---|---|
| `rnd(i64 seed = 0) -> i64` | every `i64` is possible |
| `rnd(i64 from, i64 to, i64 seed = 0) -> i64` | from `from` to `to` |
| `rnd(u64 from, u64 to, i64 seed = 0) -> u64` | the same, such as `rnd(0, lengthof(items) - 1)` for the index of an array |
| `rnd(f32 from, f32 to, i64 seed = 0) -> f32` | from `from` to `to` |

- Both `from` and `to` are possible results. Each integer between them has the same chance.
- The order does not matter: `rnd(6, 1)` is the same as `rnd(1, 6)`.
- For an `f32`, the result is NaN if one of the two is NaN or infinite.
- Write both numbers in the same way: `rnd(0.0, 10.0)` or `rnd(0, 10)`. The [overload](../../language/functions.md#overloading) is chosen by their types, so `rnd(speed, 10)` with an `f32` is a compile error, and with an `f64` it gives an integer.

### Seeds

Without a seed, or with 0, each call gives another number, and each start of the program other ones.

With a seed, the result only depends on the arguments. The same call always gives the same number, also in another run and on another platform. It has no influence on any other call. Use this for something that looks random but must be the same again, such as the trees in a part of a world:

```shade
const i64 height = std::random::fast::rnd(3, 12, x * 1000 + y);
```

For several numbers, use another seed for each, such as `seed + 1` and `seed + 2`. Seeds that are close to each other give numbers that have nothing to do with each other.

**A seed makes `secure` predictable.** Whoever knows or guesses the seed knows the number. Never use a seed for something that must stay secret. The seed itself cannot be calculated from the number, but a small one can be found by trying them all.

## How it works

| | Without a seed | With a seed |
|---|---|---|
| `fast` | SplitMix64: a number that gets a fixed step further for each call, and goes through [`hash_fast`](hashing.md#numbers). It starts at a number of the system. It only repeats itself after 2^64 calls. | the same, but starting at the seed |
| `secure` | `std::random_device`, which gives numbers of the operating system | the first 8 bytes of the SHA-256 of the seed |

- Only the function that asks the system for a number is a function of the host. Everything else is written in Shade.
- The remainder of a division would give the lowest numbers a slightly larger chance. If a number is in the last, incomplete part of all possible numbers, the next one is used instead. With a seed, that is the next one of that seed.
- The C++ standard does not promise that `std::random_device` is secure. The libraries that are used here do: that of Apple uses `arc4random`, and that of Microsoft the generator of Windows.
- If the system has no random numbers, that is a runtime error.

## Tests

`random_tests.shade` in `lib/std/shade/tests` tests both modules: the limits, every possible result of a small range, the largest ranges, ranges with the numbers the other way around, and seeds. The results of `fast` with a seed are compared with those that the author of SplitMix64 gives. To see whether the chances are equal, it counts many results. The limits for that are so wide that a right program does not fail.

## Benchmarks

`random_benchmarks.shade` in [`lib/std/shade/benchmarks`](benchmark.md#benchmarks-of-the-standard-library) measures each function of both modules, with and without a seed.
