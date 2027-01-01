# Code generation

This document describes how a program that has been checked by the [code analysis](code-analysis.md) becomes machine code. It only describes the parts and the boundaries between them. The details are in separate documents:

| Document | Contents |
|---|---|
| [Bytecode](code-generation/bytecode.md) | the parts of a program, the types and all instructions |
| [Bytecode file](code-generation/bytecode-file.md) | how a program in bytecode is stored in a file |
| [Organisation of the code](code-generation/code-organisation.md) | the folders, the classes and how they depend on each other |
| [Translation](code-generation/translation.md) | how each part of the language becomes bytecode, and the order in which it is built |
| [Structs, arrays and references](code-generation/structs-and-references.md) | the same for part 3: enums, structs, fixed arrays, `ref` and `ptr` |
| [Objects and ownership](code-generation/objects-and-ownership.md) | the same for part 4: `new`, destructors, moving and dynamic arrays |
| [Strings](code-generation/strings.md) | the same for part 5 |
| [Functions as values](code-generation/functions-as-values.md) | the same for part 6: function values and lambdas |
| [SIMD](code-generation/simd.md) | SIMD types, from the emitter to the machine layer |
| [Optimizer](optimizer.md) | step 2: how the bytecode becomes better bytecode |
| [Backend](code-generation/backend.md) | how bytecode becomes machine code that can be run |
| [Machine layer](code-generation/machine-layer.md) | the basic operations, and how each processor does them |
| [Limits](code-generation/limits.md) | the largest sizes, which are the same on every platform |
| [External functions](code-generation/external-functions.md) | how functions of the host and of C are called |

Shade is always compiled to machine code, and never interpreted. The machine code is only made in memory, and runs inside the [runtime](../runtime/readme.md). All code is generated before the first statement of the program runs. This is also the case for a [standalone program](../runtime/standalone-programs.md), which is stored as bytecode.

## Steps

| # | Step | Input | Output |
|---|---|---|---|
| 1 | Emit | the program structure with its AST | bytecode |
| 2 | Optimize | bytecode | bytecode |
| 3 | Lower | bytecode | operations of the machine layer |
| 4 | Machine layer | its operations | machine code for x64 or ARM64, made with `asmjit` |

No code is generated if the program has an error, and templates of generic code are skipped.

Step 2 is optional. A debug build skips it. The program must give the same results with and without it. Only [how deep calls can go](optimizer.md#1-calls-replaced-by-the-function) and [what the host can find and create](optimizer.md#what-the-host-loses) may differ.

## Bytecode

The bytecode is an intermediate language. It exists to be optimized, and to be handed over to the steps that make machine code.

- It contains everything that Shade prescribes, such as checks, moves and the release of values. The steps after it do not need to know the rules of the language.
- It is the same for every platform.
- It is a data structure in memory. It can be stored in a [file](code-generation/bytecode-file.md), of which the format is separate from this structure.

### Form

- A function consists of basic blocks. Only the last instruction of a block can jump, branch or return.
- Values are in virtual registers with a type. There is no limit to their number, and each one gets its value exactly once (SSA).
- A block can have parameters. Where several paths join, each jump passes its values as arguments for them.
- A local variable starts as a place on the stack. An optimization moves it to registers where possible, so step 1 does not have to do that.

### Values

| Value in Shade | In the bytecode |
|---|---|
| number, `bool`, enum, `ptr`, [SIMD value](code-generation/simd.md) | one register |
| `ref`, `string`, dynamic array | two registers: the address, and the size or length |
| function value | two registers: the [call address and the object address](function-values.md#the-value) |
| struct, fixed array | in memory, with the [layout](../language/types/layout.md) of the language |

In memory, a value of two registers takes 16 bytes, as the layout prescribes.

### Checks

A check that can cause a runtime error, such as for null, for the bounds of an array and for a division by zero, is an instruction of its own. The optimizer can combine or remove checks if that does not change the result. Step 3 turns what is left into a comparison and a jump.

Each instruction that can cause a runtime error has the position in the source that the [error](../language/readme.md#error-states) reports.

## Machine layer

The machine layer is a small set of basic operations, such as moving a value between a register and a memory address. For each operation, it generates the instructions of the platform that the program runs on.

- It is the only part that uses `asmjit`, and the only part that differs for each platform. There is one code path up to this layer.
- It does not know anything about Shade.
- Each operation has one defined result, which is the same on every platform.
- It uses virtual registers. The compiler layer of `asmjit` chooses the real ones.
- It must be stable, so that the steps before it can change without changes to the generation of machine code.

### Calling C functions

- The machine layer determines the registers and the places on the stack, as the platform prescribes. No separate adapter is generated, see [External functions](code-generation/external-functions.md#in-the-machine-layer).
- The rules of each platform are only in the machine layer.
- The tests call functions that are built by the C compiler, on each platform.

## Runtime errors

`asmjit` does not support unwinding, so a C++ exception cannot pass through generated code. A runtime error and `exit` therefore leave it as follows:

1. When the host calls Shade, the place to return to is stored.
2. If a function of the host throws an exception, the code that calls it catches it.
3. After a runtime error, `exit` or a caught exception, the code jumps to the stored place. This skips all functions in between. That is allowed, because [no destructor in Shade runs](../runtime/host-interface.md#end-of-the-program) after it.
4. From there, it continues as a C++ exception or a result of `run`, see [Errors and `exit`](../runtime/host-interface.md#errors-and-exit).

If the host and Shade call each other several times, this happens for each time that the host called Shade.

The positions in the source are stored in a table next to the code, so they do not cost time while the program runs.

## Runtime environment

The generated code uses the runtime for everything that it needs while running:

- **Memory:** every allocation and release goes through the runtime, so that allocations can be traced.
- **Data:** the runtime stores data of the program, such as the text of strings.
- **Stack:** the generated code uses the native stack of the thread. Each function first checks whether there is enough room left. If not, it is the runtime error for [calls that are too deep](../language/functions.md#calling-a-function).
