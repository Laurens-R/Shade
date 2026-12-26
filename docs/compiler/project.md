# Project structure

The core project consists out of the following components (by folder name):

- compiler: the compiler of the Shade language, in two folders. See [organisation of the code](code-generation/code-organisation.md#projects).
    - frontend: compiles the source to bytecode, an intermediate language that is optimized. See [code generation](code-generation.md).
    - backend: turns the bytecode into something that can be run, with a folder for each [target](code-generation/code-organisation.md#targets). The only target now is machine code in memory.
- runtime: the environment in which the generated machine code runs, for example for memory, strings and the host
- shared: shared code between compiler and runtime. Its folder `runtime` is different: it contains `shade-run`, and what that shares with the `shade` command, see [Standalone programs](../runtime/standalone-programs.md#classes).
- lib: the libraries for programs in Shade
    - std: the [standard library](../runtime/standard-library.md), with `shade` for the files in Shade and `native` for the project `shade_std` in C++
    - vendor: C libraries of others, with the bindings to use them in Shade
- cli: the `shade` command, with `main.cpp`, see [Loading and running](../runtime/loading-and-running.md#the-command)
- integrations: what other programs need to work with Shade
    - lsp: the program `shade-lsp`, which gives editors information about the code, see [Language server](../integrations/lsp.md)
    - vscode: the extension for Visual Studio Code, which uses `shade-lsp`, see [Extension for Visual Studio Code](../integrations/vscode.md)
    - skills: a description of the language for language models
- tests: unit tests for the compiler and runtime
- benchmark: benchmark code for the compiler and runtime