# Building part 5: brief for each step

The user approved the design of strings on 2026-12-24, with Q418 to Q424. One subagent builds each step. They run one after another. Read this first, then only what your step needs.

## Required reading

- `CLAUDE.md` and `docs/project/code-rules.md`. The rules in these are strict.
- `docs/compiler/code-generation/strings.md` and `docs/runtime/strings.md`: the design.
- `docs/language/types/primitive-types.md`: the rules for `char` and `string`. `docs/language/types/conversions.md`: literals and conversions.
- For step 4 and later: `docs/compiler/code-generation/objects-and-ownership.md`, on which this builds.

## Rules

- The documentation leads. If it is inconclusive, contradicts itself or cannot be built as written, do not choose silently: stop that piece, and report the question with a proposal.
- Extend the existing classes. Never build a second version next to one. One class for each construct, with its own `.cpp` and `.hpp`, registered in `CMakeLists.txt`.
- No limit, size or other shared constant outside `shared/limits.hpp` or the header of its subsystem.
- Tests are unit tests in `tests/`. Compare results with the specification, also for unusual cases. An existing test may only change if it expects "not supported yet" for something that your step builds, or a rule that Q418 to Q424 replaced. List each changed test with the reason in the report.
- Something that a later step builds must keep giving a `compiler_exception` that says what is not supported yet. Never generate code that silently leaks or releases twice.
- Follow [First working, then fast](../docs/project/code-rules.md#first-working-then-fast): no naive first version if a better way is obvious.
- One build at a time, at most 6 threads, only `cmake-build-debug`. Run single tests while developing, and the full suite once at the end, in parts at the same time, as below.
- No git commands that change anything. No commits. Do not touch `docs/language`.
- x64 code is not needed, unless `backend/machine` changes.
- Do not start other agents.
- `/docs` is leading. If it answers something, also through the reason that it gives for a rule, follow it and do not report it as a question. An open question is only something that `/docs` does not say, or contradicts itself on: name the files that you searched.

## Build and test

```bash
cd /Users/laurens/Projects/Shade && /Applications/CLion.app/Contents/plugins/cmake/bin/cmake/mac/aarch64/bin/cmake --build cmake-build-debug -j 6 --target tests -- -k 0 2>&1 | grep -E 'error:|warning:|FAILED|Undefined' -A4 | head -60
```

```bash
SLOW='call_slot_sizes.slots_count_in_the_check_of_the_stack'
./cmake-build-debug/tests --gtest_brief=1 --gtest_filter="$SLOW" & for i in 0 1 2 3 4 5 6; do GTEST_TOTAL_SHARDS=7 GTEST_SHARD_INDEX=$i ./cmake-build-debug/tests --gtest_brief=1 --gtest_filter="*-$SLOW" & done; wait
```

This is the full suite. The first test takes about 40 seconds, so it runs next to the others.

`tests/programs/run_source.hpp` runs a source in a debug and a release build. `tests/emit` compares the text of the bytecode.

## Report

At most 40 lines: what was built, the classes with one line each, differences from the design, open questions with a proposal, what is not tested, and the last lines of the test run. No code.

## Steps

These divide the [order of building](../docs/compiler/code-generation/strings.md#order-of-building) a little further.

| # | Step | State |
|---|---|---|
| 1 | Lexer, parser, type checker, constants and code analysis: `char`, character literals, `byte_length`, `substring`, `foreach` with a string, `s[i]` as a `char` value, `ptr(s)` always `const`, the limit of 16 MiB, `char` not for C | built, tested and reviewed |
| 2 | `char` in the emitter, for the host as `char32_t`, and `print(char)` in the command | built, tested and reviewed |
| 2b | Q425 to Q427 in the type checker and constants | built, tested and reviewed |
| 3 | The two numbers in front of constant data, `text_header`, `unicode` with the check of a text, `number_text` to `shared`, all functions for text in the runtime | built, tested and reviewed; x64 also builds |
| 4 | Literals, local variables, parameters, results, sharing, moving, releasing, `length`, `byte_length`, an index, null, `ptr(s)`, conversion to `bool`, and `string(raw)` with a `ptr u8` | built, tested and reviewed. |
| 5 | Joining, comparing, `substring`, `foreach`, the text of numbers and characters | built, tested and reviewed. `"a" + 0.5` is calculated during compilation. |
| 6 | Structs, arrays and variables of modules with strings, and Q428 in the type checker | built, tested and reviewed |
| 7 | C, `shade::runtime_string`, `create_string`, and `print(string)` | built, tested and reviewed |
| 8 | A separate review of the complete part, and fixes | built, tested and reviewed on 2026-12-25 |
