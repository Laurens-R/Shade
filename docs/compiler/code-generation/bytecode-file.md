# Bytecode file

This document describes how a [program in bytecode](bytecode.md#parts-of-a-program) is stored in a file with the extension `.sbc`, which is short for Shade bytecode. How such a file is made with the command, and how it is run, is in [Standalone programs](../../runtime/standalone-programs.md).

- The file contains the complete `bytecode_program`, also the parts that only the host uses. Reading it gives exactly the same program again.
- It is the same on every platform, as the bytecode is. A file that is made on macOS can run on Windows.
- It is binary. The [text of the bytecode](bytecode.md#notation) is only for tests and for finding errors, and cannot be read back.
- It contains the names of the source files as the bytecode has them, for runtime errors. It does not contain the source.

## Layout

A file is a header of 40 bytes, followed by the contents:

| Place | Size | Contents |
|---|---|---|
| 0 | 8 | the characters `SHADESBC` |
| 8 | 8 | the [version](#versions): 2 bytes for the first number, 2 for the second and 4 for the third |
| 16 | 8 | the [fingerprint](#versions) |
| 24 | 8 | the size of the contents in bytes |
| 32 | 8 | the checksum of the contents: FNV-1a of 64 bits |

The numbers in the header have a fixed size, with the lowest byte first.

The contents are the fields of `bytecode_program` in the order of the struct. Every struct in it is written in the same way, field by field. The memory of a struct is never written as it is, because it contains unused bytes and depends on the platform.

| Value | How it is written |
|---|---|
| unsigned integer | 7 bits in each byte, the lowest ones first. The highest bit tells that another byte follows (LEB128). Most numbers then take one byte instead of 4 or 8. |
| signed integer | its bits as an unsigned integer of 64 bits |
| `bool`, enum | one byte |
| text | its length in bytes, followed by the bytes |
| list | the number of elements, followed by the elements |
| value that can be absent | one byte, 0 or 1, followed by the value if it is there |
| `no_register`, `no_position` | 0. Every other number of a register result or position of an instruction is written plus 1. |

## Versions

A file can only be read by the same build of the Shade toolset that made it: the compiler, the backend and the runtime belong together. An older or newer file is refused and never converted. Compile the source again.

The header has two values for this, and both must be the same as those of the program that reads the file:

- **The version** of the toolset, such as `0.1.0`. It is in one place, `project(shade VERSION ...)` in `CMakeLists.txt`, and all parts get it from there. It must be raised if the layout of the file or the meaning of an instruction changes.
- **The fingerprint** notices a change for which the version was not raised, such as during development. It is an FNV-1a of 64 bits over the names of all instructions in the order of `opcode`, the names and signatures of all runtime functions, and the names of all runtime errors. The file contains the numbers of these, so a new instruction in the middle of the list would change what an older file does.

A debug and a release build of the same source are the same toolset, and so are the builds for macOS and Windows.

## Reading

The contents of a file can be anything, so reading never relies on them:

1. The header is checked: the characters, the version, the fingerprint, the size and the checksum.
2. No read goes past the end. The number of elements of a list cannot be larger than the number of bytes that are left, and that is checked before memory is requested for it.
3. The number of an enum must exist. The verifier uses it as an index.
4. Nothing can be left after the last field.
5. [Loading](../../runtime/loading-and-running.md#loading) runs the verifier and checks the limits, as for every program.

These checks find mistakes and damage. They do not make it safe to run a file from someone who is not trusted: bytecode can use every address and call every C function, just like any other executable.

| Error | Text |
|---|---|
| the file cannot be read | `The file cannot be read.` |
| no or another start than `SHADESBC` | `The file does not contain Shade bytecode.` |
| another version | `The bytecode was made by version 0.1.0 of Shade, and this is version 0.2.0.` |
| the same version, but another fingerprint | `The bytecode was made by another build of Shade.` |
| everything else | `The bytecode is damaged.` |

## Classes

Everything is in `shared/bytecode/file`, because both the command and the runtime need it:

| Class | Responsibility |
|---|---|
| `byte_writer`, `byte_reader` | The values of the table in [Layout](#layout). `byte_reader` checks the end, and remembers that something was wrong. |
| `bytecode_fields` | The fields of each struct in their order, once for writing and reading together. The two can therefore not differ. |
| `bytecode_fingerprint` | The fingerprint |
| `bytecode_file` | The entry point: `write` makes the bytes of a program, and `read` gives the program or a `bytecode_file_error` |

## Tests

`tests/bytecode/file` tests:

- each kind of value, with the smallest and largest numbers
- a program in which every field of every struct has a value: reading gives the same fields, and writing it again gives the same bytes
- the programs of `tests/programs`, in a debug and a release build: the result after writing and reading is that of the program itself
- each error. A file that ends after any number of bytes, and one with any byte changed, gives an error and never a crash. Also with a correct checksum: then it gives an error, or a program that the verifier can judge.
