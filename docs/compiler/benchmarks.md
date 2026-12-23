# Benchmarks

The `benchmark` project measures how fast the compiler is, with [nanobench](https://nanobench.ankerl.com) from the `vendor` folder. It only shows numbers and never fails, because timings differ for each computer.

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
| `lexer_benchmarks` | converting source text into tokens |
| `parser_benchmarks` | each pass of the parser |
| `ast_benchmarks` | copying AST nodes |
| `meta_benchmarks` | finding definitions by their path |
| `analysis_benchmarks` | the code analysis, each check, the flow tracker and nested loops. See [Performance](code-analysis.md#performance). |
| `compiler_benchmarks` | the lexer, the parser and the code analysis together, for the complete source and for one of a tenth of its size. Making the bytecode is added when the emitter supports everything in the source. |
| `source_generator` | nothing: it writes the source code for the others |
| `parsed_program` | nothing: it is a source that has been through the parser, for the others |

## The source

The source is generated, so that it can have any size. It consists of modules with the same content but other names. Each of them has structs, methods, an enum, generic code, loops, lambdas, owned objects, arrays, and calls to the module before it. The complete source has about 50,000 lines.

The source must not have errors, because the code analysis skips code with errors. A test in `tests/benchmark` checks this.

## Rules

- A domain measures its own subsystem only. What has to be done before it, such as parsing, is not part of the time.
- The unit is a line of source code or a token where possible, so that sources with other sizes can be compared.

## When a limit is exceeded

- Run the `analysis` and `compiler` benchmarks when a change to `compiler/analysis` is complete, and compare the results with the [limits](code-analysis.md#performance). The benchmark does not do this itself.
- If a limit is exceeded, find the cause and report it to the user with a proposal. The user decides whether to optimize, to raise the limit, or to leave it for now.
- Do not optimize the code analysis while it is within its limits.
