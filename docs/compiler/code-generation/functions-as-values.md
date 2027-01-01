# Functions as values

This document describes part 6 of the [order of building](translation.md#order-of-building): function values and lambdas. The rules of the language are in [Functions as values](../../language/functions.md#functions-as-values), how a value is stored is in [Function values](../function-values.md), and what the parser makes of a lambda is in [Lambdas](../parser/lambdas.md). The types of the host are in [Types of part 6](../../runtime/external-functions.md#types-of-part-6).

## Principles

- A call through a value costs one check for null and one jump to an address. The caller does not know, and does not have to test, what kind of function it calls.
- An ordinary function does not change because it is used as a value. Its address is the call address, without another function in between.
- A lambda without an owner requests no memory. Its struct is on the stack.
- Everything that Shade must do is in the bytecode. Later steps only see structs, addresses and calls, so the optimizer can handle a lambda as every other function.

## How a value is stored

A function value is two registers of the type `address`: the call address and the object address. In memory, they are at offset 0 and 8.

- `type_translator` gives them a kind of their own, because the second register of a `ref` is a size, and not an address.
- `ref func` and `owned ref func` are stored in the same way. Borrowing copies both registers.
- A value is null if its call address is 0. `null` and the zero value have two zeros.

| Expression | Bytecode |
|---|---|
| the name of a function | `function_address`, and 0 as the object address |
| the name of an external function | the same, for the [function around it](#external-functions) |
| a lambda | `function_address` of its method, and the [address of its struct](#creating-a-lambda) |
| `f :== g` | both addresses are the same |
| `f :== null`, and `f` as a `bool` | a comparison of the call address with 0 |

## Calls

`f(a, b)`, in which `f` is a value:

1. Emit `f`, which gives both addresses.
2. `check_null` with the call address.
3. Emit the arguments from left to right, as for [every call](translation.md#calls).
4. `call_address` with the arguments, and the object address as the last one.

The check and the call have the position of the call. The value can be the result of any expression, such as `items[i](5)` or `make()(5)`.

A lambda that is called immediately, as in `(i32 x) -> i32 { return x * 2; }(5)`, is known during compilation. It becomes an ordinary `call`, without a check.

### The object parameter

The method of a lambda gets the address of its struct in a last parameter, the *object parameter*. The call of a function value always passes it, because it does not know whether the function has one. Other uses of `call_address`, such as for a step function, know their function and do not pass it.

A function without an object parameter ignores it. That is possible because of the rules of C on every platform: the last argument does not change the place of the arguments before it, and the caller cleans up the stack. The value is then in a register or on the stack where the function never looks.

- The object parameter is a separate part of a [signature](bytecode.md#functions), and not one of the ordinary parameters. A function with more than 31 parameters gets the rest [in memory](machine-layer.md#functions-and-calls). The object is never one of those, so its place is right for both kinds of functions.
- A `call` of a function with an object parameter must pass it, and one without must not. The verifier checks this. For `call_address`, the signature of the call decides, because nobody knows which function it is.

The other possibilities were not chosen: a second function around each ordinary one costs an extra call each time, and a test for an object at each call makes every call larger.

## Lambdas

### Creating a lambda

The struct of a lambda is written as an [initializer list](structs-and-references.md#new-values): the arguments of the `lambda` node are the assignments to its fields. A reference is stored as an address with its size, and a copy as the first value of a new variable, which [shares its texts](strings.md#strings-inside-other-types).

Where the struct is depends on the type of the node:

| Type | Where the struct is | How long |
|---|---|---|
| `ref func`, in a function or in a block of a module-level statement | in a stack slot | until the end of the block |
| `ref func`, in another module-level statement | in the memory of the module variables, as every [new value there](objects-and-ownership.md#variables-of-modules) | until the end of the program |
| `ref func`, passed directly in the condition or update of a loop | in a stack slot | until the condition or update is ready |
| `owned ref func` | in a block of the [memory manager](../../runtime/memory.md) | as long as its owner has it |

- `scope_tracker` already knows these places. A lambda in a part of an expression that may not run gets a flag, as every [temporary value](objects-and-ownership.md#temporary-values).
- In the body of a loop, each pass uses the same slot. The lambda of the pass before has been released by then.
- If a condition or update makes something that remains refer to a lambda, it is the same compile error as for a [new struct value](../../language/statements.md#for).

For an `owned ref func`, the steps are those of [`new` with a list](objects-and-ownership.md#creating-objects):

1. Write the captured variables to a temporary place.
2. If the lambda replaces another one, release that one.
3. `allocate` with the size of the struct, and `check no_memory_left` at the position of the lambda.
4. Write the [release address](#releasing), and copy the temporary place to the block.

If a runtime error ends the program in step 3, nothing is released, as for every runtime error.

The release address is only written for a lambda with an owner. Nothing reads it otherwise.

### The body

The method is emitted as every other function, with these differences:

| In the body | Bytecode |
|---|---|
| a captured variable, which is a `variable_reference` to a field | the object address plus the offset of the field. If the field is a reference, that is followed as for every `ref` field. |
| `this` | a `load` of the field `this`. The object address itself cannot be used in the source. |
| a constant of the code around the lambda | its value. If a reference to it is needed, that refers to a copy of the value in the lambda, so such a reference cannot be returned. |

The object address is stored in the slot that a method uses for `this`, so fields need no code of their own.

A copy that the lambda changes stays changed, because the field itself changes.

### Moving a captured variable

| What is moved | What is left behind |
|---|---|
| a field of the lambda, which is a copy | its [zero value](objects-and-ownership.md#moving), as for every field |
| a variable that the lambda refers to | the zero value of that variable |
| in the function around it: a local variable that a lambda has captured by reference, and that is not a reference itself | also its zero value, because the lambda can [still read it](../../language/types/references.md#moving) |

A variable of the last row always has a value, so it needs no [flag](objects-and-ownership.md#flags), and is always released. `variable_flags` finds these variables, because it already goes through all statements of a function before code is emitted.

The last row also holds for `return` with such a variable, which is a [move](../../language/statements.md#return) too. The lambda can still be called after it: the destructor of another local variable runs when the function ends, and can call it.

```shade
func make() -> file {
    file f = file(1);
    guard g = { action := () { f = file(2); } };   // the destructor of guard calls action
    return f;       // f gets its zero value, then g is released, and then the file(2) in f
}
```

If the type has no zero value, such a move is a [compile error](../../language/types/references.md#moving), also for `return`.

## Releasing

### A lambda without an owner

Its struct is known at the end of the block, so its captured strings are released as the fields of every other struct. If it has none, no code is needed.

### A lambda with an owner

An `owned ref func` does not tell which lambda it has. The release address at the start of the struct does: it is the address of the [step function](objects-and-ownership.md#step-functions) of that struct, so that the [loop of the memory manager](../../runtime/memory.md#the-loop) can call it as every other one.

A lambda always has 0 steps or 1 step. A captured copy never owns an object, because a type with an owner or a destructor cannot be copied. It can only contain strings, and these do not have to be released one by one: their release adds nothing to the list. The step function of a lambda therefore releases all of them in one step. If there are none, the release address is null.

`release_function_emitter` makes one new function that is the same for every type, only if it is used:

| Function | Parameters | What it does |
|---|---|---|
| release a function value | object address | Nothing if it is null. Otherwise, it loads the release address. If that is null, it calls `free_block`, and otherwise *release an object* with that address and 1 step. |

In the step function of a type that contains an `owned ref func`, the owner first gets null, as for every owner. The object is then added with `add_released`, with 1 step or with 0 if the release address is null.

This changes `release_rules`:

| Type | Steps |
|---|---|
| `ref func` | 0 |
| `owned ref func` | 1: it adds the object to the list |

A lambda cannot own another object, so lambdas never form a long chain. An object of the [host](../../runtime/external-functions.md#creating-a-function) can also be behind an `owned ref func`, and its release can run any code. The compiler therefore treats a release of an `owned ref func` as one that runs a destructor, and as one that can release the object with the target. The rules for [replacing a value](objects-and-ownership.md#replacing-a-value) and for [lost targets](objects-and-ownership.md#lost-targets) then follow without an addition.

## External functions

The address of a C function or a function of the host cannot be a call address: it has other rules for its parameters, and no [word in front of it](external-functions.md#word-in-front-of-a-function). If the name of an external function is used as a value, the compiler makes one function around it:

```text
func <value of abs>(i32 value) -> i32 { return abs(value); }
```

- It is a [generated definition](../generated-definitions.md) with a body of nodes. `expression_parser` asks for it when it makes the node of the function value. `function_definition::value_function` keeps it, so that there is one for each external function. Two values of the same function are therefore the same for `:==`.
- Everything that belongs to the call, such as the conversion of a result from C, the check of an enum and the release of a string, happens in the ordinary way. A parameter that must be released is moved to a function of the host. C does not release anything, so for a C function, it is released after the call.
- An ordinary call of the external function does not use it.
- A C function with a `T[n]` parameter cannot be used as a value: it would get the address of a copy, and what C writes there would be lost. A `T[]` parameter is the same for C, and has no copy.

### Position of an error

An error in this function, such as an exception of the host or a C function that does not exist, must have the position of the call `f(5)`. That is a [rule of the host interface](../../runtime/host-interface.md#errors-and-exit). The function around it does not know that position, but the backend already has a table that gives the [position for each return address](backend.md#position-of-a-call).

A function in the bytecode therefore has a property `reports_at_caller`. Its checks and external calls then give the return address of the function to `leave`, and not a position of their own. This costs nothing while there is no error. The functions for [values of the host](#values-that-the-host-makes) have it too, and so do the [checks for tests](../../runtime/testing.md#position-of-a-check).

A release in the function around a C function is a call of another function in Shade. If there is no room on the stack for that one, the error has the line of the declaration of the C function. A parameter that has been moved to the host is released as well, as an empty value, so the same can happen there.

If the host itself called the value, there is no place in the source, and the error has line 0.

## Values that the host makes

The host can make a function value out of a C++ lambda with [`create_function`](../../runtime/external-functions.md#creating-a-function). Its call address must be generated code, and all code is [generated before the program runs](../code-generation.md). The compiler therefore makes a function for each function type that the host can use:

```text
function "<host func(i32) -> i32>" (i32, object) -> i32, reports at the caller
    call_external "call a value of the host" (object address, i32)
```

- These are all function types in the declarations of external functions, of functions for the host, and of the fields and constructors in the [list of structs](structs-and-references.md#types-in-the-bytecode), at any depth. The host has no way to give Shade a value with another type.
- A program without such types gets none of this.
- In a release build, only the functions for types that the program can still [exchange with the host](../optimizer.md#types-that-are-exchanged) stay.
- One more function releases such a value: *release a value of the host*, with the parameters of a step function. It only calls the runtime, which runs the destructor in C++.

`call_external` is used, because it already does everything that is needed: it passes the arguments through memory, and ends the program if the C++ function has failed. An `external_function` gets two new kinds for it, for which the runtime supplies the target itself.

## In the bytecode

| Added to | What |
|---|---|
| `function_signature` | `has_object`: whether there is an object parameter. The text shows it as `object`. |
| `bytecode_function` | `reports_at_caller` |
| `bytecode_program` | for each function type for the host: its text, such as `func(i32) -> i32`, and the number of its function. The number of *release a value of the host*. |
| `external_function_kind` | `host_value_call` and `host_value_release` |

No new instruction is needed. `call_address` and `function_address` exist.

A lambda and a function around an external one are not in the list of functions for the host. The functions *release an object* and *release a function value* are always there if the list has a function type, because the host can then own a value of it.

## In the backend

| Part | Change |
|---|---|
| `parameter_passing` | At most 31 parameters are passed directly, so that there is always room for the object. The object comes after them. |
| `function_operations` | A new operation `return_address`, which gives the address to which the current function returns |
| `failure_exits` | With `reports_at_caller`, the detail for `leave` is the return address. The reason tells which of the two it is. |
| `entry_lowering` | Also passes the object, so the memory for the arguments of a call from C++ ends with its address. `machine_program` allows that last argument for every function, because the host does not know either whether a function value has an object. One that does not need it never reads it. |

`return_address` needs a function that keeps the frame pointer, which `asmjit` can do for each function separately. The return address is then directly behind the stored frame pointer, on ARM64 and on x64. It is the least certain part, so it is built first.

## Limits

| Limit | Old value | New value |
|---|---|---|
| Parameters that are passed directly | 32 | 31, and the object |

The number of parameters of a function stays without a limit. A C function can still have 32 values, because it never gets an object. All these numbers are in `shared/limits.hpp`.

## Example

```shade
func adder(i32 n) -> owned ref func(i32) -> i32 {
    return [n](i32 x) -> i32 { return x + n; };
}

func test() -> i32 {
    owned ref func(i32) -> i32 f <- adder(5);
    return f(1);
}
```

The struct of the lambda has the release address at offset 0 and `n` at offset 8, and takes 16 bytes.

```text
the lambda (i32, object):
    store x, and the object address in the slot for `this`
    load x, load n at the object address + 8
    return their sum

adder (i32):
    write n at offset 8 of a temporary place
    allocate(16), check no_memory_left
    store null at offset 0, because there is nothing to release
    copy n to the block
    return the address of the lambda, the address of the block

test ():
    call adder, store both addresses in the slot of f
    load both addresses, check_null of the first one
    call_address(that address, 1, object: the second one)
    release a function value(the second address in the slot of f)
    return the result
```

## Classes

| Folder | Class | Responsibility |
|---|---|---|
| `compiler/frontend/emit` | `emitted_function` | Only data: a call address and an object address |
| | `host_value_emitter` | The functions for the function types of the host, and the list of them |
| `compiler/frontend/emit/expressions` | `function_value_emitter` | An expression with a function type: a name, a variable, a call, a `? :` or null |
| | `lambda_emitter` | Creates a lambda: its struct, its place and its release address |
| | `reference_comparison_emitter` | Also `:==` and `!==` for function values |
| `compiler/frontend/emit/conversions` | `reference_conversion_emitter` | Also a function value as a `bool` |
| `compiler/frontend/emit/calls` | `function_value_call_emitter` | The call of a value |
| `compiler/frontend/emit/lifetimes` | `release_function_emitter` | Also *release a function value* |
| | `step_function_emitter` | Also the step function of a lambda |
| `compiler/frontend/emit/places` | `this_emitter` | Also `this` in a lambda |
| `compiler/frontend/parser/parsing` | `function_value_builder` | The function around an external one |
| `shared/bytecode` | `function_type_description` | Only data: a function type for the host |
| | `function_builder` | Also keeps each signature for `call_address` once |
| | `host_function_verifier` | Also knows the names of function types |

The existing classes for assignments, moves, arguments, fields and elements treat a function value as a new kind of storage, and otherwise stay as they are.

## Order of building

1. The object parameter, `return_address` and `reports_at_caller` in the bytecode and the backend, for both processors.
2. Names of functions as values: calls, comparisons, null, and values in variables, parameters, results, fields and arrays.
3. Lambdas without an owner: captured variables, `this`, lambdas in lambdas, their release, and the compile error in a loop.
4. `owned ref func`: creating, releasing, moving, replacing, values inside structs and arrays, and the compile error for returning a lambda without an owner.
5. External functions as values, with the position of an error, and the compile error for a `T[n]` parameter.
6. `shade::function` and `shade::owned_function` in the [host](../../runtime/external-functions.md#types-of-part-6).
7. `create_function`.
8. A separate review of the complete part, and fixes.

## Tests

| Folder | Tests |
|---|---|
| `tests/backend/machine` | `return_address`, also in a function with large stack slots. A call with an object to a function without one: with 0 to 31 parameters of integers and floating-point numbers, and with more. |
| `tests/backend` | An object parameter with parameters in registers, on the stack and in memory. An error with `reports_at_caller`, called from two places in one function. |
| `tests/bytecode` | The verification of the new parts |
| `tests/emit` | One file for each class, with the text of the bytecode |
| `tests/programs` | `function_value` and `lambda` programs, in debug and release |
| `tests/parser`, `tests/analysis` | The function around an external one: made once, also if it is used in an instance. Each new compile error. |

The programs always include:

- every type as a captured variable, as a copy and by reference, and a copy that the lambda changes
- lambdas in lambdas, with a variable and `this` from more than one level away
- a lambda in a branch of `? :`, on the right of `&&`, in a loop with `break` and `continue`, and in a module-level statement
- an array with 1,000,000 lambdas that own strings
- a lambda that is replaced, moved, returned, and stored in a struct and an array, with strings that must be released
- the same function as a value in two places, for `:==`
- the line of each error: null, no memory left, an exception of the host, and a C function that does not exist

After each program that ended normally, no block may be left.
