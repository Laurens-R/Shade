# Standalone programs

This document describes how a program is compiled once and run later without the compiler: as a [bytecode file](../compiler/code-generation/bytecode-file.md), or as one executable file that contains everything.

| Step | Made with | Run with |
|---|---|---|
| bytecode file | `shade --out my_program.sbc main.shade` | `shade-run my_program.sbc` |
| standalone executable | `shade --compile my_program main.shade` | `./my_program` |

## Options of the command

| Option | Meaning |
|---|---|
| `--out <path>` | writes the bytecode to a file. The path must end with `.sbc`. |
| `--compile <path>` | makes a standalone executable |

- These follow the rules of the [other options](loading-and-running.md#options): they can be in any order and used together, also with the dump options.
- With at least one of them, the program is compiled but not loaded and not run. Without them, and without a dump option, the command runs the program as before.
- The bytecode is that of the program as it would run: after the [optimizer](../compiler/optimizer.md), or without it with `--debug`. The compiler stops before the bytecode goes to the backend.
- Nothing is written if there are compile errors.
- Load errors, such as a function of the host that does not exist, are only found when the program is started. A [C library](external-functions.md#finding-a-c-function) that is missing gives a runtime error at the first call, as with `shade`.
- The exit code is 0, or 1 if there are compile errors or something cannot be written.

| Mistake, with exit code 2 | Text |
|---|---|
| the path of `--out` has another extension | ``The path of `--out` must end with `.sbc`.`` |
| two options have the same path | ``The options `--out` and `--compile` cannot write to the same file.`` |
| a path is that of the source file | ``The option `--out` would replace the file `main.shade`.`` |

The texts for the dump options stay as they are. The usage becomes `Usage: shade [--debug] [--dump-ast <path>] [--dump-bytecode <path>] [--out <path>] [--compile <path>] <file>`. A second line has the usage for [tests](testing.md#the-command): `       shade --test [--filter <text>] [--debug] <file or folder>`.

## The runtime library

The runtime itself is a library, `shade_runtime`. Any C++ program can link it and run Shade programs through the [host interface](host-interface.md), without the compiler. `shade-run` is a separate program, and only one of the hosts that use this library.

| | `shade_runtime` | `shade-run` |
|---|---|---|
| is | a static library | an executable |
| contains | `shared` without the folder `shared/runtime`, the backend, the runtime and `asmjit` | the library, [`shade_std`](standard-library.md#the-library-shade_std) and `shared/runtime` |
| decides about | loading and running bytecode | arguments, the [standard library](standard-library.md), the text of errors, exit codes, and bytecode in its own file |

- In CMake, a host adds the project with `add_subdirectory`, and links the target `shade_runtime`. The include folder and `asmjit` come with it. The tests and benchmarks are only added if Shade is the main project.
- The library writes nothing to the output, does not end the process and does not look at the executable that it is in. All of that belongs to the host.

The class `runtime` gets two more ways to load, next to the `bytecode_program` that the compiler gives:

```cpp
/// Loads a bytecode file.
[[nodiscard]] std::expected<void, std::vector<load_error>> load_file(const std::filesystem::path &path);

/// Loads the contents of a bytecode file, for a host that keeps them somewhere else, such as inside its own executable. They are not needed afterwards.
[[nodiscard]] std::expected<void, std::vector<load_error>> load_bytes(std::span<const std::byte> bytes);
```

```cpp
shade::runtime runtime;
runtime.add_function<read_line>("read_line");

if (const auto loaded = runtime.load_file("scripts/my_program.sbc"); loaded) {
    const auto exit_code = runtime.run();
}
```

- Both read the program, and then do the same as `load`. They follow the same rules for the [state](loading-and-running.md#state-of-a-program): only one of the three can be called, once.
- An [error of the file](../compiler/code-generation/bytecode-file.md#reading) is a `load_error` without a path. Its kind is `file_cannot_be_read`, which is new, or `invalid_bytecode`.
- `load_file` does not add the folder of the file to the folders for C libraries. The host does that with `add_library_folder`, if it wants to.

## The runtime executable

`shade-run` is the program that runs a bytecode file from the command line. It contains nothing of the compiler. It is built together with `shade`, and is in the same folder.

It first looks for [bytecode in its own file](#the-standalone-executable). That decides what it is:

| | Runs | Arguments |
|---|---|---|
| with bytecode: a standalone executable | always its own bytecode | all of them belong to the program. A `.sbc` file cannot be given: `./my_program other.sbc` runs `my_program`. |
| without bytecode: `shade-run` itself | the `.sbc` file | the first one is the file, and all others belong to the program |

- `shade-run` without a file is wrong use: it writes `Usage: shade-run <file.sbc>`, with exit code 2.
- If the bytecode in a standalone executable is damaged, that is an error with exit code 1. It does not become a `shade-run` then.
- A program in Shade cannot read its arguments yet, so they have no effect. They are never an error.
- The program runs exactly as with `shade`: the same output, runtime errors and [exit codes](loading-and-running.md#the-command). Load errors start with the path of the `.sbc` file or of the executable.
- The folder of the `.sbc` file, or of the executable, takes the place of the folder of the source file when a [C library](external-functions.md) is looked for. Such a library is not part of the executable, and must be copied next to it.

## The standalone executable

It is a copy of `shade-run` that contains the complete [bytecode file](../compiler/code-generation/bytecode-file.md), with its header. On both platforms, the bytecode is a real part of the executable and not something loose behind it. It can therefore be signed later with the ordinary tools, and the signature also protects the bytecode.

Making one takes these steps:

1. Find `shade-run` in the folder of the command, in the same way as `lib`. On Windows, it is `shade-run.exe`.
2. Make a new temporary folder next to the path. Copy `shade-run` to it under the name of the path, and remove its signature if it has one.
3. Add the bytecode, as described for [macOS](#on-macos) and [Windows](#on-windows).
4. Move the file to the path, and remove the temporary folder. This replaces a file that exists. That file is never changed itself, because macOS can refuse to start an executable that was changed in its place.

- The file has its final name from the start, because Windows uses the extension, and on macOS the identifier in the signature is the name of the file.
- If the path is a symbolic link, the link is replaced, and not the file that it leads to.
- The path is used as it is written. On Windows, `.exe` is not added.
- The executable is for the platform and processor of the `shade-run` that was copied.
- After an error, the temporary folder is removed as well, and a file that existed stays as it was.

| Error, with exit code 1 | Text |
|---|---|
| there is no `shade-run` | `my_program: error: The file shade-run is missing next to the command.` |
| writing fails | `my_program: error: The file cannot be written.` |
| `codesign` fails, on macOS | `my_program: error: The file cannot be signed.` |
| the path is that of `shade` or `shade-run` itself | `shade: error: The file is a part of Shade and cannot be replaced.` |

### On macOS

`codesign` rejects a file with bytes behind the last segment, so the last segment `__LINKEDIT` is made larger:

| Part | Contents |
|---|---|
| 1 | the copy of `shade-run`, without its signature |
| 2 | zeros, so that part 4 ends at a multiple of 16 bytes |
| 3 | the bytecode file |
| 4 | 16 bytes: the size of part 3 as a number of 8 bytes with the lowest byte first, and the characters `SHADEEND` |
| 5 | the signature |

- The size of `__LINKEDIT` is changed so that it contains parts 2 to 4.
- The runtime finds part 4 directly before the signature. `LC_CODE_SIGNATURE` in the headers says where that is. Without a signature, it is at the end of the file.
- The old signature is removed and a new one is made with `/usr/bin/codesign`, which is a part of macOS. The new one has no identity (ad hoc), and gets the name of the file as its identifier with `--identifier`. `codesign` would otherwise add a number to it. It is needed because a processor with ARM64 does not start a file without a signature. The user can replace it with their own.
- An executable for one processor can be joined with one for the other into a universal file, with `lipo`. The runtime then uses the part of the processor that it runs on. `shade-run` itself must be for one processor to make an executable of it.
- If the last 8 characters of part 4 are damaged, the file looks like one without bytecode. The signature then no longer fits either.
- For the notarization of Apple, a program needs the *hardened runtime*. It then also needs the entitlement `com.apple.security.cs.allow-jit`, because the machine code is made in memory.

Tried by hand on ARM64 on 2026-12-26: the file is valid, runs, and can be signed again.

### On Windows

The bytecode is a resource of the type `RCDATA` with the name `SHADE_BYTECODE`, and no language. Windows has functions for this, so nothing in the file is changed by hand:

| Step | Functions of Windows |
|---|---|
| remove an old signature | `ImageRemoveCertificate` |
| add the bytecode | `BeginUpdateResourceW`, `UpdateResourceW`, `EndUpdateResourceW` |
| find it while running | `LoadLibraryExW` as data, `FindResourceExW`, `LoadResource`, `LockResource`, `SizeofResource` |

- A resource is in a section of the executable. A signature is placed behind all sections, so it does not matter for finding the bytecode whether there is one.
- Windows cannot store a resource without contents. That is no problem, because bytecode always has a header.
- An icon, a version or a manifest are resources too. They can be added to the executable before it is signed, without losing the bytecode.
- No signature is needed to start the program, so `--compile` does not make one.
- Bytes behind the last section could also be signed, but another tool that changes the resources can lose them.

Not tried yet, because Shade has not run on Windows.

## Classes

What the command and `shade-run` share is in the folder `shared/runtime`. It is existing code of `cli` where that is possible.

This folder uses the runtime, while the rest of `shared` is used by it. It is therefore not a part of `lib_shade_shared`, but has a library of its own, `lib_shade_shared_runtime`. That one is linked with `shade` and `shade-run`, and is not a part of `shade_runtime`. Another host then does not get the texts of the command.

| Class in `shared/runtime` | Responsibility |
|---|---|
| `program_runner` | Loads a program with the function that it receives, because `shade` has a `bytecode_program` and `shade-run` has a file or bytes. Runs it, and writes load errors, the runtime error and blocks that were not released. Moved from `run_file` of `command`. |
| `executable_path` | The path of the program that runs now, with a `.cpp` file for each operating system. Moved from `command_folder`, which now only takes its folder. |
| `embedded_program` | Adds bytecode to a copy of `shade-run`, and finds it in the program that runs now. It has a `.cpp` file for each operating system. |
| `runtime_command` | Does the work of `shade-run`, so that it can be tested without starting a process. `shared/runtime/main.cpp` only calls it. |
| `command_exit_code`, `command_path` | The exit codes, and the path in an argument. Moved from `cli`. |

In `cli`, `executable_builder` makes the standalone executable.

## Tests

| Folder | Tests |
|---|---|
| `tests/command` | Both options in every order and together with the others, each mistake with its text, compile errors, a missing runtime, a path that cannot be written, and a file that is replaced |
| `tests/runtime` | `load_file` and `load_bytes`: a program that calls functions of the host, each error of the file, and calling them in a wrong state. A small host in C++ that only links `shade_runtime`, so that it does not build if the library needs the compiler or `shared/runtime`. |
| `tests/shared/runtime` | Each class. With and without bytecode in the file, a standalone executable that gets a `.sbc` file as its argument, a damaged end, an executable that is signed again on each platform, and on Windows one that gets another resource afterwards. |
| `tests/shared/runtime` | Complete: a program is compiled to both forms and started as a process. The output, exit code, runtime error with its line, and a C library next to it are those of `shade`. Also from another folder, through a symbolic link, and with `--debug`. |

## Order of building

1. `shared/bytecode/file`
2. `--out`
3. The library `shade_runtime`, with `load_file` and `load_bytes`
4. `shared/runtime`, by moving the existing code without changing what it does
5. `shade-run` with a `.sbc` file
6. `--compile`, and running the bytecode in its own file
