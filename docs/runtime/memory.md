# Memory manager

This document describes how the runtime hands out memory for objects and dynamic arrays, takes it back, and shows what is in use. What the compiler generates for `new`, moving and releasing is in [Objects and ownership](../compiler/code-generation/objects-and-ownership.md).

## Principles

- There is no garbage collector, and references are not counted. The only exception is the text of a [string](strings.md). Each object has one [owner](../language/structs.md#objects-with-their-own-memory), so the compiler knows where it must be released.
- The memory manager only knows blocks of bytes. The compiler generates the code that releases what is inside them.
- Debug and release builds use the same `malloc` and `free`. The use of a [released object](../language/structs.md#using-a-released-object) is not checked.
- Each `runtime` object has its own memory manager. It is only used by the thread of that object.
- `malloc` is only used in one class, so that another way to get memory can replace it later.

## Blocks

Each object and each dynamic array has a block of its own. A block starts with a header, directly followed by the value. The address of the block for the rest of Shade is that of the value.

| Field of the header | Size | In use | While the block is released |
|---|---|---|---|
| origin, only in a debug build | 8 | the file and line that created the block | the same |
| runtime | 8 | the `runtime` object | the same |
| size | 8 | the size of the value in bytes | the number of steps that are left |
| previous | 8 | the previous block that is in use | the function that does a step |
| next | 8 | the next block that is in use | the next block that must be released |

- The header takes 32 bytes, and 48 bytes in a debug build, of which the first 8 are not used. The fields before the value are at the same distance from it in both builds, because the origin comes first.
- A value needs an alignment of at most 16, because that is the largest one in the [layout](../language/types/layout.md). `malloc` gives a multiple of 16 on every supported platform, and the size of the header is one too.
- A value of 0 bytes has a block too, so its address is not null and differs from every other one.
- The runtime of any owned value can be found through the header. The destructor of a value of the [host](host-interface.md#creating-values) uses this.
- The generated code does not know the header.

## Creating a block

| Situation | Result |
|---|---|
| there is memory | the address of a value of which the bytes are not defined |
| `malloc` fails, the [limit](#showing-and-limiting-memory) is reached, or the size of an array does not fit in 64 bits | null |

What null means is up to the generated code: `new` gives null, and a new array is a runtime error.

## Releasing

An object can own other objects, which own others again. If each release called the next one, a long chain would end in "calls are too deep". The blocks that must be released are therefore on a list, and a loop goes through it.

### Steps

The compiler divides the release of a type into *steps*, and generates one **step function** for each type that needs it. It receives the address of the value and the number of the step.

- The steps count down to 1. A number is therefore also how many steps are left.
- One step does one of two things: it runs the body of a destructor, or adds one owned object to the list.
- The highest step comes first. The steps are numbered so that this gives the [order of release](../language/structs.md#order-of-release).

### The loop

1. Remember the block that is at the front of the list now.
2. Add the block to the front, with its step function and its number of steps.
3. Take the block at the front. If it has steps left, lower the number by 1, and call its step function with the number that it had. That call can add another block to the front.
4. If it has no steps left, take it off the list and give its memory back.
5. Repeat 3 and 4 until the block of step 1 is at the front again.

A block that a step adds is therefore finished completely before the next step of its owner. This is the same order as with ordinary calls, but the progress is in the headers, and not on the stack.

- The memory of an object is given back after everything that it owns. A destructor can therefore still use a `ref` to the object that owns it, but the destructor of that object has already run.
- An object without steps, such as a struct with only numbers, does not go on the list. Its memory is given back at once.
- The body of a destructor can release something itself, for example with `a := null;`. That starts a loop inside the loop, which stops at the block that step 1 remembered. A chain of these can still be too deep.
- A block no longer counts as in use from the moment that its release starts.

### Who runs the loop

The loop is a function in the bytecode, and not in C++. Generated code is therefore never called by the memory manager, and a runtime error in a destructor needs nothing special to leave the loop.

## Functions for the generated code

`call_runtime` can call these, and the [functions for text](strings.md#functions-for-the-generated-code):

| Function | Parameters | Result |
|---|---|---|
| `allocate` | size | the address of a value, or null |
| `allocate_array` | length, size of an element | the same |
| `free_block` | address | |
| `get_first_released` | | the value at the front of the list, or null |
| `add_released` | address, step function, number of steps | |
| `start_watch` | address of a `watched_place`, address of the target | |
| `end_watch` | address of the `watched_place` | whether the target still exists, see [Lost targets](../compiler/code-generation/objects-and-ownership.md#lost-targets) |
| `take_step` | the value where the loop must stop | the address of a `release_step`, or null if the loop is ready |

- A `release_step` contains three fields of 8 bytes: the address of the value, the step function and the number of the step. The memory manager has one of these, which the loop reads directly after the call.
- `take_step` does steps 3 and 4 of the [loop](#the-loop), except for the call itself. It goes on until there is a step to do, or the loop is ready.
- `free_block` and `add_released` do nothing with null.
- Each function also receives the memory manager, and `allocate` and `allocate_array` the position of the call. The [backend](../compiler/code-generation/backend.md) adds these. A release build does not store the position.
- None of these functions gives a runtime error or an exception.

## Static memory

The [variables of modules](../language/variables.md#where-a-variable-is-stored) are not blocks of the memory manager. They are together in one piece of memory:

| | |
|---|---|
| Created | by `load`, filled with zeros. If there is not enough memory, that is a load error. |
| Place of a variable | `module_variable_layout` calculates it from the sizes and alignments in the bytecode. The machine code contains the address. |
| Owned by | `program_memory` in the backend |
| Given back | by the destructor of `runtime`, together with the machine code. `end` only releases what the variables own. |
| Counted | in the bytes of [`get_memory_usage`](#showing-and-limiting-memory) and for the limit, but not as a block |
| Largest size | [1 GiB](../compiler/code-generation/limits.md) for all modules together |

A declaration writes its value directly to this memory. Only if a function uses the variable and the initial value is a list or the result of a call, that value is first made in a temporary place, see [Variables of modules](../compiler/code-generation/objects-and-ownership.md#variables-of-modules).

## End of the program

`runtime.end()` does what the [host interface](host-interface.md#end-of-the-program) describes. The destructor of `runtime` calls it if the host has not done so.

| State | What happens |
|---|---|
| `finished` | It calls the *end function* of the bytecode, which releases the variables of the modules. The state becomes `closed`. |
| `created`, `loaded`, `load_failed`, `ended` | No destructor runs. The state becomes `closed`. |
| `closed` | nothing |
| `running` | a `std::logic_error`. The destructor of `runtime` cannot be reached in this state without a mistake in the host. |

- Blocks that are left keep their memory until the destructor of `runtime`, which gives all of them back without running a destructor in Shade. The [C++ functions that the host made](external-functions.md#at-the-end-of-the-program) are destroyed first. A C++ object that still owns a block can therefore be destroyed after `end`: it does nothing then. After the `runtime` object is gone, that is a mistake in the host that is not checked.
- "All blocks" are those in use, and those on the list, because `exit` or a runtime error can end the program in the middle of a release. Until then, `get_memory_usage` still counts the ones in use.
- If the end function gives a runtime error or uses `exit`, the rest of the variables is not released.
- `end` returns how the program ended: the runtime error, the code of `exit`, or otherwise 0. It does not matter when that happened: in `run`, in a call of the host, while the host released a value, or in `end` itself. If `run` returned an error, `end` returns the same one again.
- After `closed`, every call into Shade throws a `std::logic_error`.

A block that is left after the end function has no owner that can still release it. There are two causes: the host has not released a value, or objects own each other in a circle:

```shade
owned ref node a := new node();
a.next := new node();
ref node last := a.next;
last.next <- a;             // both nodes now own each other, and nothing else owns them
```

`end` first remembers the origins of these blocks, so the host can still ask for them afterwards. They are not an error. The command writes them to the standard error stream after a debug build, as `main.shade:12: 2 blocks were not released.` or `main.shade:12: 1 block was not released.` After `exit` or a runtime error it writes nothing, because then no variable has been released.

## Showing and limiting memory

| Method of `runtime` | Result |
|---|---|
| `get_memory_usage()` | the bytes and the number of blocks in use, and the highest number of bytes so far |
| `get_memory_origins()` | for each file and line with blocks in use: their number and bytes, the largest first. After `end`, the blocks that were left. Empty in a release build, and after `end` if `exit` or a runtime error ended the program, because nothing was released then. |
| `set_memory_limit(bytes)` | From now on, a request that would need more fails, as if there is no memory left. |

- The bytes are those of the values and of the variables of modules. The headers and the machine code are not counted.
- The limit can be set before `load`. Variables of modules that do not fit then give the load error "No memory left".
- The tests use the limit to make a request fail.
- A lower limit than what is in use releases nothing.

## Classes

These are in `runtime/memory`, each with its own files:

| Class | Responsibility |
|---|---|
| `block_header` | Only data, and the way from a value to its header and back |
| `block_list` | The blocks in use |
| `release_list` | The blocks that must still be released, and `take_step` |
| `watch_list` | The targets of assignments that are busy, see [Lost targets](../compiler/code-generation/objects-and-ownership.md#lost-targets) |
| `memory_usage`, `memory_origin` | Only data, for the host |
| `memory_manager` | Hands out blocks and gives them back, counts, keeps the limit, and uses the classes above |
| `memory_functions` | The [functions for the generated code](#functions-for-the-generated-code). They only call `memory_manager`. `text_functions` adds those for text to the same table. |

The backend may not depend on the runtime. `machine_code_generator` therefore receives a table with the address of each runtime function, as it receives the targets of the external functions.

## Tests

| Folder | Tests |
|---|---|
| `tests/runtime/memory` | Each class: the header, blocks of 0 bytes, the order of steps, a loop inside a loop, all blocks given back in the middle of a release, the limit, and a size that does not fit |
| `tests/programs` | See [Objects and ownership](../compiler/code-generation/objects-and-ownership.md#tests). After each program that ended normally, no block may be left. |
