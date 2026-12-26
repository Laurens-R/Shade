# Standard library

This document describes where the code of the standard library is, and how a program gets it. Which modules and functions it contains is not described yet.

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

- All its functions are registered with `add_optional_function`, because a program does not have to use them.

| Class in `lib/std/native` | Responsibility |
|---|---|
| `standard_library` | Adds everything of the native side to a `runtime`. It contains no functions of its own. |
| `print_functions` | The functions for [`print`](external-functions.md#the-function-print). Moved from `shared/runtime`. |

A program still declares `print` itself, with `@external_host`.

## Tests

| Folder | Tests |
|---|---|
| `tests/standard_library` | `standard_library` with a `runtime` of its own: a program that uses `print`, and one that uses nothing |
| `tests/command` | The output of `print` for every type, and that `lib/std` next to the command contains each file of `lib/std/shade` |
