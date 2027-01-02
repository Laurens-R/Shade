# Next steps

Handover for a new session, last changed on 2026-12-25. Start here, and only open the other files when a step needs them.

## Questions for the user

The user said on 2026-12-25 that too many questions doubt a specification that already gives the answer. `/docs` is leading: follow it without asking. Only ask what it does not say, or contradicts itself on, after searching for it. Do not raise something again after it has been settled.

## Use subagents

The user asked on 2026-12-26 to use subagents for building a feature. Divide the work so that they do not change the same files, and let only one of them build at a time. While the user is still designing, do not build or change code: wait until they say that the design is complete.

## No sanitizers

The user decided on 2026-12-25: do not build or run anything with a sanitizer (address, undefined behaviour or any other), unless the user says so. This also holds for subagents, so put it in their brief. It was used once, for the short texts of `cstring` in the [faster parser](faster-parser-build.md), and only that one time was allowed.

## Where things stand

- **Built last, not committed yet**, on 2027-01-02: the [tests in Shade](../docs/runtime/testing.md), with `shade --test`, the module `test` and the commands in the extension. See the last entries in [progress.md](progress.md). The layout of the bytecode file has changed, and the user has not decided yet whether the [version](../docs/compiler/code-generation/bytecode-file.md#versions) is raised.
- **Built before that**, on 2026-12-26: steps 1 to 4 of the [language server](../docs/integrations/lsp.md#order-of-building), see the last entry in [progress.md](progress.md).
- **Built after that, not committed yet either**, on 2026-12-26: the [extension for Visual Studio Code](../docs/integrations/vscode.md), see the last entry in [progress.md](progress.md). It has not been tried on Windows.
- Built on 2026-12-25: [`import`](../docs/compiler/source-loading.md), see the last entry in [progress.md](progress.md). The next subject is [sessions](sessions.md), which needs a design in `/docs` first.
- The user committed all code up to `9f4cca7`, including generated definitions and lambdas.
- Built on 2026-12-22: `exit`, constant strings, [attributes and external functions](../docs/compiler/parser/attributes.md), and [structs with the same name](../docs/compiler/parser/definitions.md#structs-with-the-same-name). See Q237 to Q254 and the last entry under "Parser" in [progress.md](progress.md). The full build has no warnings, and all 727 tests pass.
- **Built after that, not committed yet either**, on 2026-12-22: a dynamic array is always a reference, and the modifiers of an array belong to its elements. See [Arrays](../docs/compiler/parser/type-expressions.md#arrays), Q104, Q106, Q255 to Q281, and the last entries under "Parser" in [progress.md](progress.md). Then the model for pointers, C and the host (Q283 to Q301), on 2026-12-23. All 747 tests pass. The [host interface](../docs/runtime/host-interface.md) is only designed: it needs designs for the bytecode, the virtual machine and the memory manager first.
- Built before that: **lambdas** in the parser and type checker, on 2026-12-22. See [lambdas.md](../docs/compiler/parser/lambdas.md), Q212 to Q232 and the last entry in [progress.md](progress.md). They use the [generated definitions](../docs/compiler/generated-definitions.md). The full build has no warnings, and all 676 tests pass. How a lambda is stored, see [function-values.md](../docs/compiler/function-values.md), belongs to code generation and is not built.
- New arrays such as `i32[n]`, `foreach`, `break`, `continue`, `lengthof`, `? :`, blocks, `++`, `--` and `sizeof` are built: see [New arrays](../docs/compiler/parser/expressions.md#new-arrays), [foreach](../docs/compiler/parser/bodies.md#foreach), [Size of a type](../docs/compiler/parser/expressions.md#size-of-a-type) and Q183 to Q200.
- Built before that: [constants](../docs/compiler/parser/constants.md) in constant expressions, see Q205 to Q211 and the last entry in [progress.md](progress.md). The full build has no warnings, and all 631 tests pass.
- Built before that: [enums](../docs/compiler/parser/enums.md), see Q202 to Q204: registration with name conflicts (Q137), the integer type, names with their values (`enum_parser`), enum values such as `color::red`, conversions such as `color(1)` and `i32(c)`, comparisons, and enum values and conversions of integer constants in constant expressions, such as `u8[i32(color::count)]`. A conversion of an integer constant, such as `i32(4)`, is now a constant as well. What is left is in [implementation-gaps.md](implementation-gaps.md): assignments between enums and numbers belong to the checks of complete code, and a conversion of a value that is not constant needs the generated code.
- Built before that: blocks, `++` and `--`, and `sizeof`, also in array sizes, with [early layouts](../docs/compiler/parser/definitions.md#sizes-that-are-needed-early) and [sizes that depend on `T`](../docs/compiler/parser/type-expressions.md#sizes-with-a-generic-parameter). Before that: `length` and `? :`. Before that: new arrays, `foreach`, `break` and `continue`. Before that: array lists, and lists as default values. Before that: `new` and initializer lists. Before that: assignments with `:=`, `<-`, `var` and the compound operators, moved arguments and errors for a `const`. Before that: `has_errors` on every definition, fields and parameters with an error stay in the program structure, module-level statements, the rule for `=` in the declaration of a `ref` or `ptr`, and `private` for modules, structs, functions and variables. See the last entries under "Parser" in [progress.md](progress.md).
- Built before that: chains such as `a.items[0].next().x`, the type checker, overloads, and instances of generic structs and functions such as `box<i32>` and `max<u8>`.

| Subject | Design | Code |
|---|---|---|
| Type rules, conversions, deriving `T` | [type-checker.md](../docs/compiler/type-checker.md) | `compiler/frontend/meta/type_checker`, `constant_evaluator` |
| Instances of generic structs | [parser/struct-instances.md](../docs/compiler/parser/struct-instances.md#instances-of-generic-structs) | `compiler/frontend/parser/parsing/instance_parser`, `compiler/frontend/meta/instance_queue.hpp`, `type_definition::monomorphize` |
| Functions with the same name | [parser/definitions.md](../docs/compiler/parser/definitions.md#functions-with-the-same-name), [type-checker.md](../docs/compiler/type-checker.md#choosing-a-function) | `type_checker::choose_function`, `expression_parser::apply_function` |
| Instances of generic functions | [parser/function-instances.md](../docs/compiler/parser/function-instances.md#instances-of-generic-functions) | `instance_parser::use_function`, `function_definition::monomorphize` |
| Chains and calls | [parser/chains.md](../docs/compiler/parser/chains.md#chains) | `compiler/frontend/parser/parsing/expressionparser` |

## Step 1: generic functions (done)

Built on 2026-12-19 and 2026-12-20: choosing between overloads, written generic arguments, and instances of generic functions and methods. The decisions are Q130 to Q136 in the [closed questions](open-questions.md#closed). The most important one: after monomorphizing, an instance is an ordinary function or overload in the existing definitions. Every structural detail is stored there, and nowhere else.

## Step 2: questions for the user

Q237 to Q250, about structs with the same name, attributes and external functions, constant strings, and `exit`, were closed and built on 2026-12-22. Q251 to Q254, which came up while building, were closed and built on the same day. Q212 to Q232, about lambdas and generated definitions, were closed on 2026-12-21 and 2026-12-22. Q137 to Q161, about missing error states, explicit conversions, zero values, constructors and destructors, Q162 to Q166, about module-level statements, default values of parameters and private modules, Q167 to Q174, about assignments and `const` fields, and Q175 to Q178, about `new` and initializer lists, Q179 to Q182, about array lists and lists as default values, Q183 to Q190, about new arrays and `foreach`, Q191 to Q194, about `? :`, and Q195 to Q200, about `++`, `--` and `sizeof`, and Q205 to Q211, about constants, were closed on 2026-12-20. Q104, Q106 and Q255 to Q277, about dynamic arrays as references and the modifiers of an array, were closed and built on 2026-12-22. Q96 (`import`) was closed on 2026-12-25: see [Loading the sources](../docs/compiler/source-loading.md), of which the draft waits for the approval of the user.

## Step 3: what is still missing for generics

Generic code can be declared, used, resolved and type-checked, up to the AST. A generic struct can be created with a constructor and with an initializer list. There is no code generation for any code: `compiler/frontend/emit` is empty.

For every part, check whether `/docs/compiler` has a design. If not, discuss one before building.

The complete list, also for code that is not generic, is in [implementation-gaps.md](implementation-gaps.md).

The code-checking subsystem checks whether every path returns, whether a variable is used after a move, and whether a value fits where it is used. Do not add such checks to the type checker. On 2026-12-23, the user started its design: a draft is in [code-analysis.md](../docs/compiler/code-analysis.md). Q303 to Q310 were answered on the same day, and are in the specification and the design. The user approved the design on 2026-12-23, with the code in `compiler/frontend/analysis`. Follow its [order of building](../docs/compiler/code-analysis.md#order-of-building). Step 1 is built since 2026-12-23: `variable_identity`, `first_use` and `end_of_body`, with `tests/parser/variable_identity_tests.cpp`. All 758 tests pass. Step 2 is built since 2026-12-23: `code_analyzer`, `code_walker`, `flow_tracker`, `analysis_context` and `return_path_check`, with tests in `tests/analysis`. Step 3 is built since 2026-12-23: `moved_variable_check`, `constructor_field_check` and `constant_field_check`, the events `on_variable_use` and `on_this_use`, and the walk through module-level statements. Step 4 is built since 2026-12-23, not committed yet: the seven checks for values and arguments, the events `on_value_use` and `on_program_end`, the walk through default values, and the automatic conversions in the AST. All 959 tests pass, including the examples of the specification in `tests/analysis/specification_example_tests.cpp`. Q313 to Q319 are closed and built. Step 5 is built since 2026-12-23, not committed yet: `module_variable_check` and `released_object_check`. All 1007 tests pass. Q320 to Q322 are closed and built. The setup of the benchmark (step 6) is decided in Q323, and is built: see [benchmarks.md](../docs/compiler/benchmarks.md). The guidelines are in the design (Q324). Check them after every change to `compiler/frontend/analysis`: see [the rule](../docs/compiler/benchmarks.md#guidelines). All steps of the code analysis are done. Next is step 6: the benchmark. Q312 is closed and built: a variable that the target uses cannot be moved in the value. Q311 is closed: an error in an instance only marks the instance.

## Step 4: code generation

Started on 2026-12-23. The [overview](../docs/compiler/code-generation.md) is decided in Q326 to Q340. The user decided how this is built:

- One subsystem at a time.
- First the complete path without optimizations: bytecode, machine code and running it. The optimizer only comes after that works. That is no reason for a naive first version: see [First working, then fast](../docs/project/code-rules.md#first-working-then-fast).

First, five designs are made, in this order. Nothing is built before the user has approved them:

| # | Design | State |
|---|---|---|
| 1 | The [instructions of the bytecode](../docs/compiler/code-generation/bytecode.md) | approved by the user on 2026-12-23 |
| 2 | The [organisation of the code](../docs/compiler/code-generation/code-organisation.md) of the compiler side, asked for by the user on 2026-12-23 | approved on 2026-12-23. The user wants clear separate `.cpp` and `.hpp` files for each domain, or even for each instruction, because an earlier project had everything in one large file. The section [Division into files](../docs/compiler/code-generation/code-organisation.md#division-into-files) was added for this. |
| 3 | How each part of the language is [translated](../docs/compiler/code-generation/translation.md) to it. Only part 1 is written; the others follow before they are built. | part 1 approved on 2026-12-23 |
| 4 | The operations of the [machine layer](../docs/compiler/code-generation/machine-layer.md), and the classes of the [backend](../docs/compiler/code-generation/backend.md) | approved by the user on 2026-12-23. The code for x64 is written together with that for ARM64, and tested later on a Windows machine: see [platform-testing.md](platform-testing.md). |
| 5a | [Loading and running](../docs/runtime/loading-and-running.md) for part 1, and the [limits](../docs/compiler/code-generation/limits.md) | approved by the user on 2026-12-23, and built on the same day |
| 6 | Part 2: functions of the host and of C, with numbers. See [the compiler side](../docs/compiler/code-generation/external-functions.md) and [the runtime side](../docs/runtime/external-functions.md). | built on 2026-12-23, see [progress.md](progress.md). Not run on Windows. |
| 7 | Part 3: enums, structs, fixed arrays, `ref` and `ptr`. See [the emitter](../docs/compiler/code-generation/structs-and-references.md), [C](../docs/compiler/code-generation/external-functions.md#structs-and-addresses) and [the host](../docs/runtime/external-functions.md#types-of-part-3). | built on 2026-12-23, see [progress.md](progress.md). Not run on Windows. |
| 5b, 8 | Part 4: `new`, destructors, moving and dynamic arrays. See [the memory manager](../docs/runtime/memory.md), [the emitter](../docs/compiler/code-generation/objects-and-ownership.md) and [the host](../docs/runtime/external-functions.md#types-of-part-4). | draft written on 2026-12-23, approved by the user on 2026-12-23, with Q375 to Q379. Built on 2026-12-24, see [progress.md](progress.md). Not run on Windows. |
| 9 | Part 5: strings. See [the emitter](../docs/compiler/code-generation/strings.md) and [the runtime](../docs/runtime/strings.md). | rewritten on 2026-12-24 with immutable strings that share a counted text (Q418), the type `char` (Q422), only valid UTF-8 (Q423), and positions in characters (Q424), as the user decided. Approved by the user on 2026-12-24. Built on 2026-12-25, see [progress.md](progress.md) and [part-5-build.md](part-5-build.md). Not run on Windows. A separate type for building a text comes later. |
| 10 | Part 6: function values and lambdas | [the emitter](../docs/compiler/code-generation/functions-as-values.md) and [the host](../docs/runtime/external-functions.md#types-of-part-6): approved by the user on 2026-12-25, with Q432 to Q435. Built and reviewed on the same day, see [progress.md](progress.md). Not run on Windows. |
| 11 | Faster emitter and backend | measured on 2026-12-25, see [performance.md](performance.md). Designed on 2026-12-25, see [faster-backend-build.md](faster-backend-build.md). Built and reviewed on the Mac on 2026-12-25, not committed yet, never run on Windows. |
| 12 | Faster parser | Designed, approved, built and reviewed on the Mac on 2026-12-25, see [faster-parser-build.md](faster-parser-build.md) and the [results](performance.md#result-of-the-faster-parser). Not committed yet, never run on Windows. The review found that `exit limit;` with an unknown name crashed the compiler, also before these changes. That one and two others were solved on 2026-12-25, see [progress.md](progress.md) |
| 13 | The optimizer for the bytecode. See [optimizer.md](../docs/compiler/optimizer.md). | The user approved the design on 2026-12-26, and it is completely built since the same day, in `compiler/frontend/optimize`. Not committed yet, x64 is compiled only. Results: [performance.md](performance.md#result-of-the-optimizer). The user answered Q451 to Q455 on the same day: a release build may take at most 15% longer, and it is 13% now. |
| 14 | Values in registers around a call, in the backend | Not designed yet. The user agreed on 2026-12-26 to do this later (Q455). `asmjit` saves and loads each value around every call, so a loop that calls a lambda is 9% slower with the optimizer. See [performance.md](performance.md#programs). |
| 15 | Generic attributes in the parser. See [Attributes](../docs/compiler/parser/attributes.md). | The user wanted attributes to be generic before `@macro` (Q457) is added, with each attribute in its own `.cpp` and `.hpp` file. Approved and built on 2026-12-26, in commit `1b9f502`, see [progress.md](progress.md). Next: row 16. |
| 16 | The attribute `@macro`. See the [language](../docs/language/attributes.md#macros), the [parser](../docs/compiler/parser/attributes.md#the-attributes-that-exist), the [code analysis](../docs/compiler/code-analysis.md#macros-that-call-themselves) and the [optimizer](../docs/compiler/optimizer.md#macros). | The user approved the design on 2026-12-26 (Q457 to Q462), and it is completely built since the same day, with the errors and warnings of `compiler` (Q461). Not committed yet. See [progress.md](progress.md). |
| 17 | Values chosen without a branch: `select`. See the [optimizer](../docs/compiler/optimizer.md#values-chosen-without-a-branch), the [bytecode](../docs/compiler/code-generation/bytecode.md#choosing-a-value) and the [machine layer](../docs/compiler/code-generation/machine-layer.md#choosing-a-value). | The user approved the design on 2026-12-26, and it is completely built since 2026-12-27. Not committed yet. `min` and `max` in `lib/std/shade/math.shade`, a file of the user, can now use `? :`. |
| 18 | SIMD. See the [language](../docs/language/types/simd.md), the [parser](../docs/compiler/parser/simd.md) and the [code generation](../docs/compiler/code-generation/simd.md). | Designed on 2027-01-01 from the idea in [simd.md](../docs/ideas/simd.md), with Q510 to Q523. The user approved the design on the same day. All 8 steps are built, and the full suite passes in debug and release. The size of `ast_node` stays as it is, see "SIMD, step 8" in [progress.md](progress.md). The first time on an x64 computer, start with `simd_*`: `unaligned_copy_pass`, `upper_half_pass` and the operations with several steps only exist there. |
| 19 | Aliases. See the [language](../docs/language/types/aliases.md) and the [parser](../docs/compiler/parser/aliases.md). | Designed with the user on 2027-01-01 (Q525 to Q536), and approved on the same day. All 5 steps in the [order of building](../docs/compiler/parser/aliases.md#order-of-building) are built. |
| 20 | Less code in a release build: [stores that are overwritten](../docs/compiler/optimizer.md#stores-that-are-overwritten), and [functions without a use](../docs/compiler/optimizer.md#7-functions-without-a-use). | Designed on 2027-01-01, after the user saw that a constructor writes each field twice. On the same day, the user decided that functions are removed as aggressively as possible (Q537), and that `@preserve` keeps a [function or struct](../docs/language/attributes.md#functions-that-stay) (Q538), with [everything that it uses](../docs/language/attributes.md#what-is-preserved-with-it) (Q542). Approved by the user on 2027-01-01, and built on 2027-01-02, see [progress.md](progress.md). Not committed yet. |
| 21 | Faster small structs: [copying and clearing memory](../docs/compiler/code-generation/backend.md#copying-and-clearing-memory) without a call, and [moving directly](../docs/compiler/code-generation/objects-and-ownership.md#moving-directly). Needs [AVX on x64](../docs/compiler/code-generation/simd.md#registers-and-processors) for every program (Q552). | Designed on 2027-01-02, after the user saw that small structs are slow in sorting and in `list`. Measurements: [performance.md](performance.md#moving-small-structs). Approved and completely built on the same day, see [progress.md](progress.md). Not committed yet. Not designed: moving a struct with a `string` directly. |
| 22 | Small structs in registers: [copies of structs](../docs/compiler/optimizer.md#copies-of-structs) in the optimizer. | Built on 2027-01-02, after the user approved the design. See the [results](performance.md#small-structs-in-registers). Two ideas from the same day have no design: no check of the stack in small functions, and a copy of a function for each lambda that it gets. See [performance.md](performance.md#what-could-make-calls-cheaper). |
| 23 | Faster [loops](../docs/compiler/optimizer.md#8-loops) in the optimizer: checks, calculations, unrolling and swapping. | Designed on 2027-01-02 with Q553 to Q562. Approved by the user and completely built on the same day. Not committed yet. Prefetching gave no gain and was removed. Results: [performance.md](performance.md#loops). Q563 and Q564 are open. |

Parts 1 to 6 are built in all subsystems: `shared/bytecode`, `compiler/frontend/emit`, `compiler/backend`, `runtime` and `cli`. None of them has run on Windows yet, see [platform-testing.md](platform-testing.md). What is missing is in [implementation-gaps.md](implementation-gaps.md).

The user wants independent work done by subagents where possible.

## How the user wants to work

`CLAUDE.md` and [code-rules.md](../docs/project/code-rules.md) always apply. In earlier sessions, these points went wrong:

- Read the existing documentation and closed questions **before** calling something open, new or your own idea. On 2026-12-20, the user had to point out that `<-` accepts every value, because the decisions about generic code (Q82) already required that.
- Extend existing structures. Do not build something new next to them. Every structural detail of a program belongs in the existing definitions: `module_definition`, `type_definition`, `function_definition` and `program_structure`.
- Keep all type rules in `compiler/frontend/meta`. The parser only asks the type checker.
- Do not call an existing test invalid because new code rejects it. Compare it with the text of the specification. If the specification does not state the rule, ask the user before changing the test.
- Change the documentation before the code. Discuss design choices with the user first.
- The user builds the starting point on the Mac first. Keep x64 in the design documents and in [platform-testing.md](platform-testing.md), but do not mention in reports or proposals that it has not been run, unless the user asks (2026-12-26). Do make every change to the machine layer for x64 as well, in the same change as ARM64, so that the two stay the same.
- Test through unit tests only. Check the resulting AST and the exact error message, not only that there is an error.
- Do not run the full C++ suite when only tests in Shade were written (2027-01-02). Run `shade --test` on the changed files or on `lib/std/shade/tests`.

## Build and test

Use one build at a time, with at most 6 threads:

```bash
/Applications/CLion.app/Contents/plugins/cmake/bin/cmake/mac/aarch64/bin/cmake --build cmake-build-debug --target tests -j 6
```

```bash
./cmake-build-debug/tests --gtest_filter='instance_parser.*'
```

Leave out `--target tests` to build everything, and `--gtest_filter` to run the full suite.

The full suite takes over 4 minutes in one process. In four shards at the same time it takes less than 1.5 minutes: start it once for each `GTEST_SHARD_INDEX` from 0 to 3, with `GTEST_TOTAL_SHARDS=4`.

| Tests | Subject |
|---|---|
| `tests/parser/instance_parser_tests.cpp` | Instances of generic structs |
| `tests/parser/expression_types_tests.cpp` | Types of operators, literals and generic calls |
| `tests/parser/assignment_tests.cpp`, `tests/parser/inferred_type_tests.cpp` | Assignment operators, moved arguments and `var` |
| `tests/parser/initializer_list_tests.cpp`, `tests/parser/allocation_tests.cpp` | Initializer lists, array lists and `new` |
| `tests/parser/new_array_tests.cpp`, `tests/parser/foreach_tests.cpp` | New arrays such as `i32[n]`, and `foreach` |
| `tests/parser/length_tests.cpp`, `tests/parser/conditional_expression_tests.cpp` | `lengthof` and `? :` |
| `tests/parser/increment_tests.cpp`, `tests/parser/sizeof_tests.cpp` | `++`, `--` and `sizeof` |
| `tests/parser/enum_tests.cpp` | Enums: names and values, registration, values in expressions, conversions, comparisons and constants |
| `tests/parser/constant_tests.cpp` | Constants: local, of a module, in sizes, default values and enum values, circles and errors |
| `tests/parser/lambda_tests.cpp` | Lambdas: signature, captured variables, `this`, ownership and generic code |
| `tests/meta/definition_builder_tests.cpp`, `tests/parser/generated_definition_tests.cpp` | Generated definitions |
| `tests/parser/attribute_tests.cpp` | Attributes and external functions |
| `tests/parser/same_name_struct_tests.cpp` | Structs with the same name |
| `tests/parser/member_access_tests.cpp` | Chains |
| `tests/parser/overload_tests.cpp` | Choosing between functions with the same name |
| `tests/parser/generic_arguments_tests.cpp` | Generic arguments in an expression, and the difference with a comparison |
| `tests/parser/function_instance_tests.cpp` | Instances of generic functions and methods |
| `tests/meta/type_checker_tests.cpp`, `tests/meta/constant_evaluator_tests.cpp` | Type rules without the parser |
| `tests/parser/parsed_source.hpp` | Helpers: `parsed_source`, `describe_node`, `describe_type`, `describe_signature`, `describe_declaration`, `describe_errors` |
