# Runtime

This folder contains the design of the runtime, which executes the bytecode of the compiler.

| Document | Contents |
|---|---|
| [Host interface](host-interface.md) | how a C++ program loads and runs a Shade program, supplies functions with `@external_host`, and uses Shade values |

The virtual machine, the format of the bytecode and the memory manager are not designed yet.
