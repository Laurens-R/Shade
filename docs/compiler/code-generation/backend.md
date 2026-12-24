# Backend

The backend turns [bytecode](bytecode.md) into machine code that can be run. It uses the [machine layer](machine-layer.md) for everything that differs for each processor. Its place between the other projects is in [Organisation of the code](code-organisation.md#projects).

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

Each register of the bytecode gets one `machine_register`.

## Blocks

Each block gets a label, and the blocks are placed in the order of the bytecode. A block without a path to it is skipped.

A jump with arguments first copies them to the registers of the parameters. All copies count as done at the same time: `block 1(%2, %1)` can swap two values. `argument_copier` therefore chooses the order, and uses an extra register if the copies form a circle.

If a `branch` has arguments, it jumps to a small piece of code that copies them and then jumps to the block. The copies must not be done if the other side is chosen.

## Checks

Most instructions are one operation of the machine layer. These are not:

| Instruction | Lowered to |
|---|---|
| `copy_memory` `clear_memory` | a call to `memmove` or `memset` of the C library |
| `variable_address` `data_address` | a `constant` with the address |
| `slot_address` `function_address` | `slot_address` `code_address` |
| `call_external` | a call through memory or by the rules of C, see [External functions](external-functions.md#in-the-backend) |
| `call_runtime` | a call to an address in the table that the backend receives, see [Objects and ownership](objects-and-ownership.md). The first argument is the memory manager. Each runtime function that a program uses has one adapter with both addresses, as for [host functions](external-functions.md#calling-a-host-function), so they are not repeated at every call. |

### Failed checks

A check becomes a `jump_if` to a piece of code at the end of the function, so that the normal path has no jump. That code gives the error and the number of the position to `leave`:

```text
    jump_if equal %divisor, 0 -> failed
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

`execution_state` is the memory that the generated code and C++ share: the limit of the stack, the place to return to, and how the program ended. Each `machine_program` has one. `leave_reason` knows what the values of `leave` mean.

## Position of a call

An error inside a called function has to report the line of the call. For each call, a table contains a place in the code after it and its position, in the order of the code. The address to which a function returns is then enough to find the position. This costs no time while the program runs.

- `asmjit` can place instructions between a call and the label that follows it. The position is therefore that of the first entry at or after the address, and not only one with exactly that address.
- The small function for a [call from C++](#calls-from-c) also has an entry, with line 0.
- In part 1, only the check of the stack uses this table.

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
| `backend` | `machine_code_generator` | The entry point: lowers all functions, and puts the parts of the `machine_program` together |
| | `machine_program` | Owns the code and its memory, and runs functions |
| | `program_memory` | The memory of the module variables and constant data, with the address of each |
| | `execution_result`, `execution_error` | Only data |
| | `leave_reason` | The meaning of the two values of `leave` |
| | `call_positions` | The table with the position of each call |
| `backend/lowering` | `function_lowering` | One function: its registers, slots and blocks |
| | `lowering_context`, `program_lowering_context` | What all parts share for one function, and for the program |
| | `parameter_passing` | Puts parameters in memory if there are more than 32 |
| | `call_slot_sizes` | How much of the stack the calls of a function need, which counts in the check of the stack |
| | `runtime_call_adapter` | The adapter of each function of the runtime |
| | `register_types` | The type in the machine layer for each type of the bytecode |
| | `instruction_lowering` | Chooses the class for an instruction, and does nothing else |
| | `constant_lowering`, `memory_lowering`, `integer_lowering`, `float_lowering`, `comparison_lowering`, `conversion_lowering`, `check_lowering`, `call_lowering`, `block_end_lowering` | One for each [domain](code-organisation.md#domains) |
| | `argument_copier` | The copies for the parameters of a block |
| | `failure_exits` | The pieces of code at the end of a function that call `leave` |
| | `entry_lowering` | The small function for each signature that C++ calls |
| `backend/machine` | `machine_code` | The access to all operations, and the `CodeHolder` |
| | `machine_type`, `machine_register`, `machine_label`, `machine_slot`, `machine_signature`, `machine_function`, `comparison_kind`, `stack_check`, `execution_state` | Only data |
| | `executable_code` | Owns the finished code, and starts it through `enter` |
| | `machine_state`, `code_memory`, `processor_registers` | The connection with `asmjit`. Only the machine layer includes these. |
| | `value_operations`, `integer_operations`, `float_operations`, `comparison_operations`, `conversion_operations`, `control_operations`, `function_operations` | One for each group of [operations](machine-layer.md#operations) |
| | `program_entry` | `enter` and `leave` |
| | `stack_check_operations` | The check in front of a function |

In the folders of the processors, an operation of several steps gets a file of its own. For x64, these are `signed_division`, `unsigned_to_float` and `float_to_integer`.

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
