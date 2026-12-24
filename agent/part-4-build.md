# Building part 4: brief for each step

The user approved the design on 2026-12-23, with Q371 to Q379. One subagent builds each step. They run one after another. Read this first, then only what your step needs.

## Required reading

- `CLAUDE.md` and `docs/project/code-rules.md`. The rules in these are strict.
- `docs/compiler/code-generation/objects-and-ownership.md`: the design. `docs/runtime/memory.md`: the memory manager.
- `docs/compiler/code-generation/structs-and-references.md`: part 3, on which this builds.
- For a language rule: the chapter in `docs/language` that the design links to.

## Rules

- The documentation leads. If it is inconclusive, contradicts itself or cannot be built as written, do not choose silently: stop that piece, and report the question with a proposal.
- Extend the existing classes in `compiler/emit`. Never build a second version next to one. One class for each construct, with its own `.cpp` and `.hpp`, registered in `CMakeLists.txt`.
- No limit, size or other shared constant outside `shared/limits.hpp` or the header of its subsystem.
- Tests are unit tests in `tests/`. Compare results with the specification, also for unusual cases. Never change an existing test to make it pass, unless it expects "not supported yet" for something that your step builds.
- Something that a later step builds must keep giving a `compiler_exception` that says what is not supported yet. Never generate code that silently leaks or releases twice.
- Follow [First working, then fast](../docs/project/code-rules.md#first-working-then-fast): no naive first version if a better way is obvious.
- One build at a time, at most 6 threads, only `cmake-build-debug`. Run single tests while developing, and the full suite once at the end, in 6 shards at the same time.
- No git commands that change anything. No commits. Do not touch `docs/language`.
- x64 code is not needed, unless `backend/machine` changes.

## Build and test

```bash
cd /Users/laurens/Projects/Shade && /Applications/CLion.app/Contents/plugins/cmake/bin/cmake/mac/aarch64/bin/cmake --build cmake-build-debug -j 6 --target tests -- -k 0 2>&1 | grep -E 'error:|warning:|FAILED|Undefined' -A4 | head -60
```

```bash
for i in 0 1 2 3 4 5; do GTEST_TOTAL_SHARDS=6 GTEST_SHARD_INDEX=$i ./cmake-build-debug/tests --gtest_brief=1 & done; wait
```

`tests/programs/run_source.hpp` runs a source in a debug and a release build. `tests/emit` compares the text of the bytecode.

## Report

At most 40 lines: what was built, the classes with one line each, differences from the design, open questions with a proposal, what is not tested, and the last lines of the test run. No code.

## Steps

| # | Step | State |
|---|---|---|
| 1 | `call_runtime`, `runtime/memory`, `runtime.end`, memory usage and limit | done, 1913 tests pass |
| 2 | `new` and `owned ref` without anything to release inside, released at the end of a block; `break`, `continue`, `return` | done, 1967 tests pass |
| 3 | `release_rules`, step functions, destructors, the release functions | done, 2024 tests pass |
| 4 | moving, flags, replacing values. Also: owned arguments of a constructor after `new`, which must be released if there is no memory | done, 2075 tests pass |
| 5 | temporary values | done, 2111 tests pass |
| 6 | dynamic arrays | done, 2174 tests pass |
| 7 | the check in `run_source.hpp` moves to after `end()`; variables of modules, the end function, and `shade --debug` writes which blocks were left | done, with Q394 to Q403. 2247 tests pass |
| 8 | first Q404, then `T[]` for C, the types of the host | done, 2295 tests pass, x64 compiles. |
| 9 | declaration of large variables of modules (Q408), and large stack slots in the backend | done, 2314 tests, x64 compiles |
| 10 | Q405 to Q407 | done, 2337 tests, x64 compiles. |
| 11 | Q409 and Q410 | done, 2367 tests, x64 compiles. Q409 was changed afterwards. |
| 12 | Q409 (last to first), Q411 | done, 2373 tests, x64 compiles |
| 13 | Q412 | done, 2397 tests, x64 compiles |
| 14 | separate review of all of part 4 | done |
| 15 | fixes from the review of the runtime | done, 2418 tests, x64 compiles. |
| 16 | fixes from the review of the compiler, Q413 and Q414 | done, 2442 tests, x64 compiles |
| 17 | Q415: smaller host calls, and measure the size of machine code again | done, 2451 tests, x64 compiles |
| 18 | Q416: watch the target for objects that own each other in a circle, and shared slots and adapters for C calls, runtime calls and many parameters. Q417. | done, 2468 tests, x64 compiles |

All steps are done since 2026-12-24.
