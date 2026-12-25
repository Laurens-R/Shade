# Building part 6: brief for each step

The user approved the design of function values and lambdas on 2026-12-25, with Q432 to Q435. One subagent builds each step. They run one after another. Read this first, then only what your step needs.

## Required reading

- `CLAUDE.md` and `docs/project/code-rules.md`. The rules in these are strict.
- `docs/compiler/code-generation/functions-as-values.md`: the design. `docs/compiler/function-values.md`: how a value is stored.
- `docs/language/functions.md`, from "Functions as values" to "Lifetime of a lambda": the rules of the language.
- For step 3 and later: `docs/compiler/parser/lambdas.md` and `docs/compiler/code-generation/objects-and-ownership.md`.
- For step 6 and 7: `docs/runtime/external-functions.md#types-of-part-6` and `docs/runtime/host-interface.md`.

## Rules

- The documentation leads. If it is inconclusive, contradicts itself or cannot be built as written, do not choose silently: stop that piece, and report the question with a proposal.
- Extend the existing classes. Never build a second version next to one. One class for each construct, with its own `.cpp` and `.hpp`, registered in `CMakeLists.txt`.
- No limit, size or other shared constant outside `shared/limits.hpp` or the header of its subsystem.
- Tests are unit tests in `tests/`. Compare results with the specification, also for unusual cases: null in every place where it is allowed, module-level statements next to functions, and generic code. An existing test may only change if it expects "not supported yet" for something that your step builds, or a rule that Q432 to Q435 replaced. List each changed test with the reason in the report.
- Something that a later step builds must keep giving a `compiler_exception` that says what is not supported yet. Never generate code that silently leaks or releases twice.
- Follow [First working, then fast](../docs/project/code-rules.md#first-working-then-fast): no naive first version if a better way is obvious.
- One build at a time, at most 6 threads, only `cmake-build-debug`. Run single tests while developing, and the full suite once at the end, in parts at the same time, as below.
- No git commands that change anything, also not `git checkout -- <file>` to undo your own change. No commits. Do not touch `docs/language`.
- If `backend/machine` changes, write the code for x64 in the same step, and compile it with `cmake-build-x64` after the other build.
- Do not start other agents.
- No sanitizers, unless the user says so.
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

These are the steps of the [order of building](../docs/compiler/code-generation/functions-as-values.md#order-of-building).

| # | Step | State |
|---|---|---|
| 1 | The object parameter, `return_address` and `reports_at_caller` in the bytecode and the backend, for both processors | built, tested and reviewed; x64 also builds |
| 2 | Names of functions as values: calls, comparisons, null, and values in variables, parameters, results, fields and arrays | built, tested and reviewed |
| 3 | Lambdas without an owner, and Q432 | built, tested and reviewed |
| 4 | `owned ref func`, with Q433 and Q434 | built, tested and reviewed |
| 5 | External functions as values, with the position of an error, and Q435 | built, tested and reviewed |
| 6 | `shade::function` and `shade::owned_function` in the host | built, tested and reviewed; x64 also builds |
| 7 | `create_function` | built, tested and reviewed; x64 also builds |
| 8 | A separate review of the complete part, and fixes | built, tested and reviewed on 2026-12-25 |
