# Benchmarks in Shade

The module `benchmark` measures how long code in Shade takes. It is in `benchmark.shade`, and is written completely in Shade, with [`std::time`](time.md) for the clock. The speed of the compiler itself is measured by another [project](../../compiler/benchmarks.md).

```shade
import "$lib/std/benchmark.shade";
import "$lib/std/set.shade";

std::collections::set<i32> numbers = std::collections::set<i32>();

for (i32 number = 0; number < 1000; ++number) {
    numbers.add(number);
}

benchmark::run("has, 1000 keys", () {
    for (i32 number = 0; number < 1000; ++number) {
        benchmark::keep(numbers.has(number));
    }
}, 1000);
```

This is an ordinary program, which prints a table with a row for each benchmark:

```text
| Benchmark                                |     Median |    Fastest |    Slowest |
|------------------------------------------|-----------:|-----------:|-----------:|
| has, 1000 keys                           |    7.38 ns |    7.13 ns |    7.94 ns |
```

Run it without `--debug`. A debug build is not optimized, so its times say nothing about a program that is released.

## Functions

| Function | |
|---|---|
| `run(string name, ref func() code, u64 operations = 1) -> measurement` | measures the code, and prints the result as a row of the table |
| `start_table(string title)` | starts a new table, with a title above it |
| `start_table(string title, const u64[] sizes)` | the same, for a [table with sizes](#a-table-with-sizes) |
| `run_sizes(string name, const u64[] sizes, ref func(u64) -> measurement code)` | calls the code once for each size, and prints the medians as one row |
| `measure(string name, ref func() code, u64 operations = 1) -> measurement` | the same as `run` without printing |
| `keep<T>(const T value)` | uses a result, so that the optimizer does not remove the calculation. For numbers, `bool`, `char`, enums and `string`. |

`operations` is how often the code does the thing that is measured, such as the number of times that its loop runs. All times are divided by it. 0 counts as 1.

| Field of `measurement` | |
|---|---|
| `string name` | |
| `f64 nanoseconds` | the time of one operation: the median of all samples |
| `f64 fastest`, `f64 slowest` | the time of one operation in the fastest and the slowest sample |
| `u64 runs` | how often the code ran in each sample |

## The table

- Each row is printed as soon as its benchmark is done, so a long program shows how far it is.
- The header is printed before the first row. `start_table` is therefore only needed for a title, or to divide the results over several tables.
- All times are for one operation, in the unit that fits: ns, us (microseconds), ms or s.
- A name of more than 40 characters makes its own row wider.
- The table is also valid Markdown.

### A table with sizes

This shows how the time depends on a size, such as the number of keys in a set. Each benchmark is a row, and each size a column:

```shade
import "$lib/std/benchmark.shade";
import "$lib/std/set.shade";

const u64[3] sizes = { 10, 1000, 100000 };

benchmark::start_table("Median time by number of keys", sizes);

benchmark::run_sizes("has", sizes, (u64 size) -> benchmark::measurement {
    // not part of the time
    std::collections::set<u64> numbers = std::collections::set<u64>();

    for (u64 number = 0; number < size; ++number) {
        numbers.add(number);
    }

    return benchmark::measure("has", () {
        for (u64 number = 0; number < size; ++number) {
            benchmark::keep(numbers.has(number));
        }
    }, size);
});
```

```text
Median time by number of keys

| Benchmark                                |         10 |       1000 |     100000 |
|------------------------------------------|-----------:|-----------:|-----------:|
| has                                      |    5.47 ns |    7.39 ns |   11.72 ns |
```

- The code receives the size, makes what it needs, and returns the result of `measure`. Only what is inside `measure` is measured.
- A cell only contains the median. Use `run` to see the fastest and slowest sample too.
- `run_sizes` does not print a header, so `start_table` comes first, with the same sizes. Do not use `run` in the same table, because its columns are different.

## How it measures

1. The code runs 1 time, then 2 times, then 4 times and so on, until that takes at least 5 milliseconds. This is needed because the clock is too coarse for a single run of short code. It also fills the caches of the processor.
2. That number of runs is then measured 21 times. Each of these is a *sample*.
3. The result is the median of the samples, because another program that interrupts one of them makes that sample much slower, and an average would include that.

Code that takes longer than 5 milliseconds runs once for each sample, and 22 times in total.

## Writing a benchmark

- **Use the results.** The [optimizer](../../compiler/optimizer.md#6-code-without-a-use) removes a calculation if nothing uses its result. Give it to `keep`.
- **Do not only use constants.** The compiler calculates `5 * 5` itself. Use values that change, such as the variable of a loop.
- **Repeat something short in the code itself**, and give the number of times as `operations`. Each run is a call of a function value, which takes about as long as a few simple instructions.
- **The code runs many times.** Each run must do the same work, so start with a new value if the code changes something. What is made before the call of `run` is not part of the time.
- Compare times of the same computer only. If the fastest and slowest sample are far apart, something else was using the processor: measure again.

## Benchmarks of the standard library

These are in `lib/std/shade/benchmarks`, with one file for each library, such as `set_benchmarks.shade`. Each file is a program of its own:

```bash
cmake-build-release/shade lib/std/shade/benchmarks/set_benchmarks.shade
```

- Such a file imports its library with `../`, as the [tests](../testing.md) do, so that it measures the source and not the copy in the lib folder.
- It uses every result completely. A result with several numbers, such as a vector, is stored in an array, because `keep` with only one of its numbers would let the optimizer leave out the others.
- It starts everything in `main`. A run of the tests in a folder does not call that, so it does not start the benchmarks.

`simd_benchmarks.shade` belongs to no library. It compares calculations with one number at a time to the same ones with [`simd128` and `simd256`](../../language/types/simd.md), for `f32`, `f64`, `i32` and `u8`, and a loop over an array of SIMD values to one statement for the complete array.

## Tests

`benchmark_tests.shade` in `lib/std/shade/tests` tests the number of runs, code of which the smallest possible time is known, dividing by `operations`, the order of the fastest, median and slowest sample, `keep` with each kind of value, and the text of the header and the rows, also with sizes. It never expects that something is fast, because that depends on the computer.
