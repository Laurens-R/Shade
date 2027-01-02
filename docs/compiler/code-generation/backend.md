# Backend

The backend turns [bytecode](bytecode.md) into machine code that can be run. This document describes its only [target](code-organisation.md#targets), `native`, and the parts that do not depend on a target. It uses the [machine layer](machine-layer.md) for everything that differs for each processor. Its place between the other projects is in [Organisation of the code](code-organisation.md#projects).

## Interface

The runtime only uses these:

```cpp
class machine_code_generator {
    public:
        /// The bytecode must have been checked by the verifier.
        static std::unique_ptr<machine_program> generate(const bytecode_program &program);
};

class machine_program {
    public:
        /// Runs a function until it returns, or until the program ends.
        execution_result call(function_number function, std::span<const uint64_t> arguments, std::span<uint64_t> results);

        /// The lowest address that the stack can use.
        void set_stack_limit(uintptr_t limit);
};
```

- A `machine_program` owns the machine code, the memory of the module variables and the constant data. It does not refer to the bytecode, which can be released.
- An argument or result is always 64 bits. Only the bits of its type count.
- The code belongs to one `machine_program`. The addresses of its memory are therefore fixed values in the code, and no function needs a hidden parameter.
- `call` can be used again while it runs, because the host and Shade can call each other.
- In [part 2](translation.md#order-of-building), `generate` also gets the [targets of the external functions](external-functions.md#in-the-backend), and the address of the `runtime` object for the word in front of each function.

`execution_result` tells how the call ended:

| Kind | Contents |
|---|---|
| `finished` | |
| `exit` | the exit code |
| `runtime_error` | the error, and the file and line |

After `exit` or a runtime error, the backend can still run functions. The runtime is the one that refuses that.

The backend does not know the texts of errors, and never throws one as an exception. The runtime does both.

## Registers

| Bytecode | Machine layer |
|---|---|
| `i8` to `i64`, `f32`, `f64` | the same type |
| `bool` | `i8`, always 0 or 1 |
| `address` | `i64` |
| SIMD types | `simd128` or `simd256`, see [SIMD](simd.md#backend) |

A register of the bytecode gets a `machine_register` when its value is made, except if it is a [known value](#known-values). Another value can [use that register again](#using-a-register-again) later.

### Known values

Many instructions only make an address or a constant. The backend does not make machine code for these. It uses the value directly in the instruction that needs it:

| Instruction | What is known |
|---|---|
| `constant` of an integer, `bool` or `address` | the value |
| `variable_address` `data_address` | the value, because the memory has a fixed address |
| `slot_address` | the slot, with distance 0 |
| `offset_address` | the same as its operand, with the offset added. If the operand is not known itself: its register and the offset. An address outside its slot is not known, because the machine layer only reaches the stack frame. |

A `constant` of floating point is not a known value, because no instruction can use it directly.

| Use | Becomes |
|---|---|
| address of a `load` or `store` | the slot or register with the distance, in the same instruction |
| second operand of `add`, `subtract` and a comparison of integers | the constant in the same instruction |
| size of `copy_memory` and `clear_memory` | the choice between [instructions and a call](#copying-and-clearing-memory) |
| any other use | the value is first put in a register |

- What is known follows from the instruction that makes the value, and not from the order in which the code is generated. A block can come before the block that makes a value that it uses.
- One instruction makes a value only once, also if it uses it as several operands. A call can use the same constant thousands of times.
- The two sides of a `branch` are an exception: each one makes the values for its own arguments, because only one of them runs.
- The values for the arguments of a jump are made before the first parameter of the block gets its new value.

This does not change what the program does: only instructions without an effect are left out.

### Using a register again

`asmjit` compares each register with all others, so its time grows much faster than the size of the function. The backend therefore uses few registers: when the last use of a value has been lowered, its register is free for the next value of the same type.

- This only happens if the value is made and used in one block. A parameter of a block, or a value that another block uses, always gets a new register, which is never used again. Otherwise, a block that comes earlier in the code but runs later, as in a loop, could overwrite it.
- The register to which a known value adds an offset is not used again either, because it is needed at each use of that value.
- A register that is only made for one instruction is free after that instruction.
- A register becomes free after the whole instruction, so a result never has the register of an operand.

`register_uses` counts the uses of each value in one pass before the function is lowered.

## Blocks

Each block gets a label, and the blocks are placed in the order of the bytecode. A block without a path to it is skipped. `reachable_blocks` finds these, without the rest of `block_dominance`.

A jump to the block that is placed directly after it is left out. The copies of its arguments stay.

A jump with arguments first copies them to the registers of the parameters. All copies count as done at the same time: `block 1(%2, %1)` can swap two values. `argument_copier` therefore chooses the order, and uses an extra register if the copies form a circle.

If a `branch` has arguments, it jumps to a small piece of code that copies them and then jumps to the block. The copies must not be done if the other side is chosen.

If the instruction directly before a `branch` is a comparison, and nothing else in the function uses its result, they become one `jump_if`. The condition is never turned around, because that is not the same for a comparison with NaN.

The same holds for a comparison directly before a `select`: they become one `select_if`. Every other `select` uses its `bool`, such as two that use the same comparison.

## Checks

Most instructions are one operation of the machine layer. These are not:

| Instruction | Lowered to |
|---|---|
| `copy_memory` `clear_memory` | a few loads and stores, or a call, see [Copying and clearing memory](#copying-and-clearing-memory) |
| `variable_address` `data_address` | a `constant` with the address |
| `slot_address` `function_address` | `slot_address` `code_address` |
| `call_external` | a call through memory or by the rules of C, see [External functions](external-functions.md#in-the-backend) |
| `call_runtime` | a call to an address in the table that the backend receives, see [Objects and ownership](objects-and-ownership.md). The first argument is the memory manager. Each runtime function that a program uses has one adapter with both addresses, as for [host functions](external-functions.md#calling-a-host-function), so they are not repeated at every call. |

### Copying and clearing memory

Most structs are small. A call to the C library takes longer than copying such a struct, and all registers that are still needed must be saved around it. A small size is therefore copied and cleared by the function itself:

| Size | Lowered to |
|---|---|
| a constant of 0 | nothing |
| a constant of at most 32 bytes | loads and stores |
| a larger constant, or a size that is not known | a call to `memmove` or `memset` of the C library |

The 32 bytes are `maximum_inline_copy_size` in the [limits](limits.md). From 64 bytes, `memmove` was as fast or faster in the measurement.

The bytes are divided into parts of 16, 8, 4, 2 or 1 bytes, which are an `i64` or smaller, or a `simd128` for 16:

1. The size of the first parts is the largest one that fits, and there are as many of them as fit.
2. If bytes are left, one more part ends at the last byte. It is the smallest part that contains them all, and can overlap the part before it.

| Size | Parts of `copy_memory`, with their distance |
|---|---|
| 8 | 8 at 0 |
| 12 | 8 at 0, 4 at 8 |
| 13 | 8 at 0, 8 at 5 |
| 16 | 16 at 0 |
| 24 | 16 at 0, 8 at 16 |
| 28 | 16 at 0, 16 at 12 |
| 32 | 16 at 0, 16 at 16 |

- A copy never needs more than two parts. All loads come before the first store. The result is then right if the source and target overlap, as the [bytecode](bytecode.md#memory) requires, and the last part can overlap the one before it.
- `clear_memory` uses parts of at most 8 bytes, so at most four. They all store the same register with 0. This needs no SIMD constant.
- An address that is [known](#known-values) is used with its distance in each load and store, as for a `load` and `store` of the bytecode. This includes a place in a stack slot.
- A part of 16 bytes can be used in every program, because every [supported processor](simd.md#registers-and-processors) has these registers.
- The bytecode does not change. The optimizer, the verifier and bytecode files therefore need nothing new, and a debug build becomes faster as well.
- In a release build, the optimizer first [divides the copies](../optimizer.md#copies-of-structs) of structs that can be in registers. What is left for the backend are copies from memory to memory, and structs that are only copied.
- The [size of a function](limits.md#size-of-a-function-and-a-program) still counts enough: a `copy_memory` counts as 4, which leaves room for 128 bytes of machine code, and a `clear_memory` as 3.

`memory_parts` divides a size into parts, and knows nothing about instructions. `memory_lowering` makes the code for them.

### Failed checks

A check becomes a `jump_if` or `jump_if_false` to a piece of code at the end of the function, so that the normal path has no jump. That code gives the error and the number of the position to `leave`:

```text
    jump_if_false %divisor -> failed
    ...
failed:
    number = 2
    jump division_failed
    ...
division_failed:
    call leave(division_by_zero, first position of the function + number)
```

- Each check only has the first two instructions of its own. The call of `leave` is shared by all checks of the function with the same error, because a function can have very many of them.
- The positions of all checks are in a list of the `machine_program`. The number in the code is counted from the first one of the function, so that it always fits in one instruction of ARM64.

`exit` calls `leave` in the same way, with the code.

`execution_state` is the memory that the generated code and C++ share: the limit of the stack, the place to return to, how the program ended, and the address of the last [check of a test](../../runtime/testing.md#position-of-a-check). Each `machine_program` has one. `leave_reason` knows what the values of `leave` mean.

## Constant data

The bytecode only contains the texts. `program_memory` puts all of them in one piece of memory, each with its [two numbers](strings.md#how-a-string-is-stored) in front of it and a null character after it.

- It is ordinary memory, apart from the machine code: the generated code changes the counts, and never runs it.
- Each text starts at a multiple of 8, so that its numbers are aligned.
- The number of characters is counted once, when the program is loaded. A text that is not valid UTF-8 is a mistake in the compiler, and gives a `backend_exception`.
- It has one text for each number in the bytecode. The compiler takes care that equal texts have the same number.
- It is not counted in the [memory of the program](../../runtime/memory.md#showing-and-limiting-memory), as the machine code.

## Position of a call

An error inside a called function has to report the line of the call. For each call, a table contains a place in the code after it and its position, in the order of the code. The address to which a function returns is then enough to find the position. This costs no time while the program runs.

- `asmjit` can place instructions between a call and the label that follows it. The position is therefore that of the first entry at or after the address, and not only one with exactly that address.
- The small function for a [call from C++](#calls-from-c) also has an entry, with line 0.
- The check of the stack uses this table, and so does a function that [reports at the caller](functions-as-values.md#position-of-an-error). The runtime uses it for the [position of a check](../../runtime/testing.md#position-of-a-check) in a test.

## Stack

Each function has a [check in front of it](machine-layer.md#check-of-the-stack). If there is no room on the stack, the error is `calls_too_deep`, with the position of the call.

- The size in the check is that of the stack slots of the function. How much `asmjit` needs for registers is not known yet at that moment.
- The limit is therefore 128 KiB above the real end of the stack. That leaves room for these registers, and for C functions.
- A function with more than 768 KiB of stack slots always gives the error, and its body is not generated. This is one of the [limits](limits.md) that are the same on every platform.

The runtime determines the limit, because that depends on the operating system. Windows only gives a thread the next page of its stack when the page before it has been used, and `asmjit` does not take care of that for a large function. On Windows, the runtime therefore uses each page up to the limit once, before the first call.

## Calls from C++

`call` passes the arguments through memory. For each signature, the backend generates one small function that loads them, calls the function and stores the results. It is made with the machine layer, so it needs no code of its own for each processor. `call` starts it through [`enter`](machine-layer.md#entering-and-leaving).

## Classes

| Folder | Class | Responsibility |
|---|---|---|
| `compiler/backend` | `program_memory` | The memory of the module variables and constant data, with the address of each |
| | `execution_result`, `execution_error` | Only data |
| `compiler/backend/targets/native` | `machine_code_generator` | The entry point: lowers all functions, and puts the parts of the `machine_program` together |
| | `machine_program` | Owns the code and its memory, and runs functions |
| | `leave_reason` | The meaning of the two values of `leave` |
| | `call_positions` | The table with the position of each call |
| `compiler/backend/targets/native/lowering` | `function_lowering` | One function: its registers, slots and blocks |
| | `lowering_context`, `program_lowering_context` | What all parts share for one function, and for the program |
| | `parameter_passing` | Puts parameters in memory if there are more than 31, and passes the object of a function value |
| | `call_slot_sizes` | How much of the stack the calls of a function need, which counts in the check of the stack |
| | `runtime_call_adapter` | The adapter of each function of the runtime |
| | `register_types` | The type in the machine layer for each type of the bytecode |
| | `instruction_lowering` | Chooses the class for an instruction, and does nothing else |
| | `constant_lowering`, `memory_lowering`, `integer_lowering`, `float_lowering`, `comparison_lowering`, `conversion_lowering`, `check_lowering`, `call_lowering`, `block_end_lowering` | One for each [domain](code-organisation.md#domains) |
| | `known_values` | What is [known](#known-values) about each register of the bytecode |
| | `memory_parts` | The [parts](#copying-and-clearing-memory) in which a small size is copied or cleared |
| | `register_uses`, `register_pool` | How often each value is used and whether that is in one block, and the registers that can be [used again](#using-a-register-again) |
| | `select_lowering` | A `select`, and the comparison that it is joined with |
| | `argument_copier` | The copies for the parameters of a block |
| | `failure_exits` | The pieces of code at the end of a function that call `leave` |
| | `entry_lowering` | The small function for each signature that C++ calls |
| `compiler/backend/targets/native/machine` | `machine_code` | The access to all operations, and the `CodeHolder` |
| | `machine_type`, `machine_register`, `machine_constant`, `machine_label`, `machine_slot`, `machine_signature`, `machine_function`, `comparison_kind`, `stack_check`, `execution_state` | Only data |
| | `executable_code` | Owns the finished code, and starts it through `enter` |
| | `machine_state`, `code_memory`, `processor_registers` | The connection with `asmjit`. Only the machine layer includes these. |
| | `value_operations`, `integer_operations`, `float_operations`, `comparison_operations`, `conversion_operations`, `control_operations`, `function_operations` | One for each group of [operations](machine-layer.md#operations) |
| | `program_entry` | `enter` and `leave` |
| | `stack_check_operations` | The check in front of a function |

In the folders of the processors, an operation of several steps gets a file of its own. For x64, these are `signed_division`, `unsigned_to_float`, `float_to_integer` and `float_selection`. `constant_operand` decides for each processor whether a constant fits in an instruction.

## Building

`asmjit` is added with `add_subdirectory` as a static library, without `ujit` and without the code for other processors. Its headers are included as system headers, so that our warnings do not apply to them.

## Order of building

Each step contains the code for both processors. It is tested on macOS before the next one starts, and later on Windows. How that is done is in the [instructions for testing on both platforms](../../../agent/platform-testing.md).


1. `asmjit` in the build, `enter` and `leave`, a function that returns a constant, and the check in front of it. These are the parts that are the least certain.
2. Values, memory and integers, with their lowering.
3. Floating point and conversions.
4. Comparisons, blocks and checks.
5. Calls, the positions and the error for calls that are too deep.

`load`, `run` and the texts of errors belong to the runtime, which is designed after this.

## Tests

| Folder | Tests |
|---|---|
| `tests/backend/machine` | The [operations](machine-layer.md#tests), without bytecode |
| `tests/backend` | Bytecode made with the `function_builder` is run, and the result is compared. One test file for each class with logic. The checks of the stack use a low limit, so that they do not depend on the size of a real stack. |

For [copying and clearing memory](#copying-and-clearing-memory), these always include:

- each size from 0 to 33, and 64, as a constant and as a size that is not known. The bytes directly before and after the target must not change.
- for each of these sizes, a source and target that overlap in both directions, and that are the same
- a source and target in a stack slot, at a distance from the start of it, and behind large stack slots
- an address that is not aligned
- a value that is still needed after the copy
