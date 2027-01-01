# Runtime

This folder contains the design of the runtime: the environment in which the machine code of a Shade program runs. How that code is made is described in [Code generation](../compiler/code-generation.md).

| Document | Contents |
|---|---|
| [Host interface](host-interface.md) | how a C++ program loads and runs a Shade program, supplies functions with `@external_host`, and uses Shade values |
| [Loading and running](loading-and-running.md) | how the runtime loads and runs a program, reports errors, and what the `shade` command does |
| [Standalone programs](standalone-programs.md) | how a program is stored as a bytecode file or an executable, and run without the compiler |
| [Testing](testing.md) | how tests are written in Shade, and how the command finds and runs them. |
| [Standard library](standard-library.md) | where the code of the standard library is, in Shade and in C++, how a program gets it, and which modules it has |
| [Memory manager](memory.md) | how objects and dynamic arrays get memory, how they are released, and what the host can see of it |
| [Strings](strings.md) | the functions for text, and strings in the host |
| [External functions in the runtime](external-functions.md) | how the runtime finds functions of the host and of C, how errors pass through them, and how the host calls Shade |
