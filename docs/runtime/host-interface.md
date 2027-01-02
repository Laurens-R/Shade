# Host interface

The *host* is the C++ program that runs a Shade program. The `shade` command is a host, and so is an application that uses Shade for scripts. This document describes the C++ interface between the host and the runtime. The rules of the language are in [Exchanging values with the host](../language/functions.md#exchanging-values-with-the-host).

The interface is only available in C++. The host and the runtime are built with the same C++ compiler and the same version of the standard library. The host links the library [`shade_runtime`](standalone-programs.md#the-runtime-library). It does not need the compiler of Shade if it loads a [bytecode file](../compiler/code-generation/bytecode-file.md).

## Overview

One object of the class `shade::runtime` runs one Shade program. Several objects can exist next to each other. They share nothing.

```cpp
shade::runtime_string read_line(shade::runtime &runtime) {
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
| 1. Register | `add_function`, `add_optional_function`, `add_library_folder`, `add_struct`, `add_optional_struct`, `add_enum`, `add_optional_enum` | The host tells what it supplies. Nothing is compared yet. |
| 2. Load | `load`, `load_file` or `load_bytes` | The program is loaded from the result of the compiler, a file or [bytes in memory](standalone-programs.md#the-runtime-library), and compared with everything that was registered, see [Checks while loading](#checks-while-loading). |
| 3. Run | `run` | The module-level statements run, and then `main`. The result is the exit code: 0, or the value of `exit`. |
| 4. Call | `find_function` | Optional: the host calls functions of the program, see [Calling Shade](#calling-shade). |
| 5. End | the destructor of `runtime` | The program ends, see [End of the program](#end-of-the-program). |

What this document says about `load` also holds for the other two. Registering after `load`, loading twice, or calling `run` twice is an error in the host. It throws a `std::logic_error`. So does a call to a Shade function from outside the program before `run` has finished.

## Host functions

`add_function<function>(path)` connects a C++ function to the function with `@external_host` that has this [path](../language/modules.md#paths), such as `game::draw`.

- The parameter types and the return type are derived from the C++ function during the compilation of the host. The host does not write them again.
- If the first parameter is a `shade::runtime &`, it receives the runtime that makes the call. It is not a parameter in Shade.
- Several functions can be registered with the same path. The parameter types determine which overload each one belongs to.
- Default values belong to the declaration in Shade. The C++ function always receives all arguments.
- `add_optional_function<function>(path)` does the same for a function that the program does not have to declare. It is for a host that supplies the same functions to different programs.

### C libraries

`add_library_folder(folder)` adds a folder in which the libraries of functions with `@external_c` are [searched](external-functions.md#finding-a-c-function), before the operating system searches them. The folders are used in the order in which they were added.

## Types

Each Shade type has one C++ type:

| Shade | C++ |
|---|---|
| `i8` to `i64`, `u8` to `u64` | `int8_t` to `int64_t`, `uint8_t` to `uint64_t` |
| `f32`, `f64`, `bool` | `float`, `double`, `bool` |
| `char` | `char32_t` |
| enum | an `enum class` that is [registered](#structs-and-enums) |
| struct | a C++ struct that is [registered](#structs-and-enums) |
| struct that must be released | `shade::value<T>` |
| `T[n]` with elements that must be released | `shade::value<std::array<T, n>>`, also if the element is an owned type |
| `string` | `shade::runtime_string` |
| `ref T`, `owned ref T` | `shade::reference<T>`, `shade::owned_reference<T>` |
| `T[]`, `owned T[]` | `shade::array<T>`, `shade::owned_array<T>` |
| `T[n]` | `std::array<T, n>` |
| `ptr T`, `ptr ptr T` | `T *`, `T **` |
| `ref func(A) -> R`, `owned ref func(A) -> R` | `shade::function<R(A)>`, `shade::owned_function<R(A)>` |

- `const` belongs to the same part of the type as in Shade: `const ref T` is a `shade::reference<const T>`, `const T[]` a `shade::array<const T>`, and `const ptr T` a `const T *`. A function value refers to nothing that can be changed, so `const ref func() -> R` is a `const shade::function<R()>`, as a field or an element. For a parameter or result, it is the same as `ref func() -> R`.
- A `ref` or `ptr` of an array belongs to its elements, as in [Shade](../language/types/arrays.md#arrays). `ptr i32[2]` is therefore a `std::array<int32_t *, 2>`. A pointer or `shade::reference` to a `std::array` has no Shade type, and does not compile. The same holds for every other C++ type that Shade does not have:
  - a pointer, `shade::reference` or `shade::owned_reference` to a `shade::reference`, `shade::owned_reference`, `shade::array`, `shade::owned_array`, `shade::function`, `shade::owned_function` or `shade::value`. A `shade::reference<shade::array<T>>` is therefore not possible: a `shade::array<T>` is a reference already.
  - a pointer to a `shade::runtime_string`, because Shade has no `ptr string`. A `shade::reference` to one is possible.
  - a `const` element or pointer that leads to something that can be changed, such as `shade::array<const shade::reference<T>>`. In Shade, `const` holds for everything behind it. `shade::array<shade::reference<const T>>` is the type for `const ref T[]`, although C++ then does not prevent that an element is replaced.
- `owned` holds for everything inside an array, as in [Shade](../language/types/arrays.md#ownership). `owned i32[][]` is therefore a `shade::owned_array<shade::owned_array<int32_t>>`, and `owned (ref node)[]` a `shade::owned_array<shade::reference<node>>`.
- A struct must be released if it has a destructor, or a field that must be released. A C++ destructor cannot know this, so such a struct is passed by value as a `shade::value<T>`.

### Behaviour

The types follow the rules of Shade, so that the same mistake gives the same error:

- `shade::runtime_string`, `shade::reference`, `shade::array`, the owned types and the function types take 16 bytes, with the [layout](../language/types/layout.md#layout) of Shade. They can be used as a field of a registered struct and as an element of an array.
- The owned types and `shade::value` can be moved, but not copied with `=`. A `shade::runtime_string` can also be copied: both then use the [same text](strings.md#host), which cannot be changed.
- Their destructor releases the value as Shade would, and also runs a destructor that is written in Shade.
- All of them can be null, except for `shade::value`. Using a null value, or an index that is out of bounds, throws a `shade::runtime_error`, in debug and release builds.
- If an argument is a `shade::value` that has been moved already, the call throws a `shade::runtime_error` before anything is passed. The host then still owns all other arguments.
- Whether the object behind a `shade::reference` [still exists](../language/structs.md#using-a-released-object) is not checked, as in Shade.

A `shade::reference`, `shade::array` or `shade::function` does not own anything. The host can only keep it after the call if it knows that the owner still exists, as in Shade.

## Creating values

All memory of a Shade program comes from its runtime. Shade can therefore release every value, no matter who created it.

| Method | Result | No memory left |
|---|---|---|
| `create_string(std::string_view)` | `shade::runtime_string` with a copy of the text | throws `shade::runtime_error` |
| `create_array<T>(length)` | `shade::owned_array<T>`, each element has its zero value | throws `shade::runtime_error` |
| `create_object<T>(arguments...)` | `shade::owned_reference<T>` | null, as [`new`](../language/structs.md#objects-with-their-own-memory) |
| `create_value<T>(arguments...)` | `shade::value<T>`. For a `std::array`, each element has its zero value. | needs no block |
| `create_function<R(A)>(callable)` | `shade::owned_function<R(A)>` that calls the C++ lambda or function object | throws `shade::runtime_error` |

- If the struct in Shade has constructors, `create_object` and `create_value` call the one of which the parameter types are the same as those of the arguments. If two [are the same for C++](external-functions.md#functions-that-are-the-same-for-c), this throws a `std::logic_error`. Without a constructor, the argument is one value of `T`, or nothing for the zero value.
- An array of which the elements have no zero value cannot be created with a length. `create_array` then receives a `std::vector<T>` and moves its elements. Braces always give elements, and a number gives the length: `create_array<int32_t>({5})` has one element, and `create_array<int32_t>(5)` has five. For a fixed array, `create_value<std::array<T, n>>` receives a `std::array<shade::value<T>, n>` in the same way. If one of its elements has been moved already, that throws a `shade::runtime_error`, and the other elements are still released.
- An object of `create_function` starts with a release address, as the [struct of a lambda](../compiler/function-values.md#the-struct-of-a-lambda). Shade can therefore release it without knowing where it comes from. The function type must be used in the program, in something that the host can exchange, see [Creating a function](external-functions.md#creating-a-function).

## Data of the host

A host function can need data that stays between two calls, such as a list of open files. `runtime.get_host_data<T>()` returns a `T &` that belongs to this runtime:

```cpp
void add_score(shade::runtime &runtime, const int32_t score) {
    runtime.get_host_data<score_list>().add(score);
}
```

- The first call for a type makes the object, with the constructor of `T` without arguments. Later calls return the same one. It never moves.
- Each runtime has its own objects, so several runtimes still share nothing.
- The destructor of `runtime` destroys them, in the reverse order in which they were made. This is after the program has ended and the functions of `create_function` have been destroyed, so a destructor in Shade can still use them. It also happens after `exit` or a runtime error.
- Such an object must not contain values of Shade, because it can outlive them.
- It can be called in every state, also before `load`.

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
- A field with a value that is `const` in Shade is `const` in C++ as well, and the other way around.
- An instance of a generic struct is registered with its arguments: `add_struct<box_of_integers>("box<i32>")`.
- If a struct has a constructor in Shade, the host should use `create_object`. Whether the host fills such a struct in directly is not checked.

### Optional types

`add_optional_struct<T>(path)` and `add_optional_enum<T>(path)` do the same for a type that the program does not have to contain. They are for a host that supplies the same functions to different programs, next to `add_optional_function`.

- If the program has the type, it is compared as every other one.
- If it does not, nothing is reported. Creating a value of the type throws a `std::logic_error`, as for a type that is not registered.

## Checks while loading

`load` compares the program with everything that is registered, before the first statement runs. It returns all differences, not only the first one:

| Difference | Reported when |
|---|---|
| Function is missing | A function with `@external_host` has no registered function with its path and parameter types |
| Function is unknown | A registered function that is not optional belongs to no function with `@external_host` |
| Wrong return type | The path and parameter types match, but the return type does not |
| Function is ambiguous | Two functions with `@external_host` only differ in a [`const` that C++ does not have](external-functions.md#functions-that-are-the-same-for-c), such as `f(const i32)` and `f(i32)` |
| Type is not registered | A registered function uses a C++ struct or enum that is not registered |
| Type is unknown | The path of a registered struct or enum that is not optional does not exist in the program |
| Struct is different | The size, the number of fields, or the name, type or offset of a field is not the same |
| Enum is different | The integer type is not the same |
| File cannot be read | `load_file` cannot open or read its file |
| Invalid bytecode | The program is not correct, or the [bytecode file](../compiler/code-generation/bytecode-file.md#reading) is damaged or made by another build of Shade |
| Processor is not supported | The x64 processor does not have AVX, or it does not have AVX2 and the program uses [SIMD types](../language/types/simd.md#supported-processors) |
| No memory left | There is not enough memory for the variables of the modules or for the code |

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

- The types must be exactly those of the function in Shade. They also choose between overloads. If nothing matches, the result is empty. If two functions match, because they [are the same for C++](external-functions.md#functions-that-are-the-same-for-c), `find_function` throws a `std::logic_error`.
- A `private` function, a function in a private module, a method, a template of a generic function and a function with a [SIMD type](../language/types/simd.md) in its signature cannot be found.
- In a debug build, every other function can be found, also if Shade never calls it. In a release build, a function needs [`@preserve`](../language/attributes.md#functions-that-stay) to be found, see [What a release build removes](#what-a-release-build-removes).
- A Shade function can call a host function that calls Shade again. All these calls count for the [largest depth](../language/functions.md#calling-a-function).

### What a release build removes

A release build only contains [what the program itself can reach](../compiler/optimizer.md#7-functions-without-a-use). The compiler does not know what the host will use, and keeps nothing for it, except for functions and structs with [`@preserve`](../language/attributes.md#functions-that-stay).

| The host uses | In a release build |
|---|---|
| `find_function` | With `@preserve`, the function is always found. Without it, the result is empty if the function is gone. That is certain if Shade never uses it. It can also happen if Shade does, because the calls of a function can be replaced by its code. |
| `create_object` or `create_value` with a constructor | throws a `std::logic_error` if the constructor is gone, or if the program does not exchange the struct with the host: ``cannot be created: a release build does not keep this constructor for the host. `@preserve` before the struct keeps it`` |
| `create_object`, `create_value` or `create_array` with a zero value | the same for the zero value. For a struct without a constructor, the function that writes it is only made for the host, so it is always gone. The host can also give a complete value, as in `create_object<point>(point{})`. |
| one of these for a struct with `@preserve` | works as in a debug build |
| one of these for another struct that must be released, but that the program does not exchange with the host | throws a `std::logic_error` before anything is made, because the host could not release it |
| `create_function` | throws a `std::logic_error` if the program does not exchange the function type with the host. `@preserve` before a function with this type as a parameter or result keeps it, if the host can find the function. |

Everything else works as in a debug build. This includes every value that a function of the host receives or returns, and its release with the destructors in Shade. `load` compares the same functions and types.

There are two ways to let the host call a function of Shade:

```shade
@external_host
func set_listener(ref func(i32) listener);

@preserve
func update(f64 seconds) {          // 1. the host finds it by its path
    // ...
}

func on_key(i32 key) {              // 2. the program gives it to the host
    // ...
}

set_listener(on_key);
```

The second one needs no `@preserve`, because the program uses the function itself. The host can keep this `shade::function` and call it as long as the program exists, also after `run`.

Put [`@preserve`](../language/attributes.md#structs-that-stay) before every struct that the host creates itself. [Everything that the struct uses](../language/attributes.md#what-is-preserved-with-it), such as the structs in its fields, is then preserved as well. A struct that the host only receives and returns does not need it. Neither do numbers, texts and enums, because their zero value needs no function.

## Running tests

In a [test build](testing.md#a-test-build), `run` does not call `main`. The host then runs the [tests](../language/attributes.md#tests) itself:

| Method | What it does |
|---|---|
| `get_tests()` | Gives the path and the position of each test, in the order of the source. In any other build, the list is empty. |
| `run_test(number)` | Calls the test with this index in the list. It is only allowed after `run` has finished, and passes on a runtime error or `exit` as every other [call by the host](#errors-and-exit). |
| `has_ended()` | Whether a runtime error or `exit` has ended the program, also `exit 0`. |
| `get_call_position()` | Gives a host function the [position of the check](testing.md#position-of-a-check) that calls it. In any other build, it throws a `std::logic_error`. |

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

- An exception from a destructor in Shade cannot leave the destructor of `runtime`. The host can call `runtime.end()` first, which does the same and returns a `std::expected<int32_t, shade::runtime_error>` with [how the program ended](memory.md#end-of-the-program): the runtime error, the code of `exit`, or otherwise 0.
- Values that the host still owns must be released before the `runtime` object. If one is released after `runtime.end()`, that does nothing: its destructor in Shade does not run. A block that is left at the end is not an error, but in a debug build the host can [ask which lines created it](memory.md#end-of-the-program).
- The host can [limit the memory](memory.md#showing-and-limiting-memory) of a program with `set_memory_limit`.
- After `exit` or a runtime error, the destructor of such a value does nothing.

## Threads

A `runtime` object and all its values belong to the thread that called `load`. A debug build checks this, and throws a `std::logic_error` for another thread. A release build does not check it. Several `runtime` objects can each run on their own thread.

## Requirements for other designs

- **[Memory manager](memory.md):** a value of 16 bytes has no room for the runtime that it belongs to. The memory manager must therefore be able to find the runtime from the address of a block, so that the destructor of a `shade::runtime_string` or `shade::owned_reference` can release it. All blocks of a runtime can be released at once.
- **Bytecode:** it contains the paths and types of all functions, structs with their fields, and enums that can be compared or found, and the code that releases each registered struct.

## Tests

The tests belong in `tests/runtime`. They register functions and types in a `runtime`, load a program and check the results.
