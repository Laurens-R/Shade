# Building the faster emitter and backend: brief for each step

**Status: built and reviewed on 2026-12-25 on the Mac. All 3194 tests pass. The x64 code is compiled only, and has never run on Windows. Not committed yet.**

The measurements are in [performance.md](performance.md). The general rules for a step are those of [part 6](part-6-build.md#rules).

## Design

- [Known values](../docs/compiler/code-generation/backend.md#known-values), [Using a register again](../docs/compiler/code-generation/backend.md#using-a-register-again) and [Blocks](../docs/compiler/code-generation/backend.md#blocks)
- [Constants](../docs/compiler/code-generation/machine-layer.md#constants) in the machine layer
- [Memory of the lists](../docs/compiler/code-generation/code-organisation.md#memory-of-the-lists)
- [Flags](../docs/compiler/code-generation/objects-and-ownership.md#flags)

## Steps

| # | Step | Tests that must be there |
|---|---|---|
| 1 | Machine layer, ARM64 and x64: `machine_constant` for `add`, `subtract`, `compare` and `jump_if`, `store_slot`, any distance for `load_slot` and `store_slot`, `jump_if_false` | constants around each limit: 0, 127, 128, 4095, 4096, 4097, the largest and smallest value of each type, -1. Slots with a distance that is not a multiple of the size, and one that is too far for one instruction. |
| 2 | `known_values`, used by memory, `add`, `subtract`, comparisons and checks | see below |
| 3 | `register_uses` and `register_pool` | see below |
| 4 | Jumps to the next block, a comparison with its `branch`, `reachable_blocks` | both sides with arguments, NaN for each comparison, a result that is also used elsewhere, an unreachable block in between |
| 5 | `list_storage` and `finish` | the bytecode is the same with and without it. Two functions filled at the same time. |
| 6 | `variable_flags` searches when it is asked | the existing tests for flags |
| 7 | Review of everything, all benchmarks again, results in performance.md | full suite, and x64 compiled |

## Mistakes that the experiment made

The experiment is not the example for the code: it was only made to measure. These each need a test:

- An offset from an address that is known, such as a text, is a new known address. The experiment put the first address in a register, and used that register again too early.
- A value that one call uses 20,000 times must be made once. Otherwise the function needs more of the stack than its check allows.
- If both sides of a `branch` have the same constant as an argument, each side must make it. The experiment only made it for the first side. No existing test finds this.
- A block can come before the block that makes a value that it uses. The experiment only knew a value after it had lowered it.

## On Windows

Everything is only compiled for x64. Add a row to [platform-testing.md](platform-testing.md) when it is built. Pay attention to the number of stack bytes in the tests for the check of the stack, because fewer registers go to the stack.

## What the review found

The review compared random bytecode programs with a small interpreter. After the fixes, 24,000 new programs on ARM64 and 10,000 on an emulated x64 processor gave no differences. The emulator was written for this review, so it does not replace a run on Windows.

| Found | Fixed with the test |
|---|---|
| A comparison was joined with its `branch`, although a block that is placed earlier also uses the result | `block_end_lowering.comparison_that_an_earlier_block_uses` |
| A distance far outside a small slot could not be generated on ARM64 | `memory_lowering.address_far_outside_a_slot` |
| Older: returning the same value twice could not be generated | `block_end_lowering.return_the_same_value_twice` |
| Jumps that pass many constants need the most code of all known cases with constants: 27 bytes, with a limit of 32 | `largest_function.constants_that_many_jumps_pass` |

No program of Shade was found that causes one of the first three.
