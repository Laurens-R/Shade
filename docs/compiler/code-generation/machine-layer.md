# Machine layer

The machine layer generates machine code for the processor that the program runs on. It gives basic operations, such as "add these two registers", and hides how each processor does that. For its role, see [Code generation](../code-generation.md#machine-layer). The code that uses it is described in [Backend](backend.md).

## Boundaries

- Only the machine layer uses `asmjit`. No header that other code includes contains a type of `asmjit`.
- It knows nothing about the bytecode or about Shade: no checks, runtime errors or strings.
- Each operation has one result, which is the same on every processor. What is undefined is written in this document.
- It does not optimize. Each operation becomes the instructions that it needs on its own. Which operation is used, such as an `add` with a constant, is a choice of the [backend](backend.md#known-values).

## Processors

There is one header for each group of operations, and one `.cpp` file for each processor:

```text
compiler/backend/targets/native/machine/integer_operations.hpp           the operations, the same for every processor
compiler/backend/targets/native/machine/arm64/integer_operations.cpp     how ARM64 does them
compiler/backend/targets/native/machine/x64/integer_operations.cpp       how x64 does them
```

| Processor | Operating system | Tested |
|---|---|---|
| ARM64 | macOS | on every change |
| x64 | Windows | later, on a separate machine. Until then, the code is only compiled. |

The code for both processors is written at the same time. An operation is only finished for x64 when its tests have run on Windows.

An operation that is the same with `asmjit` on both processors, such as a call, has one `.cpp` file in `compiler/backend/targets/native/machine`.

CMake adds only the folder of the processor that it builds for. There are therefore no virtual functions, no `#if` for a processor, and no second code path outside these two folders. An operation that is missing for a processor is an error of the linker.

The code uses only instructions that every processor of its kind has: SSE2 for x64, and the base instructions with floating point for ARM64. The only exception is a program with [SIMD types](simd.md#registers-and-processors), which needs AVX2 on x64.

### Which part of asmjit

The layer uses the `Compiler` of `asmjit`, which chooses the real registers. `asmjit` 1.25.0 also has `ujit`, a layer of its own for both processors. That is not used:

- It is made for calculations with vectors. It has no signed division, no conversion from an unsigned integer or with limits, and no calls.
- Our own operations stay stable if `asmjit` changes `ujit`.

## Registers

| Type | Used for |
|---|---|
| `i8` `i16` `i32` `i64` | integers, without a sign of their own |
| `f32` `f64` | floating-point numbers |
| `simd128` `simd256` | [SIMD values](simd.md#machine-layer) |

- A `machine_register` is a number with a type. There is no limit to how many there are, and each can get a value more than once.
- Only the bits of the type itself are defined. The bits above an `i8`, `i16` or `i32` in the real register can be anything. An operation that depends on them, such as a division or a comparison, extends its operands first.

## Operations

One object gives access to all groups, as the `function_builder` does for the bytecode: `code.integers.add(result, left, right)`. The first parameter is the register that gets the result.

### Values and memory

| Operation | Effect |
|---|---|
| `constant` | gives a register a fixed value, also for floating point |
| `copy` | copies a register to another one of the same type |
| `load` `store` | reads or writes a value at an address plus a fixed offset. The address does not have to be aligned. |
| `slot_address` | the address of a place on the stack |
| `load_slot` `store_slot` | reads or writes a value at a place on the stack plus a fixed offset, without a register for the address |
| `code_address` | the address of a function in the same program. It is read from memory, because ARM64 can only refer directly to code within 1 MB. |
| `element_address` | an address plus an index multiplied by a fixed size |

### Integers

| Operation | x64 | ARM64 |
|---|---|---|
| `add` `subtract` `multiply` `negate` | one instruction | one instruction |
| `bitwise_and` `bitwise_or` `bitwise_xor` `bitwise_not` | one instruction | one instruction |
| `shift_left` `shift_right_signed` `shift_right_unsigned` | the number of positions must be in `cl` | one instruction |
| `divide_signed` `remainder_signed` | uses `rax` and `rdx`, and stops the program if the smallest number is divided by -1. The layer therefore handles the divisor -1 separately. | `sdiv`, and `msub` for the remainder |
| `divide_unsigned` `remainder_unsigned` | uses `rax` and `rdx` | `udiv`, and `msub` |

- For an `i8` and `i16`, the operands of a right shift and a division are extended first. The number of positions of a shift is limited to 3 or 4 bits by the layer, because the processors use 5.
- Division by 0 is undefined. The smallest number divided by -1 gives that same number, with a remainder of 0.

#### Constants

`add`, `subtract`, `compare`, `jump_if` and `select_if` for integers also accept a `machine_constant` as the right operand. Every value is allowed. How much fits in an instruction differs for each processor, so the layer itself uses a register if it does not fit:

| Processor | Fits in the instruction |
|---|---|
| ARM64 | 0 to 4095, and a multiple of 4096 up to 4095 times |
| x64 | a number of 32 bits with a sign |

For an `i8` and `i16`, the constant is extended in the same way as the register that it is compared with. The distance of `load_slot` and `store_slot` has no limit for the backend either. ARM64 can only reach the complete stack frame if the place is aligned for the value. If the distance is not a multiple of its size, or the slot has a smaller alignment, the layer puts the address in a register.

### Floating point

`add`, `subtract`, `multiply`, `divide` and `negate` are one instruction, except that x64 changes the sign with a bit operation. `remainder` calls `fmod` or `fmodf` of the C library, which is exact on every platform. A multiplication and an addition are never combined.

The calculations use the rounding of the thread. A host that changes the rounding mode must put it back before it calls Shade.

### Comparisons

`compare` gives an `i8` that is 0 or 1. `jump_if` jumps to a label if the comparison is true, without a register for the result. Both receive the kind of comparison:

- for integers: `equal`, `not_equal`, `less_signed`, `less_equal_signed`, `less_unsigned`, `less_equal_unsigned`
- for floating point: `equal`, `not_equal`, `less`, `less_equal`. With NaN, only `not_equal` is true. x64 reports NaN with a flag of its own, so `equal` and `not_equal` need two conditions there.

#### Choosing a value

`select` gives the first of two values if an `i8` is 1, and the second one if it is 0. Any other number is undefined. `select_if` receives a comparison instead, as `jump_if` does, so that no register is needed for its result. The values have the same type, and their bits do not change. No processor jumps for this:

| Values | x64 | ARM64 |
|---|---|---|
| integers | `cmovcc` | `csel` |
| floating point | a mask, see below | `fcsel` |

For integers on x64:

- The result first gets one of the values with a `mov`. The `cmovcc` then replaces it by the other one if its condition holds. `select` uses `test` and `cmovne`, and `select_if` uses `cmp` or `ucomiss`/`ucomisd` with the condition that `jump_if` uses for the same comparison.
- `cmovcc` does not exist for 8 bits. An `i8` and `i16` use the one for 32 bits, because the bits above the type are not defined anyway.
- `equal` and `not_equal` for floating point need two conditions, and therefore two `cmovcc`. For `equal`, the result starts with the first value, and `cmovne` and `cmovp` both replace it by the second one. For `not_equal`, it starts with the second value, and both replace it by the first one.

For floating point on x64, because `cmovcc` cannot use these registers:

- A mask has all bits set if the first value is chosen, and none otherwise. The result is `(first and mask) or (second and not mask)`, with `andps`, `andnps` and `orps`.
- If `select_if` compares floating-point numbers of the same type as the values, `cmpss` or `cmpsd` gives the mask directly. They treat NaN as `compare` does, so one instruction is enough for each kind of comparison.
- Otherwise the condition is first extended to 0 or 1 in an integer register with the size of the values. `neg` makes the mask of it, which is then copied with `movd` or `movq`.

The operands of `select_if` for an `i8` and `i16` are extended first, as for `compare`. It also accepts a [constant](#constants) as the right operand.

### Conversions

| Operation | x64 | ARM64 |
|---|---|---|
| `extend_signed` `extend_unsigned` `truncate` | one instruction | one instruction |
| `signed_to_float` | one instruction, after extending to 32 bits | the same |
| `unsigned_to_float` | extended to 64 bits and converted as signed. For a large `u64`, the number is halved first, in a way that keeps the rounding correct. | one instruction |
| `float_to_signed` `float_to_unsigned` | NaN first becomes 0. For at most 32 bits, the limits are applied before the conversion to an `i64`. For 64 bits, the limits are applied to the result. | `fcvtns` or `fcvtnu`, which already give the limit, and 0 for NaN. For an `i8` and `i16`, the limits are applied afterwards. |
| `float_extend` `float_truncate` | one instruction | one instruction |

### SIMD

See [SIMD](simd.md#operations).

### Control

| Operation | Effect |
|---|---|
| `create_label` `place_label` | a place in the code of a function that can be jumped to |
| `jump` | jumps to a label |
| `jump_if_true` `jump_if_false` | jumps if an integer is not 0, or if it is 0. For an `i32` or `i64`, this is one instruction on ARM64. |
| `return_values` | ends the function |

### Functions and calls

| Operation | Effect |
|---|---|
| `begin_function` `end_function` | a function with a signature of machine types |
| `call` | calls a function of the same program |
| `call_address` | calls the function at an address, with the same rules as `call` |
| `call_c` | calls an existing C function at an address |
| `return_address` | the address to which the current function returns. The function then keeps the frame pointer, directly behind which this address is stored. |
| `store_return_address` | stores that address in the `execution_state`, for the [position of a check](../../runtime/testing.md#position-of-a-check) |

- All functions of a program are in one `CodeHolder`, so that they can call each other directly.
- Functions of Shade use the rules of C for their parameters too, so there is only one kind of call. `asmjit` knows these rules for each operating system, such as the 32 bytes that Windows wants to be free above the return address.
- Two results are returned in the first two registers for a result. A C function never has that, so it only holds between functions of Shade. A signature of `asmjit` has one result, so the second one is added to its details. This works on ARM64, and still has to be tested on x64.
- `asmjit` allows 32 parameters. One is kept free for the [object](functions-as-values.md#the-object-parameter) of a function value. If a function has more than 31, the caller puts all from the 31st on in memory on its own stack, and passes the address of that memory as the 31st parameter. All calls in a function share one slot for this.
- A function can be called with one more integer than it has parameters, which it ignores. The rules of C allow this on every platform: the caller cleans up the stack, and the last argument does not change the place of the others.
- An existing C function also needs the sign of small integers, and has other rules for the stack and for variable arguments. `call_c` does this, see [External functions](external-functions.md#in-the-machine-layer).

### Check of the stack

`begin_function` can place a few instructions in front of a function, which check the room on the stack. Every call goes to these instructions first.

- They compare the stack pointer, minus a fixed size, with a limit in memory. If there is no room, they jump to `leave` with the address of the caller.
- They run before the function has saved or changed anything. They only use registers that a C function can change and that contain no parameter: `x16` and `x17`, or `r10` and `r11`.
- `asmjit` only assigns registers inside a function, so these instructions can be written directly in front of it.

### Large stack frames

A load or store of ARM64 only reaches 4095 times the size of its value from the stack pointer. `asmjit` places the registers that do not fit in the processor after the stack slots, and uses that distance without a check. The layer solves this without a change to `asmjit`, in `large_frame_operations`:

- If a function can use more than 4095 bytes of the stack, `x16` and `x17` stay free. The slots count for that, and the size of every other register, because each of them can need a place on the stack.
- `far_memory_pass` runs after the registers have been chosen. A load or store that is too far away first gets its address in `x16`, with an `add` for the part of the distance above 4095. `x17` is only used if `x16` itself is stored.
- Other functions do not change.

An instruction of x64 reaches 2 GB from the stack pointer, so nothing is needed there.

### Parameters on the stack with a frame pointer

If a function of ARM64 keeps the frame pointer, `asmjit` 1.25.0 reads a parameter that stays on the stack from the wrong place: it does not count the other registers that the function has saved. `stack_parameter_pass` corrects that distance after the registers have been chosen. It is only added if `return_address` is used. For x64, the distance is right.

## Entering and leaving

The two values that `leave` gets, a reason and a detail, are stored in the `execution_state`. What they mean is up to the code that uses the machine layer.

Two small pieces of code are written directly with the assembler of `asmjit`, for each processor. Together with the check of the stack, they are the only code with real registers, and therefore with the rules of an operating system: on Windows, a function must also keep `rdi`, `rsi` and `xmm6` to `xmm15`.

| Code | What it does |
|---|---|
| `enter` | Called by C++. Saves the registers that a C function must keep, and the stored place of an earlier call. Stores the stack pointer as the place to return to, calls the code, puts everything back and returns. |
| `leave` | Called by generated code. Gives the stack pointer the stored value, and continues at the end of `enter`. It never returns to its caller. |

A function calls `leave` as an ordinary function, so the `Compiler` of `asmjit` does not have to know that something special happens.

`enter` and `leave` skip every function in between. There can be no C++ function between them, because an exception of the host is caught before it reaches generated code, see [Runtime errors](../code-generation.md#runtime-errors).

`leave` does not use `longjmp`. On Windows, that function goes through all functions in between, and needs information about them that `asmjit` does not make.

## Memory for the code

`JitRuntime` of `asmjit` gives the memory for the code, and makes it executable. On macOS, a host with the hardened runtime needs the entitlement `com.apple.security.cs.allow-jit`.

## Errors

An error of `asmjit` is a mistake in the backend, and never in the program. An error handler stores the first one, because an exception cannot pass through `asmjit`. After all operations, it becomes a `backend_exception` with the text of `asmjit`. Only a lack of memory is different: it gives a `std::bad_alloc`.

## Tests

`tests/backend/machine` tests each operation without bytecode. A test makes a small function, runs it, and compares the result with a calculation in C++. The same tests run on every processor, without conditions for a platform. They always include:

- the smallest and largest value of each type, 0 and -1
- registers with other values in the undefined bits
- NaN, infinity, -0, and values exactly halfway between two integers
- enough values at the same time that some do not fit in real registers
