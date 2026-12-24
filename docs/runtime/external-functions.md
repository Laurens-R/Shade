# External functions in the runtime

This document describes how the runtime finds functions of the host and of C, how errors pass through them, and how the host calls Shade. What the host sees of it is in [Host interface](host-interface.md). The generated code for a call is in [External functions](../compiler/code-generation/external-functions.md).

Only numbers and `bool` are described here, for [part 2](../compiler/code-generation/translation.md#order-of-building).

## Registering a host function

`add_function<function>(path)` makes a `host_function` out of the C++ function while the host is compiled:

| Field | Contents |
|---|---|
| declaration | the path, and the names of the types in Shade |
| call | a function that takes the values from memory, calls the C++ function, and stores the result |
| is optional | whether the program can do without it |

- `host_type<T>` gives the name in Shade for a C++ type. It only exists for the types in the [table](host-interface.md#types). Any other type, such as `long` on macOS, is an error while the host is compiled, with a text that says which type is not possible.
- A first parameter `shade::runtime &` is not a part of the declaration.
- A function that is `noexcept` is also possible.
- Registering the same path and parameter types twice throws a `std::logic_error`.

## Comparing with the program

`load` compares the declarations of the host with those in the bytecode, as described in [Checks while loading](host-interface.md#checks-while-loading). Two functions belong together if the path and all parameter types are the same text.

All errors are returned together with those of the [other steps](loading-and-running.md#loading). The text of a missing function contains the declaration that the program needs, such as `print(i64)`. If the host has a function with the same path but other types, the text shows these too.

## Finding a C function

`load` searches all C functions of the program, also those that are never called. Their addresses are then fixed values in the code, so a call costs nothing extra.

1. Choose the library: that of the current platform, or otherwise the one without a platform.
2. Add the extension of the platform to the name.
3. If one of the folders of the host contains that file, load it. The first folder comes first. If that file cannot be loaded, the search ends with an error, because another library with the same name would be a surprise.
4. Otherwise, ask the operating system for the name.
5. Search the function in the library.

| | macOS | Windows |
|---|---|---|
| Load | `dlopen` | `LoadLibraryExW` for a file in a folder, so that libraries next to it are found as well, and `LoadLibraryW` for a name |
| Find | `dlsym` | `GetProcAddress` |
| Release | `dlclose` | `FreeLibrary` |
| Text of an error | `dlerror` | `FormatMessageW` |

- Each library is loaded once for each `runtime` object.
- The libraries are released by the destructor of the `runtime`, after everything else.
- Loading a library can run code of that library. This happens in `load`, also if the program never calls it.

### C functions that do not exist

If a step fails, that is no error in `load`. The function gets a `host_target` instead, that only stores the text of the error and reports that it failed. The first call therefore gives a runtime error with the place of that call:

| Failed | Text |
|---|---|
| step 1 | The C function `abs` has no library for this platform. |
| step 3 or 4 | The library `libc` cannot be loaded: *text of the operating system* |
| step 5 | The library `libc` has no function `abs`. |

## Errors through host functions

The function that calls a host function catches everything, because no exception can pass through generated code. It returns true if the program must end:

| Event | What happens |
|---|---|
| The host function returns normally, and the program still runs | The program continues. |
| An exception derived from `std::exception` | The program ends with a runtime error, with the text of `what()`. |
| Any other exception | The same, with the text "A function of the host failed." |
| The program has ended during the call, because Shade code that the host called gave an error or used `exit` | The first error or exit code stays. It plays no part how the host function ended. |

The last row also holds if the host caught the exception and returned normally. The program has still ended.

The generated code then calls `leave` with `external_function_failed` and the position of the call. The runtime combines this with the stored text to a `runtime_error`. For an error in Shade code that the host called, it keeps the first error with its own position.

If the host and Shade call each other several times, this happens for each level. In between, the error passes through the C++ functions of the host as an ordinary exception.

## Calling Shade

`find_function<R(A...)>(path)` searches the [functions for the host](../compiler/code-generation/external-functions.md#in-the-bytecode) in the bytecode, by the same texts as above. `load` keeps this list. It can be called in every state after a successful `load`, and otherwise throws a `std::logic_error`.

A `shade::function` contains only the 16 bytes of a [function value](../compiler/function-values.md). A call does this:

1. If the call address is null: throw a `runtime_error` without a place.
2. Read the [word in front of the function](../compiler/code-generation/external-functions.md#word-in-front-of-a-function), which gives the runtime and the number of the function.
3. Check the state, and in a debug build the thread.
4. Call the function through memory, and return its result.

| State | Effect of a call |
|---|---|
| `loaded` | a `std::logic_error`, because the variables of modules have no value yet |
| `running`, `finished` | the call |
| `ended` | throws the same error or exit code again |

A `shade::function` must not be called after its `runtime` has been destroyed. This cannot be checked.

If Shade gives a runtime error, the program is `ended`, and the call throws the `runtime_error`. For `exit`, it throws a `program_exit`. That class is not derived from `std::exception`, and has the exit code.

### Stack

The runtime counts how many calls of the host into Shade are busy. The first one determines the [limit of the stack](loading-and-running.md#stack), and calls inside it keep that limit. On Windows, the pages of the stack are only made ready again if the limit is lower than ever before, so that calling a function many times costs little.

## Types of part 3

With [part 3](../compiler/code-generation/structs-and-references.md), a function of the host can also use these types of the [host interface](host-interface.md#types):

| Shade | C++ | In the memory for the arguments |
|---|---|---|
| enum | a registered `enum class` | its integer |
| struct | a registered struct | the address of a copy |
| `T[n]` | `std::array<T, n>` | the address of a copy |
| `ptr T`, `ptr ptr T` | `T *`, `T **` | the address |
| `ref T` | `shade::reference<T>` | two places: the address and the size |

- For a struct or array as result, the first argument is the address for it. This is the same order as in the [bytecode](../compiler/code-generation/structs-and-references.md#calls), so the runtime needs no rules of its own.
- A registered struct must be `trivially_copyable` and have a standard layout, which is checked when the host is compiled. For a struct that must be released, see [Types of part 4](#types-of-part-4).
- `shade::reference` throws a `shade::runtime_error` if it is null and its value is used. It does not check whether the object still exists.

### Registering

`add_struct` and `add_enum` store the path, the size, and the fields with their offset and type. The path of a C++ type is only known by the `runtime` object, and can be registered after a function that uses it. A `host_function` therefore keeps a description of its types, and `load` makes the texts of the declaration out of it.

`load` then compares each registered type with the list in the [bytecode](../compiler/code-generation/structs-and-references.md#types-in-the-bytecode), and reports all [differences](host-interface.md#checks-while-loading): not registered, unknown, or different. A type that the program has and the host does not use is not an error.

### Added classes

| Folder | Class | Responsibility |
|---|---|---|
| `runtime` | `reference` | `shade::reference` |
| `runtime/host` | `host_type_description` | A C++ type in a declaration, before the paths are known |
| | `host_struct`, `host_enum` | Only data |
| | `struct_registration` | The result of `add_struct`, with `field` |
| | `null_reference` | The error for the use of a value that is null |
| | `type_name` | The name of a C++ type for an error text, for each platform |
| | `host_type_list` | All registered types, and the comparison with the program |

### Tests

`tests/runtime` tests each type as a parameter and as a result, in both directions, and each difference in `load`. `tests/programs` has a program that exchanges structs with the host in several levels.

## Types of part 4

With [part 4](../compiler/code-generation/objects-and-ownership.md), a function of the host can also use these types:

| Shade | C++ | In the memory for the arguments |
|---|---|---|
| `T[]` | `shade::array<T>` | two places: the address and the length |
| `owned T[]` | `shade::owned_array<T>` | the same |
| `owned ref T` | `shade::owned_reference<T>` | two places: the address and the size |
| struct that must be released | `shade::value<T>` | the address of the value, which is moved out of it |
| `T[n]` with elements that must be released | `shade::value<std::array<T, n>>` | the same |

- The first three take 16 bytes. A `shade::value` has the value and the address of the `runtime`, because it has no [block](memory.md#blocks) in which the runtime can be found. It can therefore not be a field or an element.
- A parameter that must be released is moved to the C++ object. Its destructor releases the value when the host function ends, unless the host has moved it somewhere else.
- An owned result is moved out of the C++ object, so its destructor does nothing.

### Creating and releasing

- `create_object<T>` and `create_array<T>` ask the memory manager for a block, and then call the constructor or the function for the zero value that is in the [list of structs](../compiler/code-generation/objects-and-ownership.md#in-the-bytecode).
- `create_value<T>` makes a `shade::value` in the same way, without asking for a block. For a `std::array`, each element gets its zero value, or is moved out of a `std::array` with a `shade::value` for each element.
- The destructor of an owned type finds the runtime through the header of the block, and calls the function *release an object* of the bytecode with the step function of its type. For `shade::value`, that is *release a value*.
- A C++ destructor cannot give an error. After a runtime error or `exit` in a destructor of Shade, the program has therefore ended, and the next call of the host throws it.
- These calls count for the depth and the stack, as every other call of the host.

### Classes

| Folder in `runtime` | Class | Responsibility |
|---|---|---|
| | `array`, `owned_array`, `owned_reference`, `value` | The types for the host |
| `host` | `object_creator` | `create_object`, `create_array` and `create_value` |
| | `value_release` | What the destructors of the owned types do |

## Functions of the command

The `shade` command registers `print` for each number type and for `bool`, as optional functions:

```shade
@external_host
func print(i64 value);

print(5);       // 5
```

- Each call writes the value and a new line to the standard output.
- A number is written as in a [conversion to text](../language/types/primitive-types.md#strings). `bool` gives `true` or `false`. Infinity is `inf` or `-inf`, and not a number is `nan`.
- `number_text` in `runtime` makes this text. The conversion to a `string` uses it as well in part 5.
- The command writes everything that is still waiting before it writes an error, so that the order is correct.

It also adds the folder of the source file to the folders for C libraries.

## Classes

| Folder | Class | Responsibility |
|---|---|---|
| `runtime` | `runtime` | Gets `add_function`, `add_optional_function`, `add_library_folder` and `find_function` |
| | `program_exit` | The exception for `exit` |
| | `function` | `shade::function` |
| | `function_call` | The part of a call to `shade::function` that does not depend on its types |
| | `number_text` | The text of a number |
| `runtime/host` | `host_type` | The name in Shade of a C++ type |
| | `host_declaration` | The declaration in Shade for the types of a C++ function |
| | `host_function` | Only data |
| | `host_function_maker` | Makes a `host_function` out of a C++ function |
| | `host_function_list` | All registered functions, and the comparison with the program |
| | `host_call_guard` | Catches the exceptions, and determines whether the program must end |
| `runtime/libraries` | `library_finder` | Steps 1 to 4 of finding a C function. Keeps the libraries. |
| | `c_function_finder` | Makes the target for each C function |
| | `shared_library` | One library, with a `.cpp` file for each operating system in `runtime/platform` |
| `command` | `print_functions` | The functions for `print` |

`program_checker` keeps the steps that only need the bytecode.

## Order of building

1. `shared_library`, `library_finder` and `c_function_finder`. Complete programs can then call C.
2. `host_type`, the registration, the comparison, and exceptions.
3. `find_function`, `shade::function`, and errors through several levels.
4. `print` and the folder of the source file in the command.

## Tests

| Folder | Tests |
|---|---|
| `tests/runtime` | Each class. Every difference in `load`. Exceptions of each kind, also through several levels of host and Shade, and one that the host catches. A library that does not exist, one without the function, and one in a folder. |
| `tests/programs` | Complete programs that call the [C library of the tests](../compiler/code-generation/external-functions.md#tests) and functions of the host |
| `tests/command` | The output of `print` for every type, a program that does not declare `print`, and a library next to the source file |
