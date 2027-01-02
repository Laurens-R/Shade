# Loading and running

This document describes how the runtime loads a program and runs it. What the host sees of it is in [Host interface](host-interface.md). Making the machine code belongs to the [backend](../compiler/code-generation/backend.md).

Only what [part 1](../compiler/code-generation/translation.md#order-of-building) of the language needs is described here. These follow with the part that needs them:

| Subject | Part |
|---|---|
| Functions of the host and of C, `find_function`, and exceptions that pass through the host, see [External functions](external-functions.md) | 2 |
| Memory for objects and arrays, `end`, and releasing the variables of modules, see [Memory manager](memory.md) | 4 |
| Strings | 5 |

## State of a program

A `runtime` object is always in one of these states:

| State | Meaning | Next state |
|---|---|---|
| `created` | nothing is loaded | `loaded` or `load_failed` |
| `loaded` | `load` succeeded | `running` |
| `load_failed` | `load` returned errors | |
| `running` | `run` has been called and has not returned | `finished` or `ended` |
| `finished` | all statements and `main` have run | `ended` or `closed` |
| `ended` | `exit` or a runtime error ended the program. The object keeps the exit code or the error. | `closed` |
| `closed` (part 4) | `end` has [released everything](memory.md#end-of-the-program) | |

- `end` is allowed in each state except `running`, and always leads to `closed`. Only in `finished` does it release the variables of modules.
- `load_file` and `load_bytes` first read a [bytecode file](standalone-programs.md#the-runtime-library), and then do the same as `load`. Everything about `load` in this document also holds for them. An error of the file leads to `load_failed`.
- `load` is only allowed in `created`, and `run` only in `loaded`. Everything else is an error in the host, and throws a `std::logic_error` that says what is wrong.
- A debug build of the program checks in both methods whether the thread is the one that called `load`. The bytecode therefore contains whether it is a debug build.

## Loading

1. Check every function with the [verifier](../compiler/code-generation/bytecode.md#verification), in debug and release builds. Machine code of incorrect bytecode could do anything, and the bytecode does not have to come from the compiler.
2. Check whether the [limits](../compiler/code-generation/limits.md) are respected, whether the alignment of each variable of a module and of each stack slot is a power of two and at most 16, whether each text in the constant data is valid UTF-8, and whether the signature of each host function fits its declaration.
   Also check whether the processor [is supported](../compiler/code-generation/simd.md#registers-and-processors), which depends on whether the program uses SIMD.
3. Compare the program with what the host registered. In part 1, a program with an external function cannot be loaded.
4. Let the backend generate the machine code.

All errors of steps 1 to 3 are returned together. A `load_error` has a kind, a text, and the path of the function or type that it is about. The kinds are the rows of [Checks while loading](host-interface.md#checks-while-loading).

An exception of the backend is a mistake in Shade itself. It passes through `load` to the host.

The runtime keeps the names of the source files for errors. It does not refer to the bytecode after `load`.

## Running

`run` determines the limit of the stack, and calls the start function. That function also calls `main`.

| How it ended | Result of `run` |
|---|---|
| normally | 0 |
| `exit` | its exit code |
| runtime error | a `runtime_error` |

A bytecode without a start function has nothing to run, and gives 0.

### Stack

The limit is 768 KiB below the place where the host calls Shade, or 64 KiB above the end of the stack of the thread if that is closer. The backend keeps an extra 128 KiB free below the limit, so the runtime asks for 896 KiB in total. See [Limits](../compiler/code-generation/limits.md#stack).

| | How the end of the stack is found |
|---|---|
| macOS | `pthread_get_stackaddr_np` and `pthread_get_stacksize_np` |
| Windows | `GetCurrentThreadStackLimits` |

Windows gives a thread its stack page by page, and only if the pages are used in order. The runtime therefore reads one byte of each page down to the limit, before it calls Shade. On macOS, this is not needed and does nothing.

If the host calls Shade again while Shade is running, the limit stays the same. All calls then count together, as the [host interface](host-interface.md#calling-shade) prescribes.

## Runtime errors

`runtime_error` is derived from `std::runtime_error`. It has the text, the name of the source file and the line. `what()` gives them together, as in `main.shade:12: The index is out of bounds.` Without a file name, it is `line 12: …`. For line 0, it is only the text.

| Error of the backend | Text |
|---|---|
| `null_value` | A value that is null is used. |
| `index_out_of_bounds` | The index is out of bounds. |
| `division_by_zero` | An integer is divided by zero. |
| `calls_too_deep` | There is no room left for another call. |
| `no_memory_left` (part 4) | There is no memory left. |
| `target_released` (part 4) | The object that contains the target was released during the assignment. |
| `text_part_out_of_bounds` (part 5) | The text does not have this part. |
| `negative_size` | The size of an array is negative. |
| `different_number_of_elements` | The arrays do not have the same number of elements. |
| `no_enum_name` | No name of the enum has this value. |
| `variable_without_value` | A module variable is used before it has a value. |
| `external_function_failed` (part 2) | the text that the runtime [stored](external-functions.md#errors-through-host-functions) |

## Names of source files

`compile_from_path` reads the file, and gives its path to the bytecode as the name. If the file cannot be read, that is a compile error without a place in the source. `compile_from_source` only has a text: `compile_options` gets a field `source_name`, which can stay empty. An imported file has a name of its own, see [Names of files](../compiler/source-loading.md#names-of-files).

## The command

`shade <file>` compiles, loads and runs a file, with all files that it imports:

- It can have [options](#options), such as `--debug`.
- An import that is not found next to its own file is looked for in the folder `lib` next to the command, see [Finding a file](../language/modules.md#finding-a-file). If the command was started through a symbolic link, that is the folder of the real file. It is not an error if there is no `lib`.
- Each error has the name of the file in which it is, which can be an imported one.
- All errors and warnings are written to the standard error stream, one on each line. The warnings come before the program runs, and do not change the exit code:

| Error or warning | Form |
|---|---|
| compile error | `main.shade:12:5: error: The text of the error.` with the line and the column |
| compile error without a place, which has line 0 | `main.shade: error: The file cannot be read.` |
| warning | `main.shade:12: warning: The text of the warning.` |
| load error | `main.shade: error: ` followed by the path and the text |
| runtime error | `main.shade:12: The index is out of bounds.` |

| Exit code | Meaning |
|---|---|
| that of the program | the program ended normally or with `exit`, also if a destructor used that while the variables of modules were released |
| 1 | a compile error, load error or runtime error |
| 2 | wrong use of the command, such as no file or more than one. It writes how it must be used. |
| 3 | the program uses a part of the language that is not supported yet, or there is a mistake in Shade itself. It writes the text of the exception. |

A program can use the codes 1 to 3 itself too. On macOS, only the lowest 8 bits of an exit code reach the shell.

A program can write text with [`std::console`](standard-library/console.md).

### Options

| Option | Meaning |
|---|---|
| `--debug` | makes a debug build |
| `--dump-ast <path>` | writes the [AST as text](../compiler/parser/ast.md#ast-as-text) to the file |
| `--dump-bytecode <path>` | writes the [bytecode as text](../compiler/code-generation/bytecode.md#a-complete-program) to the file |
| `--test`, `--filter <text>` | run the tests of a file or folder instead of the program, see [Testing](testing.md#the-command) |
| `--out <path>`, `--compile <path>` | store the program, so that it can run without the compiler, see [Standalone programs](standalone-programs.md#options-of-the-command) |

- Options and the file can be in any order, and all options except `--test` and `--filter` can be used together: `shade --dump-ast ast.txt main.shade --debug --dump-bytecode code.txt`.
- The argument directly after an option with a path is that path. Every other argument that starts with `--` is an option, and what is left is the file.
- With at least one option that has a path, the program is compiled but not loaded and not run. The exit code is 0, or 1 if there are compile errors or a file cannot be written. Errors and warnings are written as usual.

Wrong use gives the exit code 2. The first mistake is written, followed by the [usage](standalone-programs.md#options-of-the-command). Nothing is compiled then. `--out` and `--compile` have a few mistakes of their own, which are described there too. Those of `--test` and `--filter` are in [Testing](testing.md#wrong-use).

| Mistake | Text |
|---|---|
| an option that does not exist | ``The option `--dump` does not exist.`` |
| an option with a path at the end, or followed by an empty argument or one that starts with `--` | ``The option `--dump-ast` needs a path.`` |
| an option that is used twice | ``The option `--debug` is used more than once.`` |
| no file, or an empty one | `There is no file to run.` |
| more than one file | ``There is more than one file: `a.shade` and `b.shade`.`` |
| both dumps have the same path | `The AST and the bytecode cannot be written to the same file.` |
| the path of a dump is that of the file to run, also if it is written in another way | ``The dump would replace the file `main.shade`.`` |

#### Writing a dump

- A path is relative to the current folder. A file that exists is replaced. A folder that does not exist is not made.
- The AST is written after the [code analysis](../compiler/code-analysis.md), so with the conversions that it adds. It is also written if there are compile errors, because that is when it is needed most. It is not written if a source file is missing, because there is no AST then.
- The bytecode is that of the program as it would run: after the [optimizer](../compiler/optimizer.md), or without it in a debug build. It is not written if there are compile errors.
- A dump that is not written does not change a file that exists.
- If a file cannot be written, the error is `ast.txt: error: The file cannot be written.`, with the exit code 1. The other dump is still written.

## Classes

Each class has its own files in `runtime`:

| Class | Responsibility |
|---|---|
| `runtime` | The interface for the host. Keeps the state, and uses the classes below. |
| `program_state` | Only the `enum` with the states |
| `program_checker` | Steps 1 to 3 of loading |
| `load_error` | Only data |
| `runtime_error` | The exception with the text, the file and the line |
| `error_texts` | The text for each error of the backend |
| `thread_stack` | The end of the stack, and making it ready for use. It has one `.cpp` file for each operating system, in `runtime/platform/macos` and `runtime/platform/windows`. CMake only adds the one that is needed. |
| `standard_output` | Makes sure that the standard output and the error output [do not change the bytes](standard-library/console.md#in-c). Only `shade` and `shade-run` use it. It has the same folders as `thread_stack`. |

The size of a function is counted by a class `bytecode_size` in `shared/bytecode`, because both the compiler and the runtime need it. In the compiler, `bytecode_limit_check` uses it and logs the compile error. `shade::command` in the folder `cli` does the work of the command, so that it can be tested without starting a process. `cli/main.cpp` only calls it. In the same folder, `argument_parser` reads the arguments and gives either `command_arguments`, which is only data, or the text of the mistake. `dump_writer` writes a dump. What the command shares with `shade-run`, such as loading and running a program, is in `shared/runtime`, see [Classes](standalone-programs.md#classes).

## Order of building

1. The limits: `bytecode_size`, the compile error, and the slots of a function in the backend.
2. The build kind and the names of files in the bytecode.
3. `thread_stack`, the errors and `program_checker`.
4. `runtime` with `load` and `run`.
5. The command.

## Tests

| Folder | Tests |
|---|---|
| `tests/runtime` | Each class. The states with every method that is not allowed. |
| `tests/programs` | Complete programs in Shade, for everything in part 1: compiled, loaded and run. The exit code shows the result, as in `exit total;`. Runtime errors are compared with their line. |
| `tests/command` | The output and the exit code. For a warning: its exact text on the error stream, that it comes before a runtime error of the program, that the exit code is that of the program, and that `--debug` does not give it. The options in every order, each mistake in the arguments with its text, and both dumps: their contents, with compile errors, and with a file that cannot be written. |

The tests for a stored program are in [Bytecode file](../compiler/code-generation/bytecode-file.md#tests) and [Standalone programs](standalone-programs.md#tests).

`tests/programs` is the first place where all subsystems work together. Its programs run in a debug and a release build, and must give the same result. `large_program.shade` is one program of more than 60,000 lines that combines all parts of the language. It checks its own results, and prints the number of each check that is wrong. It is put together by the generator in `tests/programs/large_program`: change that instead of the file itself, and add new parts of the language there, see its `readme.md`.
