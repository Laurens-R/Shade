# Project structure

The core project consists out of the following components (by folder name):

- compiler: the compiler of the Shade language, in two folders. See [organisation of the code](code-generation/code-organisation.md#projects).
    - frontend: compiles the source to bytecode, an intermediate language that is optimized. See [code generation](code-generation.md).
    - backend: turns the bytecode into something that can be run, with a folder for each [target](code-generation/code-organisation.md#targets). The only target now is machine code in memory.
- runtime: the environment in which the generated machine code runs, for example for memory, strings and the host
- shared: shared code between compiler and runtime
- cli: the `shade` command, with `main.cpp`, see [Loading and running](../runtime/loading-and-running.md#the-command)
- tests: unit tests for the compiler and runtime
- benchmark: benchmark code for the compiler and runtime