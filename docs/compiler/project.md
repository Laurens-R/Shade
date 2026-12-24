# Project structure

The core project consists out of the following components (by folder name):

- compiler: the compiler (front- and back-end) of the Shade language. Compiles to bytecode, an intermediate language that is optimized and then compiled to machine code in memory. See [code generation](code-generation.md).
- backend: generates machine code from the bytecode, see [organisation of the code](code-generation/code-organisation.md#projects)
- runtime: the environment in which the generated machine code runs, for example for memory, strings and the host
- shared: shared code between compiler and runtime
- command: the `shade` command, see [Loading and running](../runtime/loading-and-running.md#the-command)
- tests: unit tests for the compiler and runtime
- benchmark: benchmark code for the compiler and runtime