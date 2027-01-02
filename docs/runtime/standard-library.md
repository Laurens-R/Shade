# Standard library

This document describes where the code of the standard library is, how a program gets it, and which modules it has.

| Module | File | Contents |
|---|---|---|
| `std` | `result.shade` | [Results and errors](standard-library/results.md): how a function reports that it failed |
| `std::collections` | `dictionary.shade` | [Dictionary](standard-library/dictionary.md): values that are found by a key |
| `std::collections` | `set.shade` | [Set](standard-library/set.md): a collection of different keys |
| `std::console` | `console.shade` | [Console](standard-library/console.md): reading and writing text |
| `std::crypto` | `crypto.shade` | [Cryptography](standard-library/crypto.md): encryption, passwords and signatures |
| `std::files` | `file.shade` | [Files](standard-library/files.md): the contents of files |
| `std::filesystem` | `filesystem.shade` | [Filesystem](standard-library/filesystem.md): files, folders and paths |
| `std::graphics` | `color.shade`, `rect.shade`, `image.shade` | [Graphics](standard-library/graphics.md): colors, rectangles and images |
| `std::hashing` | `hashing.shade` | [Hashing](standard-library/hashing.md): hashes of texts and bytes |
| `std::math` | `math.shade` | [Math](standard-library/math.md): calculating with numbers |
| `std::math` | `vec2f.shade`, `vec4f.shade` | [Vectors](standard-library/linear.md) |
| `std::random` | `random.shade` | [Random numbers](standard-library/random.md): fast and secure ones |
| `test` | `testing.shade` | [Checks for tests](standard-library/testing.md): checking values in a [test](testing.md) |
| `benchmark` | `benchmark.shade` | [Benchmarks in Shade](standard-library/benchmark.md): measuring how long code takes |
| `std::time` | `time.shade` | [Time](standard-library/time.md): measuring, and dates |

The other modules are written completely in Shade, and are not described yet.

The standard library has two sides:

| Folder | Contents | How a program gets it |
|---|---|---|
| `lib/std/shade` | the side in Shade: files that a program [imports](../language/modules.md#importing-files) | the build copies them to the folder `std` in the lib folder |
| `lib/std/native` | the side in C++: [functions of the host](host-interface.md#host-functions) and everything else that cannot be written in Shade | the library `shade_std`, which is linked with the programs |

## The files in Shade

The build copies the contents of `lib/std/shade` to the folder `lib/std` next to the `shade` command. The folder `lib` there is the [lib folder](../language/modules.md#finding-a-file), so `lib/std/shade/json.shade` becomes `lib/std/json.shade`, and a program imports it with `import "$lib/std/json.shade";`.

- `shade` and `shade-lsp` are in the same folder, so they use the same copy.
- The copy is made again with every build of `shade` or `shade-lsp`. The folder `lib/std` is emptied first, so a file that was removed or renamed in `lib/std/shade` cannot be imported any longer. Nothing else may be kept in it, so `shade_std` is built somewhere else. The rest of `lib` is not changed. It is also meant for `lib/vendor` later, so the build of `googletest` does not place its libraries in `lib`, as it does by default.
- The files are only copied. They are compiled together with each program that imports them.

## The library `shade_std`

`shade_std` is a CMake project of its own in `lib/std/native`, which the main project adds with `add_subdirectory`. It makes one static library with the same name.

- It uses `shade_runtime`, and nothing of the compiler, `cli` or `shared/runtime`.
- `shade` and `shade-run` are both linked with it. A [standalone executable](standalone-programs.md#the-standalone-executable) is a copy of `shade-run`, so it contains the native side as well.
- It is not a part of [`shade_runtime`](standalone-programs.md#the-runtime-library). Another host that wants the standard library links the target `shade_std`, and adds it to its runtime before loading:

```cpp
shade::runtime runtime;
shade::standard_library::add(runtime);
```

- All its functions are registered with `add_optional_function`, and all its structs and enums with `add_optional_struct` and `add_optional_enum`, because a program does not have to use them.
- It uses the STL where that is possible. What differs for each operating system is in `lib/std/native/platform`, with the same folders as `runtime/platform`. The platforms are macOS and Windows.

| Class in `lib/std/native` | Responsibility |
|---|---|
| `standard_library` | Adds everything of the native side to a `runtime`. It contains no functions of its own. |
| `system_errors`, `error_report` | Make an [error code](standard-library/results.md#in-c) out of an error of the operating system, and report it |

The classes of each module are in its own document. A program does not declare these functions itself: it imports the file in Shade that does.

## Tests

| Folder | Tests |
|---|---|
| `tests/standard_library` | `standard_library` with a `runtime` of its own: a program that uses nothing, and the tests of each module. They import the files from `lib/std/shade`. |
| `tests/command` | The output of a program that uses `std::console`, and that `lib/std` next to the command contains each file of `lib/std/shade` |

## Order of building

1. `add_optional_struct`, `add_optional_enum` and `get_host_data` in the [runtime](host-interface.md)
2. `result.shade`, and `std::console`. The old `print` is removed, and the tests that use the one of the command import `console.shade`.
3. `std::time`
4. `std::files`
5. `std::filesystem`, which uses `std::time`
