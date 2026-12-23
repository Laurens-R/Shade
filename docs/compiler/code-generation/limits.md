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
| Size of a program | 4,194,304 instructions and operands | A call of ARM64 reaches 128 MB. x64 reaches 2 GB. | a compile error |
| Stack for Shade | 768 KiB | A thread has 1 MiB on Windows, and the main thread 8 MiB on macOS. | the runtime error for [calls that are too deep](../../language/functions.md#calling-a-function) |
| Stack slots of one function | 768 KiB | the stack for Shade | the same runtime error when it is called |
| Parameters of a function | none | `asmjit` allows 32 on every platform. More are passed [in memory](machine-layer.md#functions-and-calls). | |
| Length of a [chain](../../language/expressions.md#errors) | 128 parts | a choice | a compile error |
| [Levels](../../language/generics/declarations.md#limits) of generic types and functions | 64 | a choice | a compile error |
| Length of the full name of an instance | 65,536 characters | a choice | a compile error |

## Size of a function and a program

- The size is counted after the emitter and before the optimizer. A debug and a release build therefore accept the same programs.
- The operands of an instruction, the arguments for its blocks, and the instruction itself each count as one.
- The module-level statements of all modules are one function, the start function. Its error is at the first module-level statement.
- On ARM64, one of these takes at most about 17 bytes of machine code. This was measured on 2026-12-23 with the instructions that need the most code, and also with more values than there are registers. The largest function is therefore about 550 KB, a little over half of what is possible.
- A test generates a function of the largest size on every platform.

## Stack

- The 768 KiB are what is left of 1 MiB, after 128 KiB for the host and 128 KiB for C functions and the registers that a function saves.
- The 768 KiB start where the host calls Shade, and not at the start of the thread. The room that the host uses itself does not count.
- If the thread has less room left than that, the end of the stack is the limit.
- How many calls fit is still not exactly the same everywhere, because each processor needs a different amount of stack for the registers of a function.
