# Runtime

This folder contains the design of the runtime: the environment in which the machine code of a Shade program runs. How that code is made is described in [Code generation](../compiler/code-generation.md).

| Document | Contents |
|---|---|
| [Host interface](host-interface.md) | how a C++ program loads and runs a Shade program, supplies functions with `@external_host`, and uses Shade values |
| [Loading and running](loading-and-running.md) | how the runtime loads and runs a program, reports errors, and what the `shade` command does |

The memory manager is not designed yet.
