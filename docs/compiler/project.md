# Project structure

The core project consists out of the following components (by folder name):

- compiler: the compiler (front- and back-end) of the Shade language. Compiles to the VM runtime bytecode (which can also act as a intermediate bytecode for further compilation) which can also be used as input for native compilation and JIT back-ends.
- runtime: the runtime that can execute the VM bytecode
- shared: shared code between compiler and runtime
- tests: unit tests for the compiler and runtime
- benchmark: benchmark code for the compiler and runtime