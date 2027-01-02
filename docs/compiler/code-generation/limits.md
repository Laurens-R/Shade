# Limits

Platforms do not have the same limits. Shade always uses the lowest one, on every platform. A program that works on one platform is then not refused by another one.

- Every limit is a constant in `shared/limits.hpp`, and never comes from the platform itself. No other file contains the number, so all code uses the same one, and a limit is changed in one place.
- That file also contains what the platforms can do. If a limit is changed to a value that does not work on one of them, the project no longer compiles.
- This documentation, and some tests, contain the numbers themselves. If a limit changes, they must change too.
- A limit is counted in something that is the same on every platform, such as instructions of the bytecode. The size of the machine code is not.
- If a new platform has a lower limit, the limit becomes lower for all.

| Limit | Value | Determined by | If it is exceeded |
|---|---|---|---|
| Size of a function | 32,768 instructions and operands of the bytecode | A conditional jump of ARM64 reaches 1 MB of machine code. x64 reaches 2 GB. | a compile error at the function |
| Size of a program | 4,194,304 instructions and operands, and 8 more for each function | A call of ARM64 reaches 128 MB. x64 reaches 2 GB. | a compile error |
| Stack for Shade | 768 KiB | A thread has 1 MiB on Windows, and the main thread 8 MiB on macOS. | the runtime error for [calls that are too deep](../../language/functions.md#calling-a-function) |
| Stack slots of one function | 768 KiB | the stack for Shade | the same runtime error when it is called |
| Temporary place on the stack for [replacing a value](objects-and-ownership.md#large-temporary-places) | 4 KiB | a choice: the time for requesting a block is small compared with copying more than this | the value is in a block of the memory manager |
| Bytes that a function [copies or clears itself](backend.md#copying-and-clearing-memory) | 32 | a choice: measured on ARM64, `memmove` takes longer for 16 and 32 bytes, and not for 64 | `memmove` or `memset` does it |
| Stack slots that the [macros](../optimizer.md#macros) in one function add to it | 4 KiB together | a choice: a function that calls itself can then still go up to 192 levels deep | the call of the macro stays a call, with a warning |
| Stack slots of a function together with those of the [calls that are replaced](../optimizer.md#stack-of-the-caller) in it | 512 KiB | a choice: enough less than the stack for Shade, so that the function can still run | the call stays a call, with a warning if it is one of a macro |
| Parameters of a function | none | `asmjit` allows 32 on every platform, of which one is for the [object](functions-as-values.md#the-object-parameter) of a function value. More are passed [in memory](machine-layer.md#functions-and-calls). | |
| Variables of modules | 1 GiB together | a choice: less than any supported computer has | a compile error at the first variable that does not fit |
| Values for a C function | 32 parameters, or arguments with `...`. A struct counts as 4, also as a result. | `asmjit` allows 32. A C function cannot get the rest in memory. | a compile error |
| Length of a text that the compiler [calculates](strings.md#limits) | 16 MiB | a choice | a compile error |
| Length of a [chain](../../language/expressions.md#errors) | 128 parts | a choice | a compile error |
| [Levels](../../language/generics/declarations.md#limits) of generic types and functions | 64 | a choice | a compile error |
| Length of the full name of an instance | 65,536 characters | a choice | a compile error |

## Size of a function and a program

- The size is counted after the emitter and before the optimizer. A debug and a release build therefore accept the same programs.
- The operands of an instruction, the arguments for its blocks, and the instruction itself each count as one. A `simd_shuffle` of 256 bits counts as [3 more](simd.md#limits).
- For the size of a program, each function also counts as 8, because its start and end need machine code as well: 56 bytes for an empty function on ARM64, and more if it saves registers. This does not count for the size of the function itself.
- The error for a function is at the closing `}` of its body. An instance of a generic function has no place of its own, so its error is where it is used first.
- The module-level statements of all modules are one function, the start function. Its error is at the first module-level statement.
- The function for a [function type that the host can use](functions-as-values.md#values-that-the-host-makes) is only too large if the type has thousands of parameters. It has no place in the source, so the line of its error is 0.
- The error for a program that is too large has no place in the source, so its line is 0.
- On ARM64, one of these takes at most 32 bytes of machine code. The largest function is therefore about 1 MB, which is just possible. These are the instructions that need the most code, measured on 2026-12-24 with functions of the largest size:

| Function with only | Bytes for each one | The same with large stack slots |
|---|---|---|
| host calls with a result that is not used | 24 | 32 |
| host calls without a result | 20 | 24 |
| jumps that all pass the same 500 constants of 64 bits, measured on 2026-12-25 | 27 | 27 |
| C calls without arguments | 16 | 16 |
| calls of the runtime that store their position | 10 | 12 |
| checks of a divisor | 10 | 10 |
| calls of the runtime without arguments | 4 | 4 |

- A call of a C function with structs as parameters takes up to 51 bytes for each one. That does not happen in a compiled program, because the compiler also makes a copy of each struct. The calls that were measured there take at most 14 bytes for each one, and at most 26 with a struct as result.
- A constant takes no code itself. Each instruction that uses it makes it again, see [Known values](backend.md#known-values).
- Tests generate functions of the largest size on every platform, also one with only host calls, and one with only jumps that pass constants.

## Stack

- The 768 KiB are what is left of 1 MiB, after 128 KiB for the host and 128 KiB for C functions and the registers that a function saves.
- The 768 KiB start where the host calls Shade, and not at the start of the thread. The room that the host uses itself does not count.
- The limit is always a multiple of 16, just like the stack pointer. Otherwise it would depend on how the C++ compiler has built the runtime whether the last call still fits.
- If the thread has less room left than that, the limit is 64 KiB above the end of its stack. The operating system needs the last pages to notice that a stack is full.
- How many calls fit is still not exactly the same everywhere, because each processor needs a different amount of stack for the registers of a function.
- The stack slots of a function are counted with their alignment, by `get_stack_size` of `bytecode_size`, together with the room for its [SIMD registers](simd.md#backend). The backend and the [optimizer](../optimizer.md#stack-of-the-caller) both use it. One slot can therefore be at most 768 KiB minus its alignment.
