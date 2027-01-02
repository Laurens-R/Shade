# Performance of the compiler: measurements

Measured on 2026-12-25 with `cmake-build-release/benchmark`, on the Mac (ARM64). The first three sections are from before any optimization of the emitter or the backend, and after them come the [results](#result-of-the-improvements). See [Benchmarks](../docs/compiler/benchmarks.md) for what each one measures. Compare numbers only on the same computer, and run nothing else at the same time.

## From source to a program that can run

The mixed program of 50,000 lines takes about 0.33 seconds, or 6,500 to 6,700 ns for each line. The parts, measured separately:

| Step | ns for each line | Share |
|---|---|---|
| lexer | 440 | 7% |
| parser, first pass | 200 | 3% |
| parser, second pass, with the type checker | 2,360 | 37% |
| code analysis | 400 | 6% |
| bytecode emitter | about 680 (118 for each instruction) | 11% |
| checks while loading | about 330 (58 for each instruction) | 5% |
| machine code | about 1,960 (340 for each instruction) | 31% |

## By kind of program, in ns for each instruction

| Kind | Emitter | Verifier | Machine code |
|---|---|---|---|
| mixed | 118 | 32 | 326 |
| small functions | 165 | 40 | 324 |
| large functions | 80 | 23 | 499 |
| calculations | 91 | 29 | 226 |
| structs and arrays | 114 | 27 | 306 |
| strings | 86 | 31 | 375 |
| owned objects | 102 | 31 | 346 |
| lambdas | 117 | 31 | 376 |
| generic code | 151 | 33 | 388 |

Functions of 5, 20, 80 and 160 groups of statements take 266, 362, 711 and 1,101 ns for each instruction in the backend. Nested loops make no difference: 199 to 212 ns.

## Causes, from a profile

Backend:

- 78% of the time is in `asmjit`, of which 68% is choosing registers. The own code of `backend` takes about 20%.
- `BaseRAPass::bin_pack` copies the list of everything that is already divided for each register that it adds. It therefore takes more than proportional time in a large function, and 18% of all time in the measurement.
- 40% of the instructions only make an address or a constant: `slot_address` 21%, `constant` 13%, `offset_address` 6%. Each of them takes a register and an instruction of its own. `load` and `store` are another 31%.

Emitter:

- About 30% of the time is asking for memory and giving it back. The largest part is `instruction_writer::append` (18% of all time), because the lists of instructions and operands of each function start empty and grow step by step.
- `variable_flags::find_moves` takes 8%. It goes through the AST of each function once more.

## Result of the improvements

Built on 2026-12-25, see [faster-backend-build.md](faster-backend-build.md). The old and the new behaviour were measured directly after each other, on the Mac. The numbers are "before → after".

| Kind | Emitter, ns for each instruction | Machine code, ns for each instruction | From source to a program that can run, ns for each line |
|---|---|---|---|
| mixed | 99 → 83 | 308 → 235 | 5,986 → 5,454 |
| small functions | 155 → 128 | 298 → 251 | 4,994 → 4,726 |
| large functions | 71 → 51 | 442 → 164 | 7,441 → 5,620 |
| calculations | 88 → 71 | 220 → 160 | 5,421 → 5,007 |
| structs and arrays | 101 → 86 | 278 → 199 | 5,230 → 4,691 |
| strings | 75 → 60 | 328 → 250 | 6,514 → 5,814 |
| owned objects | 89 → 75 | 306 → 249 | 5,473 → 4,986 |
| lambdas | 99 → 85 | 320 → 247 | 9,039 → 8,302 |
| generic code | 125 → 109 | 333 → 278 | 28,970 → 27,033 |

The mixed program of 50,000 lines goes from 6,300 to 5,757 ns for each line: from 0.31 to 0.29 seconds.

| Size of a function | Machine code, ns for each instruction |
|---|---|
| 5 groups of statements | 260 → 151 |
| 20 groups of statements | 341 → 155 |
| 80 groups of statements | 645 → 177 |
| 160 groups of statements | 1,056 → 202 |

The time for a large function now grows nearly in proportion to its size. Functions with many block parameters are the exception, because these never share a register.

## The experiment before the design

Each improvement was first tried in a separate copy of the project, which all 3172 tests passed with everything switched on (release, ARM64).

Backend, in ns for each instruction of the bytecode, each column on top of the one before:

| Program | Before | Known values | Registers used again | Jumps and branches |
|---|---|---|---|---|
| mixed | 320 | 243 | 246 | 235 |
| small functions | 304 | 253 | 271 | 254 |
| large functions | 456 | 311 | 169 | 161 |
| calculations | 228 | 180 | 173 | 158 |
| structs and arrays | 285 | 203 | 210 | 198 |
| strings | 339 | 267 | 269 | 256 |
| owned objects | 316 | 259 | 269 | 253 |
| lambdas | 339 | 254 | 266 | 250 |
| generic code | 340 | 276 | 289 | 284 |
| 160 groups of statements | 1,085 | 659 | 198 | 193 |

Emitter, in ns for each instruction:

| Program | Before | Lists used again | And moves only found when needed |
|---|---|---|---|
| mixed | 104 | 88 | 87 |
| small functions | 161 | 135 | 133 |
| large functions | 69 | 60 | 51 |
| calculations | 91 | 75 | 72 |
| structs and arrays | 105 | 92 | 90 |
| strings | 79 | 65 | 67 |
| owned objects | 94 | 79 | 79 |
| lambdas | 107 | 94 | 91 |
| generic code | 132 | 122 | 115 |

From source to a program that can run, in ns for each line: mixed 6,210 to 5,630 (9%), large functions 7,680 to 5,730 (25%), generic code 29,870 to 27,620 (8%), mixed with 50,000 lines 6,500 to 5,880 (10%).

The compiled programs are faster too, in seconds for a complete run: counting prime numbers 0.72 to 0.39, multiplying matrices 0.62 to 0.47.

## Rejected

Finding the moved variables in the code analysis: with no search at all, the emitter is at most 6% faster than when it only searches when needed, and mostly 1 to 3%. That is not worth a connection between the analysis and the emitter.

## Later

| Change | Where | Expected |
|---|---|---|
| Keep local variables in registers | the optimizer | Fewer `load` and `store`, for the backend and for the running program |
| Make the machine code of functions on several threads | `backend` | Large on a computer with several cores, but a new design with one `asmjit` compiler for each thread |

## The second pass of the parser

Measured on 2026-12-25 on the Mac (ARM64, release). First the result, then the profile and the experiment from before the design.

### Result of the faster parser

Old and new were measured one after the other, twice, and the lowest of the two counts. In ns for each line:

| Benchmark | Before | After | Less |
|---|---|---|---|
| lexer | 443 | 226 | 49% |
| parser, first pass | 194 | 109 | 44% |
| parser, second pass | 2,311 | 1,162 | 50% |
| code analysis | 406 | 271 | 33% |
| lexer, parser and code analysis, 50,000 lines | 3,561 | 1,843 | 48% |
| from source to bytecode, 50,000 lines | 4,165 | 2,613 | 37% |
| from source to a program that can run, 50,000 lines | 5,917 | 4,233 | 28% |

The 50,000 lines go from 0.30 to 0.21 seconds. From source to a program that can run, for each kind of program:

| Program | Before | After | Less |
|---|---|---|---|
| mixed | 5,654 | 3,994 | 29% |
| small functions | 4,901 | 3,119 | 36% |
| large functions | 5,768 | 3,673 | 36% |
| calculations | 5,183 | 3,306 | 36% |
| structs and arrays | 4,854 | 3,305 | 32% |
| strings | 5,985 | 4,414 | 26% |
| owned objects | 5,153 | 3,926 | 24% |
| lambdas | 8,630 | 6,189 | 28% |
| generic code | 27,895 | 21,122 | 24% |

The second pass of a [large definition](../docs/compiler/benchmarks.md#large-definitions). The limit of the design is 50% more for each line:

| Definition | 1,000 lines | 16,000 lines | More |
|---|---|---|---|
| functions | 450 | 461 | 3% |
| variables | 2,207 | 2,305 | 4% |
| local variables | 1,835 | 1,904 | 4% |
| fields | 487 | 502 | 3% |
| methods | 348 | 364 | 5% |
| enum | 77 | 82 | 6% |
| overloads | 448 | 499 | 11% |
| structs | 318 | 372 | 17% |

The small functions of `cstring` must stay in the header, see [Functions in the header](../docs/compiler/texts.md#functions-in-the-header).

### Causes, from a profile

The time is spread over the whole parser. No single function takes more than a few percent itself, but the same few habits come back everywhere. For the mixed program:

| Cause | Share | Why |
|---|---|---|
| Making, copying and releasing texts | 16% | Every `cstring` asks for memory of its own, also an empty one. Each AST node has one. |
| AST nodes | 15% | `build_expression_tree` moves each node through three lists, also if there is only one node. `convert_to_type` copies a node that already has the right type. |
| Comparing texts | 11% | A keyword or symbol is recognised by its text, again for each question about the token. |
| Other memory | 10% | Mostly the small lists of the range parser and of the nodes |
| Dividing paths | 10% | `get_parts_from_path` makes a list of texts, also if only the last name is needed |
| Finding names in a table | 4% | The key is copied to a `std::string` first |
| Names of types | 4%, and 9% for large functions | Two types are compared by writing both names |

A line asks for memory 42 times on average, and 222 times in generic code. Generic code is slow because the body of a function is parsed again for each instance. That is the design, and it stays the same.

### Growth

The time for each line is not constant. A name is searched by going through all modules, types and functions of a module one by one. In ns for each line, for the second pass:

| Program | Lines | Now | With an index of the names |
|---|---|---|---|
| small functions, in many modules | 10,000 | 2,161 | 936 |
| the same | 200,000 | 4,623 | 1,072 |
| one module with only functions | 2,500 | 2,062 | 782 |
| the same | 40,000 | 8,719 | 942 |

The last column also has the other improvements.

### Improvements that were tried

Each one on top of the one before, in ns for each line of the mixed program:

| # | Improvement | Second pass | Less than at the start |
|---|---|---|---|
| | now | 2,189 | |
| 1 | `cstring` keeps a short text in itself, without other memory, and its small functions are in the header | 1,531 | 30% |
| 2 | `build_expression_tree` moves nodes less, and a node with the right type is not copied | 1,385 | 37% |
| 3 | Types are compared without writing their names | 1,325 | 39% |
| 4 | Paths are divided without making new texts, and a table is searched without copying the key | 1,211 | 45% |
| 5 | A token stores its spelling as a number, and whether it is an identifier | 1,084 | 50% |
| 6 | An index of the names in each module | about the same | 48 to 50%, but the time no longer grows with the program |

The complete chain, in ns for each line:

| Part | Now | With all improvements |
|---|---|---|
| lexer, 50,000 lines | 456 | 232 |
| first pass | 204 | 159 |
| second pass | 2,373 | 1,229 |
| code analysis included, 50,000 lines | 3,739 | 2,056 |
| from source to a program that can run, 50,000 lines | 6,182 | 4,572 |

By kind, the second pass takes 45 to 56% less time, and the complete chain 19 to 31% less.

### Growth in other programs

Measured on 2026-12-25 for the design, with programs that have one large definition. In ns for each line of the second pass, **with the six improvements above**:

| Program | 1,000 lines | 4,000 | 16,000 | Cause |
|---|---|---|---|---|
| variables of one module | 9,302 | 21,527 | 76,999 | `find_variable` and three others go through all variables |
| overloads of one function | 4,998 | 19,582 | 72,839 | `has_same_parameters` for every pair, which writes the names of all types |
| local variables | 4,479 | 12,064 | 39,752 | `find_variable` goes through all variables |
| fields | 1,533 | 4,693 | 16,211 | `find_field` |
| names of an enum | 914 | 2,929 | 9,635 | `find_enum_entry` |
| structs that contain the one before | 320,026 | more than 20 seconds | | the size is calculated again through all levels |
| ordinary statements | 1,726 | 1,770 | 1,828 | does not grow |

Methods grow in the same way: 94% of the time is in `find_methods`.

A struct with two fields of the struct before it takes twice as long with every level. With 20 levels, the second pass takes 1.5 seconds for 20 lines. The emitter asks for these sizes as well.

Storing the sizes was tried, and the same tests pass as before:

| Program | Before | With stored sizes |
|---|---|---|
| 1,000 lines with structs that contain the one before | 320,026 | 289 |
| 4,000 lines of the same | more than 20 seconds | 288 |
| 8 levels with two fields each | 14,329 | 1,038 |
| 30 levels | would never end | 1,211 |
| 30 levels, with the innermost struct declared last | not measured | 11,770 |

Tables for the names in structs, enums and functions, and for variables of modules, and the key for overloads, were **not** tried. Those for modules, types and functions were, see improvement 6.

`release_rules` of the emitter also goes through all fields inside a struct, for `needs_release`, `has_destructor` and `get_step_count`. It took 1% of the emitter with 17 levels, but would also double with every level. Not designed.

### The design

Written on 2026-12-25, see [faster-parser-build.md](faster-parser-build.md). Approved and built on the same day.

### Found on the way: solved

`external_function_value_programs.release_that_is_too_deep` failed in a release build. The runtime calculated the limit of the stack from the address of a variable of one byte, which the C++ compiler can place anywhere. The stack pointer is always a multiple of 16. How many calls just fit therefore depended on the build of the runtime, and in some builds a release was never the first call without room. The limit is now a multiple of 16, with `limits::stack_alignment`, see [Stack](../docs/compiler/code-generation/limits.md#stack). The test did not change. All 3194 tests pass in debug and in release.

## Result of the optimizer

Measured on 2026-12-26 on the Mac (ARM64, release), with and without the [optimizer](../docs/compiler/optimizer.md).

### Programs

The [repeated programs](../docs/compiler/benchmarks.md#repeated-programs) and the large program, in ms:

| Program | Without | With | Speed |
|---|---|---|---|
| small functions | 6.77 | 1.76 | 3.8 times |
| arrays and structs | 1.86 | 0.64 | 2.9 times |
| sorting | 2.72 | 1.07 | 2.5 times |
| calculations | 4.72 | 2.66 | 1.8 times |
| large program | 9.67 | 9.27 | 1.04 times |
| strings | 4.51 | 4.53 | the same |
| owned objects | 14.34 | 14.33 | the same |
| lambdas | 2.13 | 2.33 | 0.91 times, see Q455 |

The numbers differ by about 2% between two measurements. Most time of strings and owned objects is in the runtime.

### Compile time

| Mixed program of 50,000 lines, ns for each line | Without | With |
|---|---|---|
| from source to bytecode | 2,388 | 3,379 |
| from source to a program that can run | 4,098 | 4,636 (13% more) |

The optimizer takes about 990 ns for each line, and the steps after it take about 450 ns less. For each kind of program, the total is 5% more (structs and arrays) to 17% more (small functions, strings). Large functions take 6% less.

### Without one of the passes

| Without | Programs that become slower | Time for each line |
|---|---|---|
| calls replaced by the function | small functions: 1.1 instead of 3.8 times | 4,685 |
| `value_simplifier` | none | 4,571 |
| the classes in `branches` | small functions 3.1, sorting 2.0, lambdas 0.70 times | 4,578 |
| the classes in `repeated` | arrays and structs 1.2, sorting 2.0, lambdas 0.70 times | 4,476 |
| `text_count_remover` | none | 4,581 |

Passes 2, 6 and 7 were not measured this way.

### Chosen limits

- `maximum_replacing_function_size` is 16. Up to there, replacing calls costs no compile time, because the backend has less to do. With 48, a build takes 12% longer, and only owned objects become faster, by 5%.
- `maximum_replacing_slots_size` is 64 bytes, for all replaced calls in one function together. With 0 and 256, there is no measurable difference.

- `maximum_only_call_function_size` is 1,024, chosen by the user on 2027-01-02, see [below](#functions-with-one-call).

### Functions with one call

Measured on 2027-01-02 on the Mac (ARM64, release). "Before" is the compiler without the removal of functions without a use, with the same benchmark. The limit is `maximum_only_call_function_size`. Two runs for the compile time, the lowest counts, and the same version differs by up to about 5%.

| Release build, ns for each line | Before | 16 | 64 | 256 | 1,024 | 2,048 | 4,096 | none |
|---|---|---|---|---|---|---|---|---|
| large functions | 3,641 | 3,645 | 3,882 | 3,791 | 3,806 | 4,476 | 4,341 | 4,487 |
| small functions | 3,657 | 3,171 | 3,339 | 3,230 | 3,252 | 3,258 | 3,084 | 3,252 |
| 50,000 lines | 4,928 | 4,997 | 5,078 | 5,215 | 5,208 | 5,052 | 4,925 | 5,028 |

| Running, ms | Before | 1,024 | 2,048 |
|---|---|---|---|
| large program | 12.15 | 11.27 | 11.66 |
| small functions | 1.19 | 1.29 | 1.29 |
| points with four fields | 0.69 | 0.73 | 0.73 |
| strings | 4.66 | 4.50 | 4.58 |
| owned objects | 14.33 | 14.03 | 14.26 |

- Running was measured once for "before" and 1,024, and twice for 2,048. `numbers one at a time` went from 1.84 to 1.46 ms and the same with `simd128` from 0.54 to 0.52. The others differ by less than 3%.
- `points with four fields` takes 0.69 ms up to a limit of 64, and 0.73 from 256.
- Without `overwritten_store_remover`, new values for an array of colors take 4.82 ms instead of 4.55, and new objects with many fields 5.06 instead of 5.00.

### Values chosen without a branch

Measured on 2026-12-27 on the Mac (ARM64, release), in ms, all with the optimizer. The limit is `maximum_select_instruction_count`, and 0 means without `select_maker`:

| Program | 0 | 2 | 4 | 6 | 8 |
|---|---|---|---|---|---|
| small functions | 1.74 | 1.33 | 1.18 | 1.18 | 1.19 |
| largest without a pattern | 5.30 | 2.89 | 2.88 | 2.88 | 2.90 |
| largest is almost always the first | 2.94 | 2.89 | 2.90 | 2.89 | 2.88 |
| calculations in an if (3 of them) | 4.21 | 4.15 | 1.80 | 1.85 | 1.81 |
| `if` without a pattern, 5 calculations | 4.20 | 4.20 | 4.21 | 1.86 | 1.86 |
| `if` that almost never runs, 3 calculations | 1.69 | 1.65 | 1.77 | 1.77 | 1.77 |
| `if` that almost never runs, 5 calculations | 1.65 | 1.63 | 1.64 | 1.85 | 1.86 |
| `if` that almost never runs, 7 calculations | 1.63 | 1.63 | 1.64 | 1.64 | 1.92 |

- The limit is 4. A higher one makes the worst case slower: 5% with 4, 12% with 6 and 18% with 8.
- The other repeated programs do not change. The rows with an `if` that are not in `repeated_programs` were only made for this measurement.
- From source to a program that can run, the mixed program of 50,000 lines takes 4,319 ns for each line without and 4,839 with the optimizer: 12% more.

### Faster optimizer

Lists of lists became one list (`grouped_values`), the size of a function is counted less often, and the passes for branches skip functions with one block. This saved 13% for the mixed program, from 185 to 162 ns for each instruction.

## Loops

Measured on 2027-01-02 on the Mac (ARM64, release), for the changes to [loops](../docs/compiler/optimizer.md#8-loops) in the optimizer. "Before" is the same executable with these passes off, because the place of code in memory makes one program differ by 40% between two executables. In ms, the fastest of 4 runs.

| Program | Before | After | |
|---|---|---|---|
| a small local array | 2.122 | 0.273 | 7.8 times as fast |
| columns of a large grid | 29.21 | 3.86 | 7.6 times |
| columns of a small grid | 2.031 | 0.791 | 2.6 times |
| the same calculation in each round | 1.417 | 0.645 | 2.2 times |
| sum of an array, with `foreach` or its length as the limit | 1.221 | 0.660 | 1.8 times |
| sum of an array with a constant limit | 1.578 | 0.906 | 1.7 times |
| small structs that are read, changed and written back | 0.683 | 0.401 | 1.7 times |
| objects in another order, few | 1.316 | 0.775 | 1.7 times |
| a sum of small structs by value | 0.319 | 0.202 | 1.6 times |
| the same points as an alias of `simd128`, also with a method | 0.484, 0.501 | 0.311, 0.316 | 1.6 times |
| small functions | 1.288 | 0.854 | 1.5 times |
| arrays and structs | 0.640 | 0.434 | 1.5 times |
| new values for an array of colors | 2.298 | 1.693 | 26% less |
| objects in another order, many | 79.4 | 58.7 | 26% less, but differs by 15% between runs |
| points with four fields | 0.733 | 0.556 | 24% less |
| one of sixteen small fields | 1.326 | 1.039 | 22% less |
| numbers one at a time, or as a calculation with arrays | 1.458, 0.242 | 1.211, 0.202 | 17% less |
| calculations, also in an `if` | 2.671, 1.789 | 2.241, 1.514 | 16% less |
| the largest number, both programs | 2.858, 2.854 | 2.657, 2.665 | 7% less |
| the same numbers with `simd128` and `simd256` | 0.520, 0.321 | 0.482, 0.302 | 6% to 7% less |
| sorting | 1.096 | 1.074 | 2% less |
| strings, lambdas, owned objects, new objects, a loop with a call | | | the same |

### Without one of the passes

| Without | Programs that become slower |
|---|---|
| `round_joiner` | most: sums of an array 1.85 times, small structs 1.6, small functions 1.5, calculations 1.2 |
| `loop_swapper` | columns of a large grid 7.5 times, of a small one 1.5 |
| `loop_check_mover` | columns of a large grid 7.4 times, points with four fields 1.3, small structs up to 1.15 |
| `counted_check_remover` | columns of a large grid 7.4 times, of a small one 1.5, sum with a constant limit 1.4, arrays and structs 1.25 |
| `loop_unroller` | a small local array 4.5 times |
| `calculation_mover` | the same calculation in each round 1.36 times, a sum of small structs 1.28. The large grid also takes 1.4 times as long. |
| `compared_check_remover` | none |

Moving calculations out of loops with a call too makes no difference: 2.038 and 2.042 ms for the program that was made for it, and at most 2% for the others.

### Prefetching

Built, measured and removed again. In ms, with a `prefetch` of objects that an array refers to, for the distance in rounds:

| Program | Without | 4 | 8 | 16 | 32 |
|---|---|---|---|---|---|
| objects in another order, few | 1.23 | 1.87 | 1.85 | 1.85 | 1.85 |
| objects in another order, many | 65.6 to 77.0 | 89.9 | 75.6 | 71.8 | 71.6 |

For large steps, the columns of a large grid take 29.3 ms without it, and 29.4 to 30.0 with it, if the loops are not swapped.

### Compile time

Mixed program of 50,000 lines, from source to a program that can run, in ns for each line. The fastest of 4 runs.

| | Without the optimizer | With the optimizer |
|---|---|---|
| before | 4,372 | 4,914 (12% more) |
| after | 4,372 | 5,443 (24% more) |

This is above the guideline of 15%. It is not one cause: checks, calculations and swapping take about 2.5% of the total, `loop_unroller` with its second run of pass 2 and 3 about 4%, and `round_joiner` 3.5%. A `maximum_joined_round_size` of 32 saves only 1.5%. By kind of program, calculations take 32% longer than before, structs and arrays 23%, and the others 4% or less.

## `std::collections::set`

Measured on 2027-01-02 on the Mac (ARM64, release) with `benchmark.shade`, in ns for each operation, with `u64` keys in a scattered order. The loop itself takes 1.9 of it. "Before" called the host for each number. "After" uses the `hash_fast` for numbers, which is written in Shade.

| Keys | has, found: before | after | has, not found: before | after | remove and add: before | after | add to a new set: before | after |
|---|---|---|---|---|---|---|---|---|
| 10 | 13.0 | 6.3 | 12.8 | 6.7 | 31.2 | 23.4 | 26.4 | 19.3 |
| 1,000 | 16.8 | 8.7 | 20.8 | 8.8 | 50.1 | 30.8 | 35.0 | 21.5 |
| 100,000 | 18.8 | 12.1 | 22.1 | 15.4 | 57.9 | 45.6 | 48.9 | 39.4 |
| 1,000,000 | 44.1 | 31.3 | 57.9 | 43.1 | 149.4 | 121.4 | 73.7 | 60.8 |

- Searching an array takes 6.3 ns with 10 elements, 52.7 with 100 and 460 with 1,000.
- With texts of about 15 characters, `has` takes 34 to 35 ns if the text is found and 37 to 38 if it is not, for 10 to 100,000 texts. `hash_fast` is about 8 of it. These are from before the change below.
- Measure it again with `shade lib/std/shade/benchmarks/set_benchmarks.shade`.
- It was not compared with a set in C++.

### Keys by reference

Measured on 2027-01-02 in the same way, twice for each variant, in turns. "Private" has `const ref` in the private functions of `set.shade` only, and "all" also in `add`, `remove` and `has`.

| | By value | Private | All |
|---|---|---|---|
| has, found, 10 numbers | 6.1 / 6.1 | 6.3 / 6.5 | 6.5 / 6.6 |
| has, found, 1,000 numbers | 8.6 / 8.9 | 8.7 / 8.9 | 9.1 / 9.4 |
| remove and add, 10 numbers | 23.2 / 23.5 | 23.1 / 23.5 | 29.1 / 29.6 |
| remove and add, 1,000 numbers | 31.6 / 32.1 | 31.9 / 32.5 | 33.9 / 33.6 |
| add to a new set, 1,000 numbers | 21.4 / 21.6 | 19.9 / 20.6 | 23.8 / 23.8 |
| has, found, 10 texts | 34.7 / 35.3 | 30.2 / 30.7 | 25.5 / 24.3 |
| has, found, 1,000 texts | 33.7 / 34.6 | 29.9 / 30.0 | 26.4 / 26.8 |
| has, not found, 1,000 texts | 37.3 / 38.6 | 34.9 / 35.1 | 31.6 / 31.8 |
| add to a new set, 1,000 texts | 78.5 / 80.4 | 79.3 / 81.5 | 77.1 / 77.4 |

- "Private" was chosen: texts are found faster, and numbers do not become slower than the difference between two measurements.
- "All" is the fastest for texts, but makes every operation with numbers slower.

## `std::collections::dictionary`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/dictionary_benchmarks.shade`. Median in ns for each operation, with `u64` values.

| Numbers as keys | 10 | 1,000 | 100,000 | 1,000,000 |
|---|---|---|---|---|
| only the loop | 1.9 | 1.9 | 1.9 | 1.9 |
| has, found | 6.5 | 9.1 | 12.6 | 30.1 |
| get, found | 7.9 | 11.4 | 14.2 | 33.9 |
| get, not found | 8.4 | 13.0 | 17.4 | 44.0 |
| set, replace a value | 7.9 | 10.8 | 13.8 | 33.8 |
| remove and set | 30.1 | 40.5 | 51.7 | 127.1 |
| set in a new dictionary | 24.3 | 24.6 | 41.2 | 62.1 |

| Texts as keys | 10 | 1,000 | 100,000 |
|---|---|---|---|
| get, found | 31.9 | 29.7 | 31.1 |
| get, not found | 28.5 | 33.2 | 31.7 |
| set in a new dictionary | 56.6 | 75.5 | 92.9 |

- `get` first returned a `std::result`, as in the framework, and took 30.0 with 1,000 numbers. The user chose a `ref` that is null for a missing key. A struct with a `string` takes about 11 more to return than one without, also if the text is null.
- `remove` first returned a `std::result`. Measured just before it became a `bool`, `remove and set` took 38.0, 54.2, 59.9 and 150.9. The other rows did not change, except that `has` with 1,000,000 keys varies between 30 and 40.
- Moving the hash table of `set` to `key_table.shade` did not change `has` and `add` by more than the difference between two measurements. `remove` and `add` together became about 12% slower (1,000 numbers: 29.5 / 30.6 before, 34.4 / 35.7 after). Making the methods of the table a `@macro` did not help.

## `std::collections::list`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/list_benchmarks.shade`. Median in ns for each operation. The rows with `set` and `remove` were measured once, after these returned a `bool`. For the other rows, a second run gave the same within 10%.

| `u64` | 10 | 1,000 | 100,000 | 10,000,000 |
|---|---|---|---|---|
| array, in order | 1.9 | 1.9 | 1.9 | 1.9 |
| get, in order | 1.9 | 1.9 | 1.9 | 1.9 |
| array, scattered | 1.9 | 1.9 | 1.9 | 12.3 |
| get, scattered | 2.0 | 1.9 | 2.0 | 11.8 |
| array, replace | 0.8 | 0.6 | 0.6 | 0.6 |
| set | 1.2 | 1.0 | 1.3 | 1.2 |
| fill a new array | 3.6 | 0.7 | 0.6 | 0.7 |
| add to a new list with enough room | 6.9 | 2.4 | 2.4 | 2.5 |
| add to a new list | 6.9 | 3.8 | 3.9 | 4.5 |
| remove and add | 5.7 | 4.7 | 4.7 | 4.7 |
| add all, remove all | 5.4 | 5.2 | 5.4 | 5.4 |
| add all, remove all with `optimize` | 7.3 | 9.9 | 10.2 | 11.3 |

| `string` | 10 | 1,000 | 100,000 |
|---|---|---|---|
| array, in order | 7.9 | 7.4 | 7.4 |
| get, in order | 8.2 | 7.5 | 7.5 |
| set | 5.1 | 4.7 | 4.7 |
| add to a new list with enough room | 25.3 | 12.2 | 12.0 |
| add to a new list | 25.4 | 24.5 | 29.3 |
| remove and add | 11.8 | 11.4 | 11.6 |

One `insert`, measured once. Removing the last element again is a part of it, and moves nothing:

| | 10 | 1,000 | 100,000 | 10,000,000 |
|---|---|---|---|---|
| `u64`, at the end | 5.4 ns | 5.5 ns | 5.5 ns | 5.5 ns |
| `u64`, in the middle | 11.6 ns | 711 ns | 71.8 us | 7.36 ms |
| `u64`, at the start | 19.1 ns | 1.43 us | 144 us | 14.5 ms |
| `string`, at the end | 8.9 ns | 8.9 ns | 8.9 ns | |
| `string`, in the middle | 34.2 ns | 2.33 us | 233 us | |
| `string`, at the start | 61.1 ns | 4.62 us | 469 us | |

- `insert` takes about 1.4 for each number that it moves, and 4.7 for each text.
- `get` cannot be distinguished from reading an array. About 1.9 of both is the loop and `keep`.
- `set` and `remove` first returned a `std::result`, which contains a `string`. With 1,000 numbers, `set` then took 14.6, and `remove` and `add` together 18.3. Without any result, `set` takes as long as with a `bool`.
- Growing costs 1.4 to 2.1 for each number, and 12 to 17 for each text. Giving the number of elements to the constructor avoids it.

## `std::collections::double_linked_list`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/double_linked_list_benchmarks.shade`. Median in ns for each operation, from one run while no other build or test was running.

Numbers, reading all of them: median time by number of elements:

| Benchmark | 10 | 1000 | 100000 | 1000000 |
|---|---|---|---|---|
| list, in order | 1.97 | 2.02 | 2.03 | 2.02 |
| one allocation for each node, in order | 2.01 | 2.03 | 2.14 | 2.47 |
| linked list, in order | 10.35 | 9.59 | 9.62 | 9.69 |
| linked list, backwards | 9.43 | 8.12 | 8.21 | 8.76 |
| linked list, scattered in memory | 10.42 | 9.29 | 12.37 | 105.68 |

Numbers, adding and removing: median time by number of elements:

| Benchmark | 10 | 1000 | 100000 | 1000000 |
|---|---|---|---|---|
| list, add to a new one | 5.31 | 2.70 | 2.63 | 2.49 |
| one allocation for each node, new | 65.33 | 59.11 | 60.71 | 63.51 |
| add_last to a new linked list | 23.09 | 11.38 | 11.32 | 11.87 |
| remove_first and add_last | 15.41 | 14.66 | 15.06 | 15.64 |
| insert_after and remove | 16.25 | 15.59 | 15.69 | 15.70 |

Texts: median time by number of elements:

| Benchmark | 10 | 1000 | 100000 |
|---|---|---|---|
| in order | 15.74 | 14.26 | 15.29 |
| add_last to a new linked list | 80.65 | 22.52 | 23.83 |
| insert_after and remove | 19.94 | 18.34 | 19.20 |

- Adding is about 5 times as fast as with one allocation for each node, which includes releasing them.
- The rows about reading are from before `get`, `get_next` and `get_previous` found the node once and became a `@macro`. Measured again on the same day, two rounds for each, in turns (before / after):

| Reading | 1,000 | 100,000 |
|---|---|---|
| in order | 8.6, 8.7 / 5.5, 5.5 | 8.7, 8.7 / 5.7, 5.7 |
| backwards | 7.8, 7.8 / 4.8, 4.8 | 7.9, 7.9 / 5.3, 5.2 |
| scattered in memory | 8.4, 8.4 / 5.6, 5.6 | 11.8, 11.9 / 10.2, 11.2 |

- Following the references of nodes with their own allocation takes 2.0, so reading in order is still almost 3 times slower. What is left is mostly finding the block, which is the price of elements that never move. The allocated nodes were made in order and are read without checks, which is their best case.
- Only one lookup without `@macro` takes 6.4 to 6.6 in order, and only `@macro` 6.6 to 7.1. A shared private method for the check was slower than writing it in all three.

## `std::collections::heap`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/heap_benchmarks.shade`. Median in ns for each operation, from one run while no other build or test was running.

Numbers: median time by number of elements:

| Benchmark | 10 | 1000 | 100000 | 1000000 |
|---|---|---|---|---|
| add to a new heap | 8.77 | 9.08 | 10.05 | 9.75 |
| add to a new heap, largest one first | 10.09 | 16.97 | 27.57 | 31.83 |
| new heap from an array | 12.08 | 4.83 | 5.39 | 5.54 |
| remove_first and add | 19.07 | 47.84 | 87.04 | 115.37 |
| new heap from an array, remove all | 20.54 | 41.85 | 75.26 | 108.48 |
| fill an array, quicksort | 9.19 | 19.93 | 68.93 | 81.63 |

Add all, remove all: median time by number of elements:

| Benchmark | 10 | 1000 | 100000 |
|---|---|---|---|
| number | 18.34 | 47.30 | 79.48 |
| struct of 16 bytes with its own order | 15.94 | 43.35 | 86.78 |
| text | 68.07 | 186.03 | 421.25 |

- An order of its own, as a struct with `is_before`, costs almost nothing.
- Sorting an array is faster if nothing is added in between.

## `std::collections::priority_queue`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/priority_queue_benchmarks.shade`. Median in ns for each operation, from one run while no other build or test was running.

Numbers: median time by number of values:

| Benchmark | 10 | 1000 | 100000 | 1000000 |
|---|---|---|---|---|
| add to a new queue | 10.80 | 12.03 | 12.94 | 12.95 |
| remove_first and add | 21.86 | 77.00 | 134.77 | 215.69 |
| add all, remove all | 22.57 | 68.07 | 133.54 | 182.30 |
| add all, remove all, 3 priorities | 21.48 | 61.76 | 109.87 | 138.60 |
| heap, add all, remove all | 15.32 | 40.17 | 75.16 | 104.58 |

Texts: median time by number of values:

| Benchmark | 10 | 1000 | 100000 |
|---|---|---|---|
| add all, remove all | 119.50 | 250.76 | 399.00 |

- From 1,000 values, it takes about 1.7 times as long as a heap with only numbers. An element has 24 bytes instead of 8.

## `std::collections::red_black_tree`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/red_black_tree_benchmarks.shade`. Median in ns for each operation, from one run while no other build or test was running.

Numbers as keys: median time by number of keys:

| Benchmark | 10 | 1000 | 100000 | 500000 |
|---|---|---|---|---|
| dictionary, get, found | 6.36 | 8.53 | 12.76 | 23.04 |
| get, found | 8.71 | 58.31 | 79.50 | 84.52 |
| get, not found | 11.98 | 59.20 | 80.35 | 87.17 |
| set, replace a value | 7.90 | 56.36 | 87.36 | 97.70 |
| remove and set | 50.76 | 167.63 | 205.94 | 215.49 |
| dictionary, set in a new one | 22.64 | 23.48 | 48.56 | 63.42 |
| set in a new tree | 21.60 | 71.31 | 106.70 | 114.35 |
| set in a new tree, keys in order | 30.10 | 107.88 | 211.74 | 268.34 |

Numbers in order: median time by number of keys:

| Benchmark | 10 | 1000 | 100000 | 500000 |
|---|---|---|---|---|
| keys, for each key | 10.06 | 10.77 | 16.40 | 112.84 |
| get_key_after, every key in order | 10.53 | 53.46 | 93.69 | 196.00 |
| get_key_after, scattered | 10.75 | 55.40 | 81.18 | 86.94 |
| get_smallest_key | 4.88 | 17.05 | 35.31 | 41.72 |

Texts as keys: median time by number of keys:

| Benchmark | 10 | 1000 | 100000 |
|---|---|---|---|
| get, found | 37.57 | 161.92 | 355.10 |
| set in a new tree | 60.12 | 210.13 | 410.25 |

- From 1,000 keys, `get` takes 4 to 7 times as long as that of a dictionary. Use the tree only if the order matters.
- `keys` is the fastest way to visit all keys in order.

## `std::collections::ringbuffer`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/ringbuffer_benchmarks.shade`. Median in ns for each operation, from one run.

Numbers, reading and replacing: median time by size of the buffer:

| Benchmark | 10 | 1000 | 100000 | 10000000 |
|---|---|---|---|---|
| array with %, in order | 2.01 | 1.93 | 2.06 | 2.03 |
| get, in order | 2.14 | 1.94 | 2.01 | 2.00 |
| get, scattered | 2.24 | 2.04 | 2.19 | 15.05 |
| set, in order | 2.13 | 1.94 | 1.97 | 1.98 |

Numbers, adding and removing: median time by size of the buffer:

| Benchmark | 10 | 1000 | 100000 | 10000000 |
|---|---|---|---|---|
| array with %, replace the oldest | 4.89 | 4.90 | 4.92 | 4.98 |
| add to a full buffer | 2.24 | 2.00 | 2.07 | 2.07 |
| add to a new buffer until it is full | 6.28 | 2.02 | 1.89 | 2.00 |
| add, first and last | 4.51 | 4.20 | 4.23 | 4.15 |
| remove all with remove_last, add all | 5.38 | 4.84 | 4.86 | 4.97 |
| remove the oldest and add | 5.86 | 5.09 | 5.15 | 5.11 |
| remove in the middle and add | 12.29 | 482 | 46,610 | 4,540,000 |

Texts: median time by size of the buffer:

| Benchmark | 10 | 1000 | 100000 |
|---|---|---|---|
| get, in order | 9.49 | 8.25 | 8.45 |
| add to a full buffer | 7.56 | 5.88 | 5.96 |
| remove all with remove_last, add all | 10.39 | 8.46 | 8.89 |

- The buffer goes back to the start of its array with a comparison, and not with `%`. Measured twice for each, in turns, with 1,000 elements, before `add` became a `@macro` (`%` / comparison):

| | `%` | comparison |
|---|---|---|
| add a number to a full buffer | 4.91, 4.95 | 3.30, 3.31 |
| add, first and last | 6.55, 6.52 | 5.42, 5.42 |
| add a number to a new buffer | 2.53, 2.54 | 2.83, 2.84 |
| add a text to a full buffer | 6.33, 6.32 | 6.90, 6.90 |
| get a number, in order | 1.96, 1.96 | 1.96, 1.95 |

- The comparison was chosen because a buffer is mostly full. It is slightly slower for texts.
- `remove` moves the elements on the shorter side, so the middle is the slowest place, and the oldest and newest element move nothing.
- Improved on the same day. Measured twice for each, with 1,000 elements (before / after):

| | before | after |
|---|---|---|
| `add` is a `@macro`: number, full buffer | 3.40, 3.44 | 2.07, 2.09 |
| `add` is a `@macro`: struct of 16 bytes, full buffer | 3.23, 3.30 | 1.97, 1.97 |
| `add` is a `@macro`: text, full buffer | 6.77, 6.91 | 5.65, 5.70 |
| `remove` goes from place to place, just below the middle, and add | 867, 875 | 602, 605 |
| `remove` goes from place to place, in the middle, and add | 782, 895 | 462, 468 |

- Tried and not used: `lengthof(data)` instead of `total_size` gives nothing. Room for a power of two with a mask makes `get` 1.2 instead of 1.4, but `add` to a full buffer 2.4 instead of 2.1, and can take twice the memory. Separate loops before and after the end of the array make `remove` in the middle about 20% faster, but need four loops.

## `std::sorting`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/sorting_benchmarks.shade`. Median in ns for each element, with making the copy that is sorted. The rows that were measured twice differed by at most 11%.

| `i64` | 10 | 1,000 | 100,000 | 1,000,000 |
|---|---|---|---|---|
| only copying | 1.3 | 1.1 | 1.1 | 1.1 |
| `quicksort`, random | 6.8 | 20.7 | 70.5 | 84.6 |
| `quicksort` with a function, random | 13.1 | 47.4 | 98.8 | 116.9 |
| `mergesort`, random | 9.0 | 35.8 | 87.6 | 108.0 |
| `mergesort` with a function, random | 15.4 | 58.1 | 113.5 | 139.9 |
| heap, random | 11.4 | 38.5 | 79.6 | 122.3 |
| `quicksort`, sorted already | 3.2 | 9.1 | 15.7 | 18.5 |
| `mergesort`, sorted already | 5.9 | 3.0 | 3.0 | 3.1 |
| `quicksort`, backwards | 8.7 | 9.1 | 15.3 | 18.0 |
| `quicksort`, 9 different numbers | 7.0 | 13.2 | 30.6 | 35.7 |
| `is_sorted`, without a copy | 1.4 | 1.2 | 1.2 | 1.2 |
| `is_sorted` with a function, without a copy | 2.6 | 2.4 | 2.6 | 2.5 |

| With a function | 10 | 1,000 | 100,000 |
|---|---|---|---|
| struct of 16 bytes: only copying | 3.7 | 3.4 | 3.3 |
| struct of 16 bytes: `quicksort`, lambda | 50.9 | 132.4 | 208.3 |
| struct of 16 bytes: `quicksort`, named function | 50.3 | 131.6 | 207.9 |
| struct of 16 bytes: `mergesort`, lambda | 53.0 | 186.9 | 320.1 |
| struct of 64 bytes: only copying | 3.0 | 2.7 | 3.1 |
| struct of 64 bytes: `quicksort`, lambda | 29.4 | 87.1 | 145.9 |
| struct of 64 bytes: `mergesort`, lambda | 32.5 | 115.7 | 203.5 |

| `string` | 10 | 1,000 | 100,000 |
|---|---|---|---|
| only copying | 5.2 | 4.3 | 4.5 |
| `quicksort`, random | 53.7 | 147.0 | 280.5 |
| `mergesort`, random | 61.1 | 180.4 | 361.2 |
| `quicksort` by length, lambda | 24.6 | 61.9 | 116.3 |

The time for one complete sort of random elements, with making the copy, measured once:

| | 10 | 100 | 1,000 | 10,000 | 100,000 |
|---|---|---|---|---|---|
| `i64`: `quicksort` | 65 ns | 1.20 us | 19.6 us | 555 us | 6.98 ms |
| `i64`: `quicksort`, lambda | 131 ns | 2.79 us | 46.6 us | 769 us | 9.60 ms |
| `i64`: `mergesort` | 91 ns | 1.43 us | 33.6 us | 669 us | 8.68 ms |
| `i64`: `mergesort`, lambda | 149 ns | 2.77 us | 58.7 us | 904 us | 11.3 ms |
| struct of 16 bytes: `quicksort`, lambda | 480 ns | 8.94 us | 125 us | 1.59 ms | 19.8 ms |
| struct of 16 bytes: `mergesort`, lambda | 511 ns | 11.3 us | 185 us | 2.44 ms | 30.2 ms |
| struct of 64 bytes: `quicksort`, lambda | 273 ns | 5.54 us | 82.1 us | 1.12 ms | 13.8 ms |
| struct of 64 bytes: `mergesort`, lambda | 306 ns | 6.39 us | 110 us | 1.50 ms | 19.5 ms |
| `string`: `quicksort` | 513 ns | 8.29 us | 138 us | 1.97 ms | 26.2 ms |
| `string`: `mergesort` | 582 ns | 10.5 us | 171 us | 2.46 ms | 33.2 ms |

- Each run sorts the same elements, so up to about 1,000 of them the processor probably learns the branches. Those times look better than for new elements: `quicksort` of 10,000 numbers takes 28 times as long as of 1,000, and the number of comparisons only explains about 13 times.
- "Heap" is what `quicksort` changes to if it cannot divide the elements well.
- A struct of 16 bytes takes about 1.5 times as long as one of 64 bytes, and nearly three times as long as an `i64` with a function. The cause is in how it is moved, see [Moving small structs](#moving-small-structs).

## Moving small structs

Measured on 2027-01-02 on the Mac (ARM64, release), 1,000 elements, in ns for each element. These are the times from before the improvements, which are built since the same day, see [the result](#result-of-moving-small-structs).

There are two causes, which add up:

1. `a[i] <- b[j]` goes through a temporary place, so it is two copies and a clear. `move_assignment_emitter` only leaves that place out for a type that contains a `T[n]`, through `moved_array_replacer`. The struct of 64 bytes in the benchmark has an `i64[7]`, and the one of 16 bytes has no array. So that difference is not about the size.
2. Every copy and clear is a call to `memmove` or `memset`, also for 16 bytes.

| | 16 bytes | 32 bytes | 64 bytes |
|---|---|---|---|
| `a[i] <- b[i]`, only fields | 7.9 | 9.7 | 5.7 |
| `a[i] <- b[i]`, one `i64[n]` | 5.9 | 7.0 | 4.0 |
| `quicksort` with a lambda, only fields | 125 | 141 | 101 |
| `quicksort` with a lambda, one `i64[n]` | 100 | 110 | 84 |
| one copy, `memmove` | 3.3 | 3.9 | 2.6 |
| one copy, loads and stores of 16 bytes | 0.9 | 1.5 | 2.9 |

With 128 bytes, `memmove` takes 3.4, and loads and stores 6.0. Loading 16 bytes directly after they were written as two `i64` or four `f32` causes no extra delay: 1.7 and 2.2, with the writing.

An estimate of both improvements together, with a copy of `sorting.shade` that moves the two fields of a struct of 16 bytes by hand:

| | 1,000 | 100,000 |
|---|---|---|
| `quicksort` with a lambda | 126 → 49 | 200 → 99 |
| `mergesort` with a lambda | 177 → 64 | 302 → 120 |

`std::collections::list` has the same two causes. Measured twice with 1,000 elements. "By hand" is a copy of `list.shade` that moves and copies the two fields itself:

| | `u64` | 16 bytes | 16 bytes, one `i64[2]` | 32 bytes | 64 bytes | 16 bytes by hand |
|---|---|---|---|---|---|---|
| add to a new list, which grows | 4.0 | 13.5 | 11.3 | 16.4 | 12.1 | 5.5 |
| `set` | 1.2 | 3.6 | 3.6 | 4.2 | 2.9 | 1.4 |
| `insert` at the start, for each element that moves | 2.0 | 8.0 | 5.9 | 9.8 | 5.5 | 2.5 |
| `remove` and `add` | 4.8 | 14.3 | 12.2 | 16.5 | 11.0 | 6.4 |

### Result of moving small structs

Measured on 2027-01-02 in the same way. "Copying" is after [copying and clearing memory](../docs/compiler/code-generation/backend.md#copying-and-clearing-memory) without a call, and "moving" also has [moving directly](../docs/compiler/code-generation/objects-and-ownership.md#moving-directly). All structs only have fields:

| 1,000 elements | 16 bytes: before | copying | moving | 64 bytes: before | copying | moving |
|---|---|---|---|---|---|---|
| `a[i] = b[i]` | 3.3 | 0.9 | 0.9 | 2.6 | 2.6 | 2.6 |
| `a[i] <- b[i]` | 7.9 | 1.2 | 1.2 | 5.7 | 5.6 | 3.9 |
| `quicksort` with a lambda | 125 | 50 | 50 | 101 | 101 | 85 |
| `list`: add to a new list | 13.5 | 4.3 | 4.2 | 12.1 | 12.3 | 11.0 |
| `list`: `set` | 3.6 | 1.2 | 1.2 | 2.9 | 2.8 | 2.8 |
| `list`: `insert` at the start | 8.0 | 1.5 | 1.2 | 5.5 | 5.4 | 3.9 |
| `list`: `remove` and `add` | 14.3 | 4.8 | 5.1 | 11.0 | 11.1 | 9.5 |

- With 100,000 elements of 16 bytes, `quicksort` went from 200 to 98, and `mergesort` from 302 to 120. That is as fast as for an `i64` with a function.
- With 32 bytes, `quicksort` went from 141 to 53, and `insert` from 9.8 to 1.5.
- A struct with only fields now takes as long as one of the same size with a `T[n]`.
- The times in [`std::sorting`](#stdsorting) for structs are from before this.

### Why a function makes sorting slower

Measured twice on 2027-01-02 (ARM64, release) with a copy of `sorting.shade`. `quicksort`, random, in ns for each element:

| | 1,000 | 100,000 |
|---|---|---|
| `i64`, without a function | 17 | 72 |
| `i64`, a direct `call` that the optimizer can't replace | 52 | 101 |
| `i64`, named function | 50 | 98 |
| `i64`, lambda | 51 | 98 |
| struct of 16 bytes, lambda | 51 | 97 |
| struct of 16 bytes, own struct with an `is_before` that is a `@macro` | 21 | 69 |

- The cause is that there is a call for each comparison. It makes no difference that the call goes through a function value: a direct call takes as long.
- With 1,000 elements there are 11.5 comparisons for each element, and with 100,000 there are 18.9.
- The optimizer can't replace the call, because `quicksort_part` is the same function for every lambda. It reads the address of the lambda from the memory of `with_function`.

**The times for 1,000 elements are misleading.** Each round sorts the same numbers, and the processor learns the branches, mostly without a function. With 500 different arrays, `quicksort` of 1,000 `i64` takes 43 without a function and 59 with a lambda: 1.4 times, and not 2.5 times.

### What could make calls cheaper

Measured twice on 2027-01-02 (ARM64, release) with a changed copy of the project, outside the repository. Nothing of this is built. In ns for each element:

| | now | leaf functions | and registers |
|---|---|---|---|
| `quicksort`, lambda, 1,000 (different arrays) | 58 | 56 | 55 |
| `quicksort`, lambda, 100,000 | 99 | 96 | 95 |
| `mergesort`, lambda, 1,000 (the same array) | 59 | 58 | 54 |
| loop that calls a lambda | 1.53 | 1.24 | 1.20 |
| `quicksort` without a function, 1,000 (different arrays) | 42 | 42 | 44 |
| `quicksort` without a function, 100,000 | 73 | 74 | 76 |
| `fibonacci(20)`, for each call | 1.72 | 1.75 | 1.74 |

- **Leaf functions**: a function without calls and without slots gets no check of the stack. Also no frame for a function that only calls `leave`, which gives nothing measurable.
- **Registers**: `asmjit` does not choose the registers that survive a call. `build_liveness` only records the registers that a call destroys for the values that the call uses itself, `bin_pack` then prefers these registers, and a parameter keeps the register in which it arrives. Changing this needs a change in `vendor/asmjit`, and makes code without calls 3 to 5% slower.
- Counting a use in a loop as more important for the choice of registers gives nothing measurable.

## Small structs in registers

Built on 2027-01-02, as [designed](../docs/compiler/optimizer.md#copies-of-structs). The [results](../docs/compiler/optimizer.md#measuring-copies-of-structs) are in the design. Measured on ARM64, release. "Without" is a copy of the project outside the repository, with the divider switched off.

- More results of `matrix4f`, in ns: `transpose` 3.6 to 1.4, `inverse` 10.2 to 8.1, translation 3.6 to 1.8, scaling 3.4 to 1.6, orthographic 4.3 to 2.5.
- Worse: a struct with many fields of one byte of which few are used. The design accepts that.
- A struct that is only copied stays as it is, because 64 bytes in parts of 8 were slower in the experiment (`insert` in a list: 3.9 to 4.5).
- The repeated program `lambdas` is about 9% slower with the optimizer than without. That was already so before this change, and the cause is not known.

## Vectors, matrices and quaternions

Measured twice on 2027-01-02 on the Mac (ARM64, release), with the four files in `lib/std/shade/benchmarks`. Median in ns for each operation over 256 values, with reading and storing.

| | `vec2f` | `vec4f` |
|---|---|---|
| only copying | 2.4 / 2.4 | 0.9 / 1.0 |
| add(a, b) | 2.8 / 2.7 | 1.2 / 1.2 |
| mul(a, b) | 2.7 / 2.7 | 1.2 / 1.2 |
| div(a, b) | 2.7 / 2.8 | 1.3 / 1.2 |
| mul(v, factor) | 2.7 / 2.7 | 1.3 / 1.3 |
| dot(a, b) | 1.4 / 1.4 | 1.2 / 1.2 |
| cross(a, b) | 1.4 / 1.4 | 2.1 / 2.1 |
| lerp(a, b, t) | 3.3 / 3.3 | 1.8 / 1.8 |
| v.length_squared() | 1.0 / 1.0 | 1.0 / 1.0 |
| v.length() | 2.8 / 2.8 | 1.1 / 1.1 |
| distance(a, b) | 3.3 / 3.4 | 1.4 / 1.4 |
| v.normalize() | 4.8 / 4.8 | 1.3 / 1.3 |
| v.with_length(length) | 5.1 / 5.2 | 1.7 / 1.7 |
| v.limit_length(largest) | 8.0 / 8.2 | 2.0 / 1.9 |
| v.angle() | 5.5 / 5.6 |  |
| angle_between(a, b) | 11.4 / 11.3 | 12.7 / 12.7 |
| v.rotate(angle) | 10.9 / 11.0 |  |
| vec2f_from_angle(angle) | 10.0 / 10.1 |  |
| v.move_towards(target, distance) | 11.8 / 11.8 | 2.3 / 2.3 |
| v.project(onto) | 6.0 / 6.1 | 1.8 / 1.8 |
| v.reject(onto) | 6.3 / 6.4 | 1.9 / 1.9 |
| v.reflect(normal) | 3.0 / 3.2 | 1.5 / 1.5 |
| min(a, b) | 2.8 / 2.8 | 1.3 / 1.3 |
| clamp(v, lower, upper) | 2.7 / 2.8 | 1.4 / 1.4 |
| abs(v) | 2.7 / 2.8 | 1.0 / 1.0 |
| floor(v) | 5.4 / 5.4 | 0.9 / 1.0 |
| round(v) | 5.5 / 5.5 | 1.7 / 1.7 |
| v.equals(other) | 1.5 / 1.5 | 1.3 / 1.3 |
| v.is_near(other, distance) | 3.9 / 4.0 | 1.9 / 1.9 |

| `matrix4f` | |
|---|---|
| only copying a matrix | 2.6 / 2.6 |
| mul(a, b) | 6.0 / 5.9 |
| m.transpose() | 4.0 / 3.6 |
| m.determinant() | 4.1 / 4.1 |
| m.inverse() | 10.4 / 10.0 |
| m.equals(other) | 1.9 / 1.9 |
| only copying a vector | 0.9 / 1.0 |
| mul(m, v) | 1.7 / 1.7 |
| m.transform_point(point) | 1.6 / 1.6 |
| m.transform_direction(direction) | 1.5 / 1.6 |
| matrix4f_translation(x, y, z) | 3.6 / 3.7 |
| matrix4f_scaling(x, y, z) | 3.3 / 3.4 |
| matrix4f_rotation_x(angle) | 11.6 / 11.6 |
| matrix4f_rotation(axis, angle) | 14.4 / 14.4 |
| matrix4f_look_at(eye, target, up) | 19.8 / 19.9 |
| matrix4f_perspective(...) | 8.4 / 8.6 |
| matrix4f_orthographic(...) | 4.2 / 4.2 |

| `quaternion4f` | |
|---|---|
| only copying | 0.9 / 1.0 |
| mul(a, b) | 3.0 / 3.0 |
| q.rotate(v) | 3.6 / 3.5 |
| q.normalize() | 1.4 / 1.4 |
| q.conjugate() | 1.0 / 1.0 |
| q.inverse() | 1.5 / 1.4 |
| dot(a, b) | 1.2 / 1.2 |
| q.equals(other) | 1.3 / 1.3 |
| lerp(a, b, t) | 2.8 / 2.8 |
| slerp(a, b, t) | 29.7 / 29.4 |
| angle_between(a, b) | 7.1 / 7.0 |
| quaternion4f_rotation_x(angle) | 8.2 / 8.0 |
| quaternion4f_rotation(axis, angle) | 9.7 / 9.6 |
| quaternion4f_between(from, to) | 5.6 / 5.5 |
| quaternion4f_from_matrix(m) | 3.6 / 3.5 |
| q.to_matrix() | 6.1 / 6.1 |
| q.axis() | 1.7 / 1.7 |
| q.angle() | 7.4 / 7.2 |

- The times of `vec2f` are from after its parameters became `const ref`. Before, `add` took 5.9, `dot` 4.1, `distance` 8.6, `v.move_towards` 23.4 and `v.reflect` 15.0.
- What is left of the difference with `vec4f` is mostly `copy_memory`. The backend makes a call to `memmove` of it, also for 8 bytes, and a `vec2f` that is a result is first made on the stack and then copied. An `add` into an array without that copy takes 2.1, against 2.7 in the library.
- SIMD for the calculation itself does not help a `vec2f` of 8 bytes: putting the numbers in a `simd128` and taking them out again takes 2.4. A `vec2f` of 16 bytes that is an alias of `simd128<f32>` takes 1.8, but is twice as large, and no longer has the layout of two `f32`.
- For `vec4f` and `quaternion4f`, the slowest ones are those that call the host for a sine, cosine or arc tangent, such as `slerp` and `angle_between`. `matrix4f_look_at` (19.9) has no such call.

## `std::random`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/random_benchmarks.shade`. Median in ns for each number. The loop itself takes 1.9 of it.

| | `fast` | `secure` |
|---|---|---|
| `rnd()` | 2.3 | 72.7 |
| `rnd(seed)` | 2.4 | 85.2 |
| `rnd(from, to)`, 1 to 6 | 5.0 | 75.2 |
| `rnd(from, to, seed)`, 1 to 6 | 4.6 | 88.6 |
| `rnd(from, to)`, 0 to 2^63, where half of the numbers cannot be used | 21.6 | 158.2 |
| `rnd(from, to)`, `f32` | 2.6 | 74.1 |

## `std::crypto`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/crypto_benchmarks.shade`. Median for one call with a key, by number of bytes.

| | 16 | 1024 | 65,536 | 1,048,576 |
|---|---|---|---|---|
| `encrypt` | 1.64 us | 2.77 us | 82.5 us | 1.33 ms |
| `decrypt` | 1.45 us | 2.26 us | 54.5 us | 0.83 ms |
| `sign` | 0.31 us | 0.71 us | 25.1 us | 0.40 ms |

`create_key` takes 248 ns. `hash_password` takes 88 ms, which is on purpose: it is the time of 600,000 rounds of PBKDF2. `encrypt` and `decrypt` with a password take as long, plus the time in the table.

## `std::hashing`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/hashing_benchmarks.shade`. Median for one call, by number of bytes. A second run gave the same within 6%.

| | 16 | 64 | 1024 | 65,536 | 1,048,576 |
|---|---|---|---|---|---|
| `hash_fast`, bytes | 6.3 ns | 7.3 ns | 60 ns | 3.5 us | 56 us |
| `hash_fast`, text | 10.9 ns | 11.7 ns | 74 ns | 3.6 us | 56 us |
| `hash_sha256` | 66 ns | 82 ns | 441 ns | 25 us | 405 us |
| `hash_sha512` | 140 ns | 116 ns | 789 ns | 43 us | 692 us |
| `hash_sha1` | 236 ns | 284 ns | 652 ns | 25 us | 400 us |
| `hash_md5` | 270 ns | 409 ns | 1.8 us | 94 us | 1.55 ms |
| `to_hex` | 137 ns | 330 ns | 4.5 us | 277 us | 4.5 ms |

- `hash_fast` for a number: the loop alone takes 1.9 ns, and with a `u64` or `i32` it takes the same. An `f64` takes 4.7 and an `f32` 4.4.
- The weak functions are not faster than `hash_sha256`, so speed is no reason to use them.
- `to_hex` takes about 4.3 ns for each byte, more than any of the hashes for large data. It adds one character at a time to a `std::string`. It is meant for a hash of 16 to 64 bytes.

## `std::math`

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/math_benchmarks.shade`. Median in ns for each call. The loop and the call of a lambda take 4.6 of it.

| | `f32` | `f64` |
|---|---|---|
| `sqrt`, `floor`, `ceil`, `trunc`, `round` | 4.5 to 4.7 | 4.5 to 4.7 |
| `hypot` | 4.8 | 5.4 |
| `exp`, `exp2` | 5.1 | 6.0 to 6.1 |
| `log`, `log2`, `log10` | 5.7 to 5.8 | 6.4 to 6.5 |
| `sin`, `cos`, `tan` | 5.7 to 6.3 | 7.6 to 8.7 |
| `asin`, `acos`, `atan` | 5.3 to 6.0 | 7.5 to 8.2 |
| the hyperbolic functions | 6.1 to 6.4 | 7.7 to 10.5 |
| `atan2` | 5.8 | 11.0 |
| `cbrt` | 8.0 | 6.4 |
| `pow_real` | 8.7 | 13.2 to 13.7 |

- `min`, `max`, `clamp`, `abs`, `pow2` and the two for degrees take as long as the loop alone (1.9 to 2.1).
- `pow` to the power 10 takes 3.9, of which 1.9 is the loop. `pow_real` takes 4.1 more than its loop and call, so `pow` is about twice as fast, as its comment says.
- The calls do not wait for each other, so the processor calculates several at the same time. In a calculation where each step needs the one before it, they take longer.

## SIMD compared to one number at a time

Measured on 2027-01-02 on the Mac (ARM64, release) with `shade lib/std/shade/benchmarks/simd_benchmarks.shade`. Median in ns for a loop over 1024 numbers, which all fit in the fastest cache. Loading and storing are a part of it: see `copy`.

| `f32` | one at a time | `simd128` | `simd256` | `simd256` is faster by |
|---|---|---|---|---|
| copy | 894 | 299 | 151 | 5.9 |
| `a + b` | 1190 | 379 | 193 | 6.2 |
| `a * 0.5 + b` | 1210 | 382 | 214 | 5.7 |
| `a / b` | 1190 | 380 | 231 | 5.2 |
| polynomial of degree 4 | 1620 | 509 | 323 | 5.0 |
| `a < b ? b - a : a` | 1710 | 400 | 221 | 7.7 |
| sum | 1480 | 242 | 122 | 12 |
| contains | 1250 | 314 | 168 | 7.4 |
| `sqrt` | 2740 | 310 | 158 | 17 |
| `floor` | 2980 | 349 | 163 | 18 |

- `f64` has half as many numbers in a value: `a + b` takes 1290, 770 and 387. `i32` is the same as `f32`, except that the sum of single numbers takes 627. `u8` has 16 and 32 in a value: `a + b` takes 1190, 101 and 50, so 24 times as fast.
- ARM64 has registers of 128 bits, so a `simd256` is two of them. It is still about twice as fast as `simd128` in most rows, because the loop and the checks of the bounds are then done half as often.
- The sum of single `f32` is slow because each addition waits for the one before it.
- `sqrt` and `floor` of a single number are calls of the host. With SIMD they are instructions.
- `a * 0.5 + b` with arrays of SIMD values: a loop takes 305 (`simd128`) and 179 (`simd256`), and one statement for the complete array 237 and 132. One statement checks the lengths once, and not each index.
