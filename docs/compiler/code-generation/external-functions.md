# External functions

This document describes how a call to a [function of the host or of C](../../language/functions.md#external-functions) gets from the AST to machine code. How the runtime finds these functions, and how the host calls Shade, is in [External functions in the runtime](../../runtime/external-functions.md).

Only numbers and `bool` are described here, for [part 2](translation.md#order-of-building). The other types follow with their own part. An external function that uses them gives a `compiler_exception` in the emitter until then.

## Overview

The two kinds of functions are called in a different way:

| | C | Host |
|---|---|---|
| What is called | the C function itself | a small C++ function that the runtime makes for each host function |
| How the values are passed | in registers and on the stack, by the rules of the platform | through memory, 8 bytes for each value |
| Can it fail | no | yes, with an exception |

- A C function must be called by the rules of C, because it exists already.
- For the host, we choose the rules ourselves. With values in memory, the rules of a platform play no part, and it stays the same when structs and strings are added. An exception must be caught in C++ before it reaches generated code, so a function in between is needed anyway.

## Platforms

`shared/platform.hpp` contains the `enum class platform` with `macos` and `windows`, the name of each one in the source, the extension of its libraries, and `current_platform`. The parser, the runtime and the tests all use it. A new platform is added there.

The bytecode contains the libraries for all platforms. The runtime chooses one when it loads the program, so the bytecode does not depend on the platform on which it was made.

## In the bytecode

An `external_function` has:

| Field | For | Contents |
|---|---|---|
| `kind` | both | host or C. Two other kinds call and release a [function value of the host](functions-as-values.md#values-that-the-host-makes). |
| `declaration` | both | the path, the types of the parameters and the return type, as in Shade |
| `signature` | both | the types of the registers |
| `c_signature` | C | the type of each parameter and of the result, with its sign, and whether there are variable arguments |
| `libraries` | C | for each attribute: the platform or nothing, the library and the name |

A `function_declaration` contains types as text, such as `i32` or `const ref string`. That is the [name of a type](../type-checker.md) in the compiler, with the full path of everything in it. The runtime makes the same text for a C++ type, and compares the two. `const` before a parameter or result that is a copy is left out, because the caller does not notice it: it has a copy of its own. That also holds for one with a function type, and for the parameters and results in a function type at any depth: `const ref func(const i32) -> const i32` becomes `ref func(i32) -> i32`. A result such as `const ref point`, `const ptr i32` or `const i32[]` keeps its `const`, because that is about what it refers to.

The program also gets a list of **functions for the host**: the declaration and the number of each function that [`find_function`](../../runtime/host-interface.md#calling-shade) can find. A `private` function, a function in a private module, a method, a lambda and a template are not in the list. In a release build, the list only has the functions that [are still there](../optimizer.md#what-the-host-loses).

The types of a `c_signature` are `i8` to `i64`, `u8` to `u64`, `f32`, `f64` and `bool`. A register has no sign, but C needs it for small integers.

### Verification

- Every function that is not a function of C has a completely empty `c_signature`. With variable arguments, a call could otherwise pass more than a function of the host has room for.
- The parameters of the `c_signature` and of the `signature` have the same number and sizes.
- `call_external` has an argument for each parameter. With variable arguments, it can have more. Each of these has a [type for C](#structs-and-addresses) that fits its register. That must be an `i32`, `i64`, `f64` or `address`, because the compiler has converted all others.
- The size of a struct is a multiple of its alignment, and of its floating-point type if it has one. The alignment is a power of two, and at most 8.
- A C function has at most 32 values, see [Limits](limits.md). A struct counts as 4.
- A C function has at most one library for each platform, and one without a platform.

## In the emitter

`function_call_emitter` emits the arguments from left to right, as for [every call](translation.md#calls), followed by `call_external`. `definition_numbers` gives each external function its number. The emitter puts all of them in the bytecode, also those that are never called, because the host must supply them. In a release build, the optimizer removes the [C functions without a call](../optimizer.md#7-functions-without-a-use).

`function_declarations` makes the declaration of a function, for both lists.

## In the backend

`generate` gets the list of `external_target`, with one for each external function:

| Kind | Contents |
|---|---|
| `c_target` | the address of the C function |
| `host_target` | the address of a C++ function, and the address of its context |

```cpp
/// Returns whether the program must end.
using host_call = bool (*)(void *context, const uint64_t *arguments, uint64_t *result);
```

The backend does not know what the context is. The runtime also uses a `host_target` for a C function that [does not exist](../../runtime/external-functions.md#c-functions-that-do-not-exist), so that the backend needs no rule for it.

### Calling a host function

`host_call_lowering` does this:

1. Store each argument in the slot for host calls, 8 bytes apart.
2. Call the adapter of the host function with the address of the slot.
3. If the result is not 0: `leave` with the error `external_function_failed`, and the position of the call, as for a [failed check](backend.md#failed-checks).
4. Load the result.

- **One slot:** all host calls of a function use the same slot, which is as large as the largest one needs. The arguments are in registers until step 1, and the result is loaded directly after the call, so two calls never use the slot at the same time. A recursive call of the function has its own slot.
- **One adapter:** for each host function that the program calls, the backend generates one small function. It receives the address of the slot, calculates the address for the result, and calls the function of the runtime with the context and both addresses. These constants are therefore in the machine code once, and not at every call. It returns an `i32`, because a check of all bits of a register is shorter. The adapter needs no check of the stack, because it only uses a few bytes of the part that is [always kept free](backend.md#stack).

This is the same way of passing values as for a [call from C++](backend.md#calls-from-c).

In a [test build](../../runtime/testing.md#position-of-a-check), a function that [reports at the caller](functions-as-values.md#position-of-an-error) also stores its return address in `execution_state`, before step 2. A host function can then ask for the position of a check that failed, while the program continues.

The runtime knows why the function failed: an exception, `exit`, or an error in Shade code that the host called. The backend only passes on that it must stop.

### Calling a C function

`c_call_lowering` gives the arguments and the `c_signature` to a new operation `call_c` of the machine layer.

- All C calls of a function share one stack slot for the arguments on the stack, as large as the largest one needs, and the same for the copies of structs. The slot counts in the check of the stack.
- C functions have no check of the stack in front of them. They use the 128 KiB that are [always kept free](backend.md#stack).
- A C function cannot fail in a way that Shade notices. If it throws a C++ exception, the whole process stops, because `asmjit` does not support unwinding.

## In the machine layer

`call_c` receives an address, a `c_call_signature` and the registers. These are the differences between the platforms:

| | ARM64 on macOS | x64 on Windows |
|---|---|---|
| Integers smaller than 32 bits | extended to 32 bits by the caller | the same |
| Parameters in registers | 8 integers and 8 floating-point numbers, counted separately | 4 in total, counted together |
| Other parameters | on the stack, with their own size and alignment | on the stack, 8 bytes each |
| Variable arguments | all on the stack, 8 bytes each, also if registers are free | as other parameters, but a floating-point number is in an integer register as well |

`asmjit` 1.25.0 does this correctly for Windows, and only needs to know where the variable arguments start. For macOS, it is wrong in two cases: it gives a small integer on the stack 4 bytes, and it passes variable arguments in registers. The layer therefore determines the places itself there:

1. `c_call_layout` determines for each argument whether it is in a register, or at which offset on the stack.
2. The arguments on the stack are first stored in a stack slot, exactly as C expects them.
3. That slot is then passed in parts of 8 bytes. Each part is an `i64` argument for `asmjit`, for which the layer sets the place on the stack itself.

Writing parts of 8 bytes prevents `asmjit` from storing 4 bytes for a value of 1 byte, and changing the one next to it.

A result smaller than 64 bits has undefined bits above it, as every register of the layer.

Structs by value are described in [Structs and addresses](#structs-and-addresses).

### Word in front of a function

The host can keep a [function value](../function-values.md) and call it later. Such a value only has the address of the code, and nothing that tells to which program it belongs. The 8 bytes in front of each function therefore contain the address of a `function_origin`, which has:

- the number of the function, so that `machine_program` can call it
- an address that the runtime gives to `generate`: that of the `runtime` object

The word is in front of the [check of the stack](machine-layer.md#check-of-the-stack), which is where the address of a function points to. It is never executed.

A function value never contains the address of an external function itself. The compiler makes [a function around it](functions-as-values.md#external-functions), which has the same word.

## Structs and addresses

This is added in part 3. In the bytecode, `call_external` passes values as every [other call](structs-and-references.md#calls) does: a struct as the address of a copy, and the address for a struct as result comes first. Only the `c_signature` tells what C expects.

| Type in the `c_signature` | Used for | What C receives |
|---|---|---|
| `address` | `ptr`, `ref`, `T[]`, `T[n]`, `string` | the address |
| `struct` | a struct as parameter or result | the struct itself |

- A `ref` parameter only passes its address, and null is allowed. For a `ref` as result, the emitter adds the size.
- An array passes the address of the variable itself, without a copy, because C [can keep that address](../../language/functions.md#lists-of-addresses).
- An argument for `...` can also be an `address`, or a struct.

The `c_signature` does not contain the arguments for `...`, because they differ for each call. The function with the call therefore has a list `variable_argument_types`, with what C receives for the variable arguments of all its calls. The fixed value of a `call_external` is the place of its first one.

A `struct` has a size, an alignment, and the floating-point type of all its values if they have the same one. More is not needed on any platform:

| | ARM64 on macOS | x64 on Windows |
|---|---|---|
| 1 to 4 values, all `f32` or all `f64` | each in a floating-point register | as every other struct |
| other struct, at most 16 bytes | in one or two integer registers | 1, 2, 4 or 8 bytes: as an integer of that size. Every other size: the address of the copy. |
| larger than 16 bytes | the address of the copy | the address of the copy |
| result in registers | as a parameter, from the first register on | 1, 2, 4 or 8 bytes: in `rax` |
| every other result | the address for it is in `x8` | the address for it is the first parameter |
| not enough registers left | completely on the stack, never divided | the stack |
| empty struct | is not passed | is not passed |

- The caller always makes the copy, so its address can be given to C directly. Windows needs a copy at a multiple of 16 bytes. The layer therefore makes another one there if the alignment of the struct is lower.
- On Windows, a floating-point argument for `...` is also put in an integer register, just before the call. `asmjit` does not know that this register is no longer free. For a call with `...`, the address of the function is therefore in a stack slot, and not in a register.
- If the result is an [enum](../../language/types/enums.md), the same check follows as for the conversion of a number. This also holds for a function of the host.
- `c_struct_passing` determines this, and is different for each processor. A struct is divided into parts that `asmjit` passes as ordinary values. A part of 3, 5, 6 or 7 bytes is first copied to a slot of 8 bytes, so that nothing after the struct is read.
- `asmjit` does not know `x8` as the place of an address, or several registers for a result. The layer sets these registers itself, as it does for the places on the stack. This is the least certain part, so it is built first in step 6.
- A struct counts as 4 of the 32 [values for a C function](limits.md), as a parameter and as a result, because it can take that many registers.

The functions for the tests are added to `tests/c_library`: structs of 1, 2, 3, 4, 8, 12, 16, 17 and 24 bytes, with 1 to 5 floating-point values, and with integers and floating point together. Each is tested as a parameter, as a result, after the registers are full, and for `...`.

## Classes

| Folder | Class | Responsibility |
|---|---|---|
| `shared` | `platform` | The platforms and `current_platform` |
| `shared/bytecode` | `external_function`, `external_library`, `function_declaration`, `callable_function`, `c_type`, `c_struct`, `c_value_type`, `c_signature` | Only data. A `callable_function` is a function that the host can call. |
| | `external_function_verifier`, `c_type_verifier` | The rules of [Verification](#verification) |
| `compiler/frontend/emit/calls` | `argument_emitter` | Also the arguments for C, which only gets the address of a `ref`, array or [text](strings.md#c) |
| `compiler/frontend/emit` | `external_function_emitter` | The list of external functions, from the attributes |
| | `c_type_translator` | What C receives for a type |
| | `function_declarations` | The declaration of a function |
| `compiler/backend` | `external_target` | Only data |
| `compiler/backend/targets/native` | `function_origin` | Only data |
| `compiler/backend/targets/native/lowering` | `host_call_lowering`, `c_call_lowering` | The two kinds of calls. `call_lowering` only chooses. |
| | `host_call_adapter` | The adapter of each host function |
| `compiler/backend/targets/native/machine` | `c_call_signature` | Only data |
| | `c_call_operations` | `call_c`, with a `.cpp` file for each processor |
| | `c_struct_operations` | Reads and writes the parts of a struct |
| | `shared_slot`, `c_call_slot_sizes` | Only data: the uses of the stack that all calls of a function share, and how much a call to C needs of them |
| `compiler/backend/targets/native/machine/arm64` | `c_call_layout` | The places of the arguments on macOS |
| | `c_struct_passing` | In which registers a struct is passed on macOS |
| `compiler/backend/targets/native/machine/x64` | `c_struct_passing` | How a struct is passed on Windows |

## Order of building

Each step is tested before the next one starts, and has the code for both processors.

1. `call_c` in the machine layer, first with variable arguments and small integers on the stack. This is the least certain part.
2. `platform`, and the new parts of the bytecode with their verification.
3. The parser and type checker: `platform`, repeated attributes, and `...`.
4. The emitter and the lowering of both kinds of calls, with the word in front of a function.
5. The runtime, in the [order that is described there](../../runtime/external-functions.md#order-of-building).

## Tests

| Folder | Tests |
|---|---|
| `tests/c_library` | Not a test, but a small library in C that CMake builds with the C compiler of the platform. Its functions return what they received, so that a value in the wrong place is noticed. |
| `tests/backend/machine` | `call_c` with that library: every type in a register and on the stack, small integers next to each other on the stack, negative values, a mix of integers and floating point, variable arguments, and 32 arguments |
| `tests/backend` | Both kinds of calls, a host function that fails, a second call from the host inside the first one, and the word in front of a function |
| `tests/bytecode` | The verification, with correct and incorrect functions |
| `tests/parser` | Each new error, `...`, and an attribute for each platform |
| `tests/emit` | The calls, and the two lists of declarations |
