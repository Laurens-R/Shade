# Host interface

The *host* is the C++ program that runs a Shade program. The `shade` command is a host, and so is an application that uses Shade for scripts. This document describes the C++ interface between the host and the runtime. The rules of the language are in [Exchanging values with the host](../language/functions.md#exchanging-values-with-the-host).

The interface is only available in C++. The host and the runtime are built with the same compiler and the same version of the standard library.

## Overview

One object of the class `shade::runtime` runs one Shade program. Several objects can exist next to each other. They share nothing.

```cpp
shade::string read_line(shade::runtime &runtime) {
    std::string line;
    std::getline(std::cin, line);

    return runtime.create_string(line);
}

shade::runtime runtime;
runtime.add_function<read_line>("read_line");

const auto loaded = runtime.load(bytecode);     // std::expected<void, std::vector<shade::load_error>>
const auto exit_code = runtime.run();           // std::expected<int32_t, shade::runtime_error>
```

| Step | Method | What happens |
|---|---|---|
| 1. Register | `add_function`, `add_struct`, `add_enum` | The host tells what it supplies. Nothing is compared yet. |
| 2. Load | `load` | The program is loaded, and compared with everything that was registered, see [Checks while loading](#checks-while-loading). |
| 3. Run | `run` | The module-level statements run, and then `main`. The result is the exit code: 0, or the value of `exit`. |
| 4. Call | `find_function` | Optional: the host calls functions of the program, see [Calling Shade](#calling-shade). |
| 5. End | the destructor of `runtime` | The program ends, see [End of the program](#end-of-the-program). |

Registering after `load`, or calling `load` or `run` twice, is an error in the host. It throws a `std::logic_error`. So does a call to a Shade function from outside the program before `run` has finished.

## Host functions

`add_function<function>(path)` connects a C++ function to the function with `@external_host` that has this [path](../language/modules.md#paths), such as `game::draw`.

- The parameter types and the return type are derived from the C++ function during the compilation of the host. The host does not write them again.
- If the first parameter is a `shade::runtime &`, it receives the runtime that makes the call. It is not a parameter in Shade.
- Several functions can be registered with the same path. The parameter types determine which overload each one belongs to.
- Default values belong to the declaration in Shade. The C++ function always receives all arguments.

## Types

Each Shade type has one C++ type:

| Shade | C++ |
|---|---|
| `i8` to `i64`, `u8` to `u64` | `int8_t` to `int64_t`, `uint8_t` to `uint64_t` |
| `f32`, `f64`, `bool` | `float`, `double`, `bool` |
| enum | an `enum class` that is [registered](#structs-and-enums) |
| struct | a C++ struct that is [registered](#structs-and-enums) |
| struct that must be released | `shade::value<T>` |
| `string` | `shade::string` |
| `ref T`, `owned ref T` | `shade::reference<T>`, `shade::owned_reference<T>` |
| `T[]`, `owned T[]` | `shade::array<T>`, `shade::owned_array<T>` |
| `T[n]` | `std::array<T, n>` |
| `ptr T`, `ptr ptr T` | `T *`, `T **` |
| `ref func(A) -> R`, `owned ref func(A) -> R` | `shade::function<R(A)>`, `shade::owned_function<R(A)>` |

- `const` belongs to the same part of the type as in Shade: `const ref T` is a `shade::reference<const T>`, `const T[]` a `shade::array<const T>`, and `const ptr T` a `const T *`.
- `owned` holds for everything inside an array, as in [Shade](../language/types/arrays.md#ownership). `owned i32[][]` is therefore a `shade::owned_array<shade::owned_array<int32_t>>`, and `owned (ref node)[]` a `shade::owned_array<shade::reference<node>>`.
- A struct must be released if it has a destructor, or a field that must be released. A C++ destructor cannot know this, so such a struct is passed by value as a `shade::value<T>`.

### Behaviour

The types follow the rules of Shade, so that the same mistake gives the same error:

- `shade::string`, `shade::reference`, `shade::array`, the owned types and the function types take 16 bytes, with the [layout](../language/types/layout.md#layout) of Shade. They can be used as a field of a registered struct and as an element of an array.
- The owned types, `shade::value` and `shade::string` can be moved, but not copied with `=`. The host copies a string with `runtime.create_string`.
- Their destructor releases the value as Shade would, and also runs a destructor that is written in Shade.
- All of them can be null, except for `shade::value`. Using a null value, or an index that is out of bounds, throws a `shade::runtime_error`, in debug and release builds.
- A debug build also checks whether the object behind a `shade::reference` [still exists](../language/structs.md#using-a-released-object).

A `shade::reference`, `shade::array` or `shade::function` does not own anything. The host can only keep it after the call if it knows that the owner still exists, as in Shade.

## Creating values

All memory of a Shade program comes from its runtime. Shade can therefore release every value, no matter who created it.

| Method | Result | No memory left |
|---|---|---|
| `create_string(std::string_view)` | `shade::string` with a copy of the text | throws `shade::runtime_error` |
| `create_array<T>(length)` | `shade::owned_array<T>`, each element has its zero value | throws `shade::runtime_error` |
| `create_object<T>(arguments...)` | `shade::owned_reference<T>` | null, as [`new`](../language/structs.md#objects-with-their-own-memory) |
| `create_function<R(A)>(callable)` | `shade::owned_function<R(A)>` that calls the C++ lambda or function object | throws `shade::runtime_error` |

- If the struct in Shade has constructors, `create_object` calls the one of which the parameter types are the same as those of the arguments. Without a constructor, the argument is one value of `T`, or nothing for the zero value.
- An array of which the elements have no zero value cannot be created with a length. `create_array` then receives a `std::vector<T>` and moves its elements.
- An object of `create_function` starts with a release address, as the [struct of a lambda](../compiler/function-values.md#the-struct-of-a-lambda). Shade can therefore release it without knowing where it comes from.

## Structs and enums

The host writes a C++ struct with the same fields, and registers it with its path in Shade:

```cpp
struct point {
    int32_t x;
    int32_t y;
};

runtime.add_struct<point>("point")
    .field<&point::x>("x")
    .field<&point::y>("y");

enum class color : int32_t { red, green };

runtime.add_enum<color>("color");
```

- Every field must be registered, also a `private` one, because the host can access it.
- An instance of a generic struct is registered with its arguments: `add_struct<box_of_integers>("box<i32>")`.
- If a struct has a constructor in Shade, the host should use `create_object`. Whether the host fills such a struct in directly is not checked.

## Checks while loading

`load` compares the program with everything that is registered, before the first statement runs. It returns all differences, not only the first one:

| Difference | Reported when |
|---|---|
| Function is missing | A function with `@external_host` has no registered function with its path and parameter types |
| Function is unknown | A registered function belongs to no function with `@external_host` |
| Wrong return type | The path and parameter types match, but the return type does not |
| Type is not registered | A registered function uses a C++ struct or enum that is not registered |
| Type is unknown | The path of a registered struct or enum does not exist in the program |
| Struct is different | The size, the number of fields, or the name, type or offset of a field is not the same |
| Enum is different | The integer type is not the same |
| Invalid bytecode | The program cannot be read |

After an error, the program cannot run.

A function with `@external_c` is not checked here. If it does not exist, that is a runtime error at the first call.

## Calling Shade

The host can call two kinds of functions: a function value that it received, and a function that it finds by its path.

```cpp
const auto update = runtime.find_function<void(double)>("game::update");    // std::optional<shade::function<void(double)>>

if (update) {
    (*update)(0.016);
}
```

- The types must be exactly those of the function in Shade. They also choose between overloads. If nothing matches, the result is empty.
- A `private` function, a function in a private module, a method and a template of a generic function cannot be found.
- The compiler therefore keeps every other function in the bytecode, also if Shade never calls it.
- A Shade function can call a host function that calls Shade again. All these calls count for the [largest depth](../language/functions.md#calling-a-function).

## Errors and `exit`

| Event | Effect |
|---|---|
| An exception derived from `std::exception` leaves a host function | a runtime error in Shade, with the text of `what()` |
| Any other exception leaves a host function | a runtime error in Shade, with a general text |
| A runtime error in Shade | the program ends; `run` returns a `shade::runtime_error`, and a call by the host throws it |
| `exit` in Shade | the program ends; `run` returns the code, and a call by the host throws a `shade::program_exit` with the code |

Between two calls in Shade, there can be C++ functions of the host. Both events pass through these as a C++ exception, so that the destructors of C++ run. `shade::program_exit` is not derived from `std::exception`, so that a general `catch (const std::exception &)` does not stop it.

A `shade::runtime_error` contains the text of the error, and the file and line in the Shade source where it happened. For an exception of a host function, that is the call of that function.

If the host catches one of these exceptions, the program has still ended. Every later call throws the same exception again.

A failure that the program should handle itself is not an exception. The host function returns a value for it, such as null.

## End of the program

The variables of modules live as long as the `shade::runtime` object, so the host can call functions after `run` has finished.

| The program | What the destructor of `runtime` does |
|---|---|
| finished normally | It releases the variables of all modules, in the reverse order in which they got their value. Destructors in Shade run. Then it releases all memory. |
| ended by `exit` or a runtime error | It releases all memory. No destructor in Shade runs. |

- An exception from a destructor in Shade cannot leave the destructor of `runtime`. The host can call `runtime.end()` first, which does the same and returns a `std::expected<void, shade::runtime_error>`.
- Values that the host still owns must be released before the `runtime` object. A debug build checks this.
- After `exit` or a runtime error, the destructor of such a value does nothing.

## Threads

A `runtime` object and all its values belong to the thread that called `load`. A debug build checks this, and throws a `std::logic_error` for another thread. A release build does not check it. Several `runtime` objects can each run on their own thread.

## Requirements for other designs

- **Memory manager:** a value of 16 bytes has no room for the runtime that it belongs to. The memory manager must therefore be able to find the runtime from the address of a block, so that the destructor of a `shade::string` or `shade::owned_reference` can release it. All blocks of a runtime can be released at once.
- **Bytecode:** it contains the paths and types of all functions, structs with their fields, and enums that can be compared or found, and the code that releases each registered struct.

## Tests

The tests belong in `tests/runtime`. They register functions and types in a `runtime`, load a program and check the results. They need the code generation, which does not exist yet.
