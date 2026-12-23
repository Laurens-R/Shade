# Loading and running

This document describes how the runtime loads a program and runs it. What the host sees of it is in [Host interface](host-interface.md). Making the machine code belongs to the [backend](../compiler/code-generation/backend.md).

Only what [part 1](../compiler/code-generation/translation.md#order-of-building) of the language needs is described here. These follow with the part that needs them:

| Subject | Part |
|---|---|
| Functions of the host and of C, `find_function`, and exceptions that pass through the host | 2 |
| Memory for objects and arrays, `end`, and releasing the variables of modules | 4 |
| Strings | 5 |

## State of a program

A `runtime` object is always in one of these states:

| State | Meaning | Next state |
|---|---|---|
| `created` | nothing is loaded | `loaded` or `load_failed` |
| `loaded` | `load` succeeded | `running` |
| `load_failed` | `load` returned errors | |
| `running` | `run` has been called and has not returned | `finished` or `ended` |
| `finished` | all statements and `main` have run | |
| `ended` | `exit` or a runtime error ended the program. The object keeps the exit code or the error. | |

- `load` is only allowed in `created`, and `run` only in `loaded`. Everything else is an error in the host, and throws a `std::logic_error` that says what is wrong.
- A debug build of the program checks in both methods whether the thread is the one that called `load`. The bytecode therefore contains whether it is a debug build.

## Loading

1. Check every function with the [verifier](../compiler/code-generation/bytecode.md#verification), in debug and release builds. Machine code of incorrect bytecode could do anything, and the bytecode does not have to come from the compiler.
2. Check whether the [limits](../compiler/code-generation/limits.md) are respected.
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

The limit is 768 KiB below the place where the host calls Shade, or the end of the stack of the thread if that is closer. The backend keeps an extra 128 KiB free below the limit, so the runtime asks for 896 KiB in total. See [Limits](../compiler/code-generation/limits.md#stack).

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
| `released_object` | An object is used after it was released. |
| `calls_too_deep` | There is no room left for another call. |
| `negative_size` | The size of an array is negative. |
| `different_number_of_elements` | The arrays do not have the same number of elements. |
| `no_enum_name` | No name of the enum has this value. |
| `variable_without_value` | A module variable is used before it has a value. |

## Names of source files

`compile_from_path` reads the file, and gives its path to the bytecode as the name. `compile_from_source` only has a text: `compile_options` gets a field `source_name`, which can stay empty.

## The command

`shade <file>` compiles, loads and runs one file:

- Compile errors, load errors and a runtime error are written to the standard error stream, one on each line.
- The exit code of the command is that of the program. After one of these errors, it is 1.
- Without a file, or with more than one, it writes how it must be used, and the exit code is 2.
- `--debug` before the file makes a debug build.

Until part 2, a program cannot write anything. Its only output is its exit code.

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

The size of a function is counted by a class `bytecode_size` in `shared/bytecode`, because both the compiler and the runtime need it. In the compiler, `bytecode_limit_check` uses it and logs the compile error. `shade::command` in the folder `command` does the work of the command, so that it can be tested without starting a process. `main.cpp` only calls it.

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
| `tests/command` | The output and the exit code |

`tests/programs` is the first place where all subsystems work together. Its programs run in a debug and a release build, and must give the same result.
