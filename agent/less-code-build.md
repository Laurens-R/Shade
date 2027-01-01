# Building less code in a release build: brief for each step

The user approved the design on 2027-01-01, with Q537, Q538 and Q542. One subagent builds each step. They run one after another. Read this first, then only what your step needs.

## Required reading

- `CLAUDE.md` and `docs/project/code-rules.md`. The rules in these are strict.
- `docs/compiler/optimizer.md`: the rules for every pass, the files, and the section, the order of building and the tests of your step.
- For step 2: `docs/language/attributes.md#functions-that-stay` up to the errors, `docs/compiler/parser/attributes.md` and `docs/compiler/code-generation/code-organisation.md#preserved-definitions`.
- For step 3: `docs/compiler/code-generation/objects-and-ownership.md#in-the-bytecode` and `docs/runtime/host-interface.md#what-a-release-build-removes`.

## Rules

- The documentation leads. If it is inconclusive, contradicts itself or cannot be built as written, do not choose silently: stop that piece, and report the question with a proposal. If it answers something, also through the reason that it gives for a rule, follow it.
- Extend the existing classes. Never build a second version next to one. One class for each optimization, with its own `.cpp` and `.hpp`, registered in `CMakeLists.txt`.
- No limit, size or other shared constant outside `shared/limits.hpp` or the header of its subsystem.
- Tests are unit tests in `tests/`, and follow the list of tests in the design. Never use a script to verify. An existing test may only change if the design replaced the rule that it tests. List each changed test with the reason in the report.
- One build at a time, at most 6 threads, only `cmake-build-debug`. Run single tests while developing, and the full suite once at the end.
- No git commands that change anything, also not `git checkout -- <file>` to undo your own change. No commits.
- Another session works in the same folder on the standard library. Do not touch `lib/std`, `docs/runtime/standard-library*` or its notes. Do not change `docs/` or other files in `agent/`: report what must change there.
- Do not start other agents. No sanitizers.
- The 60,000 random programs take an hour. They run once more after step 5, for the complete change, and not in step 2 to 4.
- If a command is slow, divide it in parts that run at the same time. Do not leave out tests for that.

## Build and test

```bash
cd /Users/laurens/Projects/Shade && cmake --build cmake-build-debug -j 6 --target tests -- -k 0 2>&1 | grep -E 'error:|warning:|FAILED|Undefined' -A4 | head -60
```

The full suite, in about 1.5 minutes:

```bash
cd /Users/laurens/Projects/Shade; SLOW="call_slot_sizes.slots_count_in_the_check_of_the_stack random_program.most_programs_reach_their_end builds/large_program.every_check_passes/release builds/large_program.every_check_passes/debug"
for t in ${=SLOW}; do ./cmake-build-debug/tests --gtest_brief=1 --gtest_filter="$t" & done; for i in 0 1 2 3 4 5 6 7; do GTEST_TOTAL_SHARDS=8 GTEST_SHARD_INDEX=$i ./cmake-build-debug/tests --gtest_brief=1 --gtest_filter="*-${SLOW// /:}" & done; wait
```

`tests/programs/run_source.hpp` runs a source in a debug and a release build. `tests/emit` compares the text of the bytecode.

## Report

At most 40 lines: what was built, the classes with one line each, differences from the design, open questions with a proposal, changed tests with the reason, what is not tested, and the last lines of the test run. No code.

## Steps

| # | Step | State |
|---|---|---|
| 1 | Overwritten stores: `memory_places`, with `load_reuser` giving the same results, and then `overwritten_store_remover` and the programs for the measurement | built and tested, also with the 60,000 random programs; read by the main session |
| 2 | `@preserve`: the parser, `preserved_definitions`, `is_preserved` of a function and a `struct_description`, in the printer and the file | built and tested; read by the main session |
| 3 | Functions without a use: the changes to `struct_description`, its verifier and the errors of the host interface, `exchanged_types`, `unused_function_remover` before pass 1 and after pass 6, C functions | built and tested; read by the main session, with one change that is built together with step 4 |
| 4 | `unused_variable_remover`, and no functions in the description of a struct that is not exchanged | built and tested |
| 5 | A separate review of everything, and fixes | done by two agents that only read. Fixed: a constructor with a SIMD parameter made a program with `@preserve` impossible to load (and every debug build, which was older), default values of a constructor that runs for a zero value were not followed, the verifier did not ask for the release functions in a release build, and the text of an error. The random programs now also leave variables unread and pass objects to the host. 40,000 random programs with the new generator pass on this code. The user decided on 2027-01-02 that the other 20,000 are not needed. |
| 6 | The measurements, the documents and the skill in `integrations/skills/shade` | done, with a new limit for functions with one call (Q548). The results are in [performance.md](performance.md#functions-with-one-call). All 4,400 tests pass in debug. |
