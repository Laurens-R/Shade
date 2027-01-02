# Benchmarks

The `benchmark` project measures how fast every step is, from source text to a program that can run, with [nanobench](https://nanobench.ankerl.com) from the `vendor` folder. It only shows numbers and never fails, because timings differ for each computer.

## Running

Only use a release build. The names of domains are optional, and select what is measured:

```bash
cmake-build-release/benchmark
cmake-build-release/benchmark parser analysis
```

## Files

There is one `.cpp` and `.hpp` for each domain. `main.cpp` contains the list of domains.

| File in `benchmark` | Measures |
|---|---|
| `lexer_benchmarks` | converting source text into tokens, and [loading](source-loading.md) a program of one file and of many files |
| `parser_benchmarks` | each pass of the parser |
| `ast_benchmarks` | copying AST nodes |
| `meta_benchmarks` | finding definitions by their path |
| `analysis_benchmarks` | the code analysis, each check, the flow tracker and nested loops. See [Performance](code-analysis.md#performance). |
| `emit_benchmarks` | making the [bytecode](code-generation/translation.md), for each [kind of program](#kinds-of-programs) |
| `optimize_benchmarks` | the [optimizer](optimizer.md), for each kind of program |
| `bytecode_benchmarks` | the [verifier](code-generation/bytecode.md) of the bytecode, for each kind of program |
| `backend_benchmarks` | making [machine code](code-generation/backend.md) out of the bytecode, for each kind of program, for functions of other sizes, and for nested loops. With and without the optimizer. |
| `runtime_benchmarks` | [loading](../runtime/loading-and-running.md) a program: the checks, and the checks with the machine code. And running the [large program](#the-large-program) and the [repeated programs](#repeated-programs), with and without the optimizer. |
| `compiler_benchmarks` | the steps together: up to the code analysis, up to the bytecode, and up to a program that can run. For the complete source, for one of a tenth of its size, and for each kind of program. The last one with and without the optimizer. |
| `source_generator` | nothing: it writes the source code for the others |
| `program_kinds` | nothing: it contains the text of each kind of program |
| `repeated_programs` | nothing: it contains the text of each [repeated program](#repeated-programs) |
| `large_definitions` | nothing: it contains the text of each [large definition](#large-definitions) |
| `parsed_program` | nothing: it is a source that has been through the parser, for the others |
| `emitted_program` | nothing: it is a source of which the bytecode has been made, for the others |

## The source

The source is generated, so that it can have any size. It consists of modules with the same content but other names. Each of them has structs, methods, an enum, generic code, loops, lambdas, owned objects, arrays, and calls to the module before it. The complete source has about 50,000 lines.

At the end, the source calls one function of each module. Otherwise, a release build would [remove](optimizer.md#7-functions-without-a-use) nearly everything, and the measurement would be of an empty program.

### Kinds of programs

One average hides which kind of code is slow. The steps after the code analysis are therefore also measured with programs of about 10,000 lines that each consist of one kind of code:

| Kind | Consists of |
|---|---|
| mixed | the same modules as the complete source |
| small functions | functions of a few lines that call each other |
| large functions | functions of about 500 lines with many variables |
| calculations | nested loops with integers and floating-point numbers, and conversions between these |
| structs and arrays | values that are copied, fields, elements, `ref` and `foreach` |
| strings | joining, comparing, `substring`, characters, and numbers that become text |
| owned objects | `new`, destructors, moves, owned arrays, and structs that own others |
| lambdas | lambdas with and without an owner, captured variables, and function values |
| generic code | many instances of the same structs and functions |

### Large definitions

The time for each line must not depend on the size of the program. `parser_benchmarks` therefore measures the second pass for programs with one kind of definition, each with 1,000 and with 16,000 lines:

| Program | Consists of |
|---|---|
| functions | one module in which every function calls the one before it |
| variables | one module in which every variable uses the one before it |
| local variables | the same in one function |
| fields, methods, enum | one struct or enum with only these |
| overloads | functions with the same name in one module |
| structs | structs that each contain the one before it |

The guideline is that a line of the larger program takes at most 1.5 times as long as one of the smaller, see [Guidelines](#guidelines). These programs only have to pass the parser, because some of them are too large for the [limits of the generated code](code-generation/limits.md).

### The large program

`runtime_benchmarks` measures how long `tests/programs/large_program.shade` runs, from the first statement until its variables are released. Compiling and loading it is not part of the time. Use it to compare the generated code before and after a change to the emitter, the backend or the optimizer.

A different version of the script is a different program, so only compare results of the same version. `large_program_tests` checks that its results are correct.

### Repeated programs

Most code of the large program runs once, so a large part of its time is not the generated code. `repeated_programs` therefore contains small programs that spend their time in a loop, each with one kind of code, such as calculations, small functions, sorting, strings and lambdas. They show how fast the generated code is.

Four of them do the same [calculation](../language/types/simd.md) with an array of 1024 numbers: one number at a time, with `simd128`, with `simd256`, and as a calculation with arrays. They show how much faster SIMD makes a loop.

Three others do that calculation with an array of 256 points of four numbers: with four separate fields, with an [alias](../language/types/aliases.md) of `simd128<f32>`, and with a method of that alias. The method must take about as long as the operators, because its `this` is only a reference until its code replaces the call.

Two programs write fields that a constructor then assigns again: an array of colors that gets new values, and objects with many fields that are made with `new`. They show what [overwritten stores](optimizer.md#stores-that-are-overwritten) cost.

Three programs copy small structs: a sum of points that are passed by value, an array of structs that are read, changed and written back, and one with 16 fields of one byte. They show what [copies of structs](optimizer.md#copies-of-structs) cost.

Several programs consist of loops: over arrays, with calculations that are the same in each round, over the columns of a `T[n][m]`, and over objects in another order than in memory. They show what the changes to [loops](optimizer.md#measuring-loops) give.

Each program gets a preserved function that returns its result. Without it, nothing would read the result, and the optimizer would remove the calculation.

### Requirements

The generated sources must not have errors, because the code analysis skips code with errors. It must also be possible to load and run them. Tests in `tests/benchmark` check this for each kind of program. For the repeated programs, they also check that the result is the same with and without the optimizer, and the same for the programs that do the same calculation.

## Rules

- A domain measures its own subsystem only. What has to be done before it, such as parsing, is not part of the time.
- The unit is a line of source code or a token where possible, so that sources with other sizes can be compared. After the emitter, it is an instruction of the bytecode, because a line of one kind of program needs many more instructions than one of another kind.
- A benchmark only uses what the project itself uses. The project does not get functions that only exist to be measured.

## Guidelines

The documents give numbers for how long something should take, such as the [code analysis](code-analysis.md#performance) and the [optimizer](optimizer.md#measuring). These are guidelines and no strict limits: they show when something gets out of hand.

- Run the `analysis` and `compiler` benchmarks when a change to `compiler/frontend/analysis` is complete, and compare the results with the guidelines. The benchmark does not do this itself.
- Do the same for a change to `compiler/frontend/optimize`, with the `compiler` and `runtime` benchmarks.
- A result around a guideline, or a little above it, needs no change. Mention it to the user in one sentence.
- If a result is far above a guideline, or gets worse with each change, look for the cause and advise the user. The user decides whether to optimize.
- A clear design is more important than a few percent. Do not add an exception to the design for that.
