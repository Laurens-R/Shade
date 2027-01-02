# Objects and ownership

This document describes part 4 of the [order of building](translation.md#order-of-building): objects with their own memory, destructors, moving and dynamic arrays. Where the memory comes from is in [Memory manager](../../runtime/memory.md).

## What belongs to this part

| Built now | Built later |
|---|---|
| `new`, `owned ref` and `:=` with a new object | |
| destructors, and structs that contain something that must be released | |
| `<-` for every type of this part and before | moving a `string` (part 5) or function value (part 6) |
| `T[]` and `owned T[]`: new arrays, lists, elements, copies, `lengthof`, `foreach` | arrays of strings (part 5) and of function values (part 6) |
| a `T[]` for C, and the [types of the host](../../runtime/external-functions.md#types-of-part-4) for all of this | |

## How a value is stored

This adds to the [kinds of part 3](structs-and-references.md#how-a-value-is-stored):

| Type | Registers |
|---|---|
| `owned ref` | the address and the size, as a `ref` |
| `T[]`, `owned T[]` | the address of the first element, and the number of elements as an `i64` |

- Ownership is not stored. The compiler knows it from the type.
- Only the address tells whether an array is null. An array of size 0 has a block, so its address is not null.
- Borrowing, as in `ref node b := a;` for an `owned ref`, copies both registers.

## Places

| Expression | Place |
|---|---|
| `a[i]` with a `T[]` | the address and length of `a`, `check_null`, the index, `check_bounds` with the length, and `element_address` |
| `lengthof(a)` with a `T[]` | `check_null`, and the length |
| a `T[n]` that is used as a `T[]` | the place of the array, and a `constant` with `n` |

`foreach` calculates the expression after `in` once. If that is a variable, field or element, its address and length are read again before each pass, because the body can [replace the array](../../language/statements.md#foreach). An array that is null by then is a runtime error. A new array that it goes through is released after the loop.

## What must be released

`release_rules` answers for each type whether it needs a release, and how many [steps](../../runtime/memory.md#steps) that takes:

| Type | Steps |
|---|---|
| numbers, `bool`, enums, `ptr`, `ref`, `T[]` | 0 |
| `owned ref T`, `owned T[]` | 1: it adds the object or array to the list |
| `string` | 1: it [releases the text](strings.md#strings-inside-other-types) |
| `ref func` | 0 |
| `owned ref func` | 1: it adds the [object](functions-as-values.md#releasing) to the list |
| `T[n]` | `n` times the steps of `T` |
| struct | the steps of all its fields, and 1 more if it has a destructor |

The steps of a type are numbered from 1, in the order of the fields and elements. The destructor has the highest number. They run from the highest to the lowest, which gives the specified order: first the destructor, and then the fields, the last one first. The elements of an array are released in the same way, the last one first.

```shade
struct pair {
    owned ref node first;       // step 1
    i32 count;                  // no step
    owned ref node second;      // step 2

    destructor() { }            // step 3
}
```

The struct `pair` has 3 steps, and a `pair[10]` has 30. Step 5 of that array is step 2 of element 1.

### Step functions

`step_function_emitter` makes a function with the parameters `address` and `i64` for each type with more than 0 steps that is released somewhere:

- For a struct, it compares the number with the first step of each field, and continues in the block of the right one. A field that is a struct or array itself calls the step function of its type, with the number that is left.
- For the elements of an array, the element is the quotient of the number minus 1 and the steps of an element. The remainder plus 1 is the step within it. The same function is used for `T[n]` and `T[]`, because the number of steps already contains the length.
- For an owned object or array, it first stores null in the owner, so that a destructor that can still reach that field never releases the same object again. An object that is stored there afterwards is left over. Then it calls `add_released` with the step function and the number of steps of what is owned. If that has no steps, it calls `free_block`. For a `T[]`, the number of steps is the length times the steps of an element.

The call of a destructor in a step function has the line of the `}` of that destructor. The other calls in the generated functions have no line. This only matters for the error that there is no room left for another call.

A struct with too many owned fields would get a step function that is larger than the [limit](limits.md). That is a compile error at the name of the struct: ``The struct `whole` has too many fields that must be released.``

### Release functions

The program gets two functions that are the same for each type. `release_function_emitter` makes them, and only if they are used:

| Function | Parameters | What it does |
|---|---|---|
| release an object | address, step function, number of steps | The [loop](../../runtime/memory.md#the-loop). Null is allowed. |
| release a value | address, step function, number of steps | Calls the step function for each step itself, because the value has no block. After each step, it does the loop for what that step added. |

## Creating objects

`new node(5)` and `new { x = 1 }` do this:

1. Calculate the arguments, or the values of the list. The values of a list go to a temporary place.
2. If the object replaces another one, [release that one](#replacing-a-value).
3. `allocate` with the size of the type.
4. If the result is not null, call the constructor with that address, or copy the list to it. In the constructor, `this` is therefore already the final place. That is not the case for a constructor in a list.

If there is no memory left, the constructor does not run. The arguments have been calculated then. Those that must be released are released at the end of the statement, as [temporary values](#temporary-values).

## New arrays

| Value | Bytecode |
|---|---|
| `i32[n]` | the size, `check negative_size`, `allocate_array`, `check no_memory_left`, and the zero value of each element |
| `i32[n][m]` | first all sizes with their checks, and then the outer array. Each row is a new array, made in the loop over the elements. |
| `{ a, b }` for a `T[]` | each element in the order of the source, to a temporary place. Then `allocate_array` with a `constant`, `check no_memory_left`, and `copy_memory`. |

- A size with an unsigned type cannot be negative, so `negative_size` is not checked for it. If it is too large, there is no memory left.
- If all bytes of the zero value are 0, one `clear_memory` writes all elements.
- If a size is a constant 0, as in `node[0]`, there is no code for the zero value of the elements. Such an element can have a default value that makes the same array again, see [Fields](../../language/structs.md#fields), so that code would never end.
- `no_memory_left` is a new error for the instruction `check`, with the text "There is no memory left."

## Copying arrays

`=` with a `T[]` on either side does `check_null` for each `T[]`, then `check different_number_of_elements`, and then `copy_memory`. If both are a `T[n]`, nothing changes. A list is written to a temporary place first, and then copied.

Elements that need a release can only come from a new array or a list, unless they only contain [strings](strings.md#strings-inside-other-types). If their release runs no destructor, the old elements of the target are released first, and the new ones are then moved to it. Of the source, only the block of memory is released.

If their release runs a destructor, the old and new elements are first swapped one by one, through a temporary place for one element. The old elements are then released where the new ones were: with the block of the new array, or in the temporary place of the list. The order is therefore the same as when a [struct is replaced](#replacing-a-value). This also holds for a `T[n]` that gets its value from a `T[]`, in an assignment and in the declaration of a variable of a module.

## Moving

`a <- b;` consists of three parts, in this order: read the value of `b`, leave something behind in `b`, and store the value in `a`, as described in [Replacing a value](#replacing-a-value).

| `b` | What is left behind |
|---|---|
| local variable or parameter that needs no release | nothing |
| local variable or parameter that needs a release | its *flag* becomes `false`, see below |
| field, element, variable of a module, or captured variable | the zero value of its type |
| new value, such as the result of a call | nothing |

- If the type needs a constructor for its zero value, that constructor runs. The value of `b` is first moved to a temporary place then.
- The zero value of a struct with a destructor is a normal value, so its destructor also runs when it is released.
- A variable of a module that is moved in a module-level statement gets its zero value too, because functions can still use it. If its type has no zero value, no function uses it, and it gets a flag instead. That flag is a variable of a module too, because the end function reads it.

### Moving directly

Nobody can see in which order the three parts happen if no other code runs in between. A struct or `T[n]` is then copied directly from `b` to `a`, without a temporary place:

```text
    if the address of a is not that of b:
        copy_memory a, b
        write the zero value to b
```

This is done if all of these are true:

- `b` is a variable, field or element, and not a new value. For `a <- c ? b : d;`, each side is looked at separately.
- The type needs no release.
- Nothing is left behind in `b`, or its zero value needs no constructor. A default value of a field is always a [constant expression](../../language/structs.md#fields), so it cannot use `a`.

Every other move of a struct still uses a temporary place.

- If nothing is left behind, because `b` is a local variable or parameter, there is no comparison: it is a single `copy_memory`, which allows that both are the same.
- The comparison is needed for `a[i] <- a[j];` with the same index. The value must stay then, and not become the zero value.
- Two places with the same type are either the same or have no byte in common. Only a `ptr` with a [calculated address](../../language/types/references.md#raw-addresses) can break this. What is in `a` and `b` after such a move is not defined.
- The addresses of `a` and `b` are calculated in the same order as before, with the same checks. An error in one of them still comes before anything changes.
- A declaration of a [variable of a module](#variables-of-modules) that a function uses follows the same rule.
- A type that contains a `T[n]` is also moved directly if it needs a release that runs no destructor, and what is left behind has only bytes of 0. The old value of `a` is then released before the copy. The exception is an old value that can own the object that contains `b`, see [Replacing a value](#replacing-a-value).

### Flags

Whether a variable has been moved can depend on the path. A variable that needs a release, and is moved somewhere in the function, therefore gets a slot with a `bool`:

- It becomes `true` when the variable gets a value, and `false` when it is moved.
- The variable is only released if it is `true`.
- An assignment only releases the old value if it is `true`.
- For an `owned ref` and `owned T[]`, no flag is needed: null is stored instead.
- If a lambda has captured the variable by reference, no flag is needed: a move leaves its zero value behind, also with `return`. See [Moving a captured variable](functions-as-values.md#moving-a-captured-variable).

`return` with a local variable or a parameter is a move as well, with the same rules. The optimizer can remove its flag.

Which variables are moved or captured is found by going through the AST of the function. `variable_flags` only does that when it is asked for the first time, because many functions have no variable for which it matters.

## Replacing a value

`a := new node(5);`, `a := null;` and `a <- b;` release what `a` had. The old object is destroyed before the new one is made, as the [language](../../language/structs.md#objects-with-their-own-memory) prescribes. What the new one needs is calculated before that, because it can still use the old one, as in `a := new node(a.value);`.

| Statement | Order |
|---|---|
| `a := new node(x);` | calculate the arguments, release the old object, make the new object, store its address |
| `a := i32[n];` | calculate and check the sizes, release the old array, make the new array, store it |
| `a := { x, y };` for an `owned T[]` | write the elements to a temporary place, release the old array, make the new array, copy the elements to it |
| `a <- make();` `a <- b;` | calculate the value, release the old object, store the new address. The object exists already. |
| `a := null;` | release the old object |
| `s = t;` for a type that contains strings, if `t` is a variable, field or element | [share the texts](strings.md#strings-inside-other-types) of `t`, release the old value, copy the bytes |
| `s <- t;` for a type that is [moved directly](#moving-directly) | if `s` is not `t`: release the old value if the type needs it, copy the bytes, write the zero value to `t` |
| `s <- t;` for every other type that contains a `T[n]`, if `t` is a variable, field or element | for each element, the last one first: move the new value to a temporary place for one element, and replace the old one as in the next row |
| `s = file(x);` `s <- t;` for every other struct or `T[n]` | make the new value in a temporary place, copy the old value to another one, copy the new value to `s`, release the old value |

- Before an old object is released, null is stored in `a`. A destructor or constructor that uses `a` through another path, for example because it is a variable of a module, therefore sees null, and can never release the same object twice.
- That other code can also store a new object in `a` before the new address is stored. What `a` has by then is released after the new address has been stored. Only a field, an element and a variable of a module can be reached in another way, so a local variable needs no code for this. A lambda that has captured an `owned ref` or `owned T[]` [refers to what it owns](../../language/functions.md#capturing-a-reference), and cannot store anything in the variable.
- The release of the old value has the line of the assignment operator.
- The old object can also own, directly or indirectly, the object that contains the target, or its destructor can release that object: `h.k := new k();` with a destructor that does `h := null;`. The target is then gone, which is the runtime error `target_released`, at the assignment operator. See [Lost targets](#lost-targets).
- A `T[n]` that is moved from another place never needs room for the complete array on the stack, whatever its size. If it is moved, an element of `t` is no longer in `t` when the old element of `s` is released, so no destructor can release it a second time.
- If `t` is reached through a reference or a `T[]`, and the release of the old value runs a destructor, that destructor could release the object that contains `t`. The complete value of `t` is then moved to a temporary place first, as for the result of a call. The same holds without a destructor if the old value of `s` can own that object, as in `a <- a[1].next.list;`. It also holds if `s` itself is reached through a reference or a `T[]`: a destructor could release the object that contains `s`, so all new elements must be stored before the first old one is released.

### Lost targets

If the target of `:=` or `<-` is an owner that is reached through a reference or a `T[]`, a destructor or constructor that runs during the assignment can release the object that contains it. The new address must then not be stored, because that memory is not in use anymore, or belongs to another object. The assignment therefore watches the address of the target:

1. Before the old object is released, `start_watch` adds a `watched_place` to a list in the memory manager. This is a stack slot of 24 bytes in the function, with the address of the target, the next one in the list, and whether it has been released. No memory is requested.
2. When the memory manager gives a block back, it marks each watched place of which the address is in that block. If the list is empty, this is one comparison.
3. Directly before the new address is stored, `end_watch` removes the place from the list, and returns whether it still exists. `check target_released` uses that.

- This is done if a destructor or constructor can run in between, or if the type of the old object can own the object or array that contains the target, directly or through other types. The second one is for objects that own each other in a circle: if `a.next` owns `b` and `b.next` owns `a`, then `a.next := new node();` releases `a` as well. For every other type, no watch is needed. It is also not needed for `:= null`, because nothing is stored after the release then. A variable cannot be lost either.
- It does not detect other uses of a released object. That is [not checked](../../language/structs.md#using-a-released-object).
- An assignment to a struct or `T[n]` does not need this, because its new value is stored before the old one is released.
- After `exit` or a runtime error, the slots of the functions that were left do not exist anymore. The runtime therefore restores the list that existed before its call into Shade.

### Large temporary places

A temporary place for replacing a value is on the stack if it takes at most 4 KiB, and otherwise in a block of the [memory manager](../../runtime/memory.md). A large value can therefore be replaced without room for it on the stack. The [limit](limits.md) is in `limits.hpp`.

This holds for each temporary place in the table above, and for the values of a list for `new` or a new array:

| Example | What is in the block |
|---|---|
| `a = make();` `a <- make();` | the result: the function gets the address of the block and writes directly to it |
| `a = { ... };` `a := { ... };` `new { ... }` | the values of the list. The same holds for the captured variables of a [lambda](functions-as-values.md#creating-a-lambda) with an owner. |
| `a <- r.list;` if a destructor runs | the complete value of `r.list` |
| `s <- t;` for a large struct with its own destructor, which cannot be divided into elements | the new value, and the old value in a second block |

- All blocks for an assignment are requested before its new value is calculated, and before anything is released or moved. If there is no memory left, that is the runtime error [no memory left](../../language/variables.md#errors) at the assignment operator, and nothing has changed. The exception is a list in a branch of `? :` for an owned type, as in `a := c() ? { ... } : b;`: its block is requested when that branch runs, so `c()` has run by then.
- For a `new` with a list, that is also a runtime error, and not null: it is not the object that has no memory. In a declaration of a local variable or in an argument, it is at the `new` or the list, because there is no operator that replaces something.
- The block is given back directly after the value has been stored and the old one has been released. It is only memory: the values in it have been moved, so nothing else is released with it. After `exit` or a runtime error, the block is left as every other one.
- A declaration of a variable of a module follows the same rule. A local variable does not need a temporary place for its first value.
- Other temporary places stay on the stack: an argument that is passed by value, because a parameter is a local variable of the function, and a [temporary value](#temporary-values) in an expression, such as `make().x`.
- The last row is different, because the [language](../../language/structs.md#copying-and-moving) says that a new struct value is first made in another place. Its constructor can still use the old value. A destructor that uses `s` through another path sees the new value, and `this` refers to the temporary place of the old one. If the release runs no destructor, nobody can see the difference: the old value is then released in `s` itself, before the new one is copied to it.

## Lifetimes

`scope_tracker` keeps a list for each open block, with what must be released there. `release_emitter` emits the code for it:

| Where | What is released |
|---|---|
| end of a block | its variables, in the reverse order of their declaration |
| `break`, `continue` | those of all blocks that it leaves, the innermost block first |
| `return` | those of all open blocks, and then the parameters. The result is calculated before that. |
| `exit`, a runtime error | nothing |
| end of a statement | its temporary values, in the reverse order in which they were made |

- The parameters are released in reverse order, as variables are.
- A release can cause a runtime error in a destructor, so it has a position. That is the line of the declaration of the variable. For a parameter, it is the `}` of the function.
- A function releases its own parameters, also if the argument was moved to it. For a function of the host, the types of C++ do that.
- A variable in the body of a loop is released at the end of each pass.
- A new struct value that a `ref` variable refers to belongs to the block, and not to the statement.

### Temporary values

| Value | Released |
|---|---|
| `look(new node(5))`, `sum({ 1, 2 })` with a parameter that owns nothing | at the end of the statement |
| `make().value`, if the result is owned or must be released | the same |
| a call of which the result is not used | the same |
| in the condition of `if`, `while` and `for` | directly after the condition has been calculated |

A part of an expression may not run, such as the right side of `&&` or a branch of `? :`. A temporary value in such a part has a flag, or null for an owned one, which is set at the start of the statement.

The condition of an `else if` may not run either. Its temporary values are released directly after it, so they need no flag. A new value to which something that is stored refers, and a lambda, belong to the block around the `if`. These do need one, which is set before the first condition.

The release of a temporary value has the line of the expression that made it. For a call, that is the line of its name.

If `new` finds no memory, its arguments or the values of its list are temporary values as well. They share one flag, because they are released together.

## Variables of modules

- They are released by the **end function**, which is new in the bytecode next to the start function. It releases them in the reverse order of their declarations, which is the order in which they got their value.
- The end function is only called after the start function has ended normally. Every variable therefore has a value, or the zero value that a move left behind.
- A function can give an `owned ref` a value before its declaration has run. The declaration therefore releases the old value, if a function uses the variable.
- A declaration never makes a second copy of the variable on the stack, because a variable of a module can be much larger than the stack:
  - If no function uses the variable, the value is written directly to its static memory.
  - If a function uses it and it has no initial value, each element of a fixed array, at any depth, gets its zero value on its own. That goes through a temporary place for one element, and then the old value of the element is released. This is the order of [replacing a value](#replacing-a-value). The elements are handled from the last to the first, and the fields of a struct in the reverse order of their declaration, as in every other [release](../../language/structs.md#order-of-release). The order in which the new values are made cannot be seen here: a default value is constant, and a type that needs a constructor has no old value.
  - If a function uses it and it has an initial value, the declaration replaces the old value as an [assignment](#replacing-a-value) does. The initial value of a call or list is then first made in a temporary place, because it can still use the old one. A large one is [not on the stack](#large-temporary-places).
- A struct with a destructor cannot be used by a function before its declaration, as if it needs a constructor: see [Variables of modules](structs-and-references.md#variables-of-modules) in part 3. Otherwise a destructor would run for a value that was never made.
- The end function stores null in an owner before it releases what it owned. A struct without a destructor gets its zero value. For a struct with a destructor, or with a zero value that needs a constructor, that a function uses, the state that says whether it has a value becomes `false`, so that every later use gives `variable_without_value`. That happens before the destructor runs. It could otherwise give the variable a new value, which would have to be released as well. No constructor runs either, because nothing would release the objects that it makes. An object that is stored in a variable after it was released is left over.
- A new value that a `ref` of a module refers to is in the memory of the module variables, because the end function and the host can still use it. That also holds if it needs no release.
- An end function that is too large gives the error "The code that releases the variables of all modules is too large." at the first module-level statement.

## In the bytecode

| Added to | What |
|---|---|
| `bytecode_program` | the number of the end function, if there is one |
| `struct_description` | the step function and number of steps, the constructors with their parameter types, and a function that writes the zero value, if the type has one |
| `runtime_function` | the [functions of the memory manager](../../runtime/memory.md#functions-for-the-generated-code), with their signatures |
| `runtime_error_kind` | `no_memory_left`, `target_released` |

- The emitter makes the functions in `struct_description` for each struct in the list, because the [host](../../runtime/host-interface.md#creating-values) can create and release every one of them in a debug build.
- In a release build, the optimizer removes those [without a use](../optimizer.md#7-functions-without-a-use). The description still says what the struct has: the number of steps, the constructors with their parameter types, and `has_zero_value` stay. Only the number of the function is then empty, for a step function, a constructor or a zero value. A struct must be released if its number of steps is not 0, also without a step function.
- `is_preserved` of a `struct_description` says whether the struct is [preserved](code-organisation.md#preserved-definitions), by `@preserve` or by something that uses it. All functions in the description then stay. It is needed next to the property of each function, because the step function and the one for the zero value are not in the source.
- The instruction `call_runtime` of the [bytecode](bytecode.md#calls) is built now. `call_address` and `function_address` exist, but were not used until now.

## C

A `T[]` is passed as the address of its first element, and null as a null address. C does not know ownership, so `owned` types are not possible: see [Exchanging values with C](../../language/functions.md#exchanging-values-with-c).

## Example

```shade
struct node {
    i32 value;
    owned ref node next;
}

func test() {
    owned ref node n := new node { value = 5 };
}
```

The step function of `node` and the function `test` do this:

```text
node, step 1:
    load the address of `next`
    add_released(that address, the step function of node, 1)

test:
    write 5 at offset 0 and null at offset 8 of a temporary place
    allocate(24)
    if not null: copy the temporary place to it
    store the address and the size in the slot of n
    release an object(the address in the slot of n, the step function of node, 1)
    return
```

## Classes

| Folder in `compiler/frontend/emit` | Class | Responsibility |
|---|---|---|
| `lifetimes` | `release_rules` | Whether a type needs a release, and its number of steps |
| | `step_function_emitter` | The step function of a type |
| | `release_function_emitter` | The two functions that are the same for each type |
| | `release_emitter` | The release of one variable, field or temporary value |
| | `constructor_fields` | Whether an assignment in a constructor gives a field without a zero value its first value |
| | `scope_tracker` | What must be released in each open block and statement |
| | `variable_flags` | Which variables have a flag |
| | `end_function_emitter` | The end function |
| | `final_release_emitter` | The release of one value in the end function, which first stores null in each owner |
| | `released_value` | The data of something that must be released: its place, its flag, and the `bool` that says whether a variable of a module has a value |
| `creation` | `new_object_emitter`, `new_array_emitter` | `new`, and new dynamic arrays |
| `assignments` | `move_assignment_emitter` | `<-` |
| | `value_replacer` | The order of [Replacing a value](#replacing-a-value), for all assignments |
| | `array_copy_emitter` | [Copying](#copying-arrays) and swapping the elements of a `T[]` |
| | `moved_value_replacer` | `<-` for a struct or `T[n]` that exists already: [directly](#moving-directly), element by element, or through a temporary place. It was `moved_array_replacer`, when it was only used for a type that contains a `T[n]`. |
| | `zero_value_replacer` | The zero value of a [variable of a module](#variables-of-modules) that a function uses, without a copy of it |
| `expressions` | `moved_value_emitter` | The value after `<-`, and what is left behind |
| `compiler/frontend/emit` itself | `array_reference_emitter`, `emitted_array` | The address and the length of an array |
| | `struct_function_emitter` | The functions with which the host creates and releases a struct |
| | `temporary_places` | The [temporary places](#large-temporary-places) for one replacement or list, on the stack or in blocks |

In `compiler/backend/targets/native/lowering`, `runtime_call_lowering` is added for `call_runtime`.

## Order of building

1. `memory_manager`, `call_runtime` and the runtime functions.
2. `new` and `owned ref` for structs without anything to release: creating, borrowing, and releasing at the end of a block.
3. Step functions, destructors and the release functions.
4. Moving, with flags and zero values, and replacing values.
5. Temporary values.
6. Dynamic arrays.
7. Variables of modules, and `end`.
8. A `T[]` for C, and the types of the host.

## Tests

| Folder | Tests |
|---|---|
| `tests/emit` | One file for each class, with the text of the bytecode |
| `tests/programs` | `object`, `destructor`, `move`, `dynamic_array` and `lifetime` programs |

The programs always include: a chain of 1,000,000 nodes, the order of all destructors in a nested struct and array, a move on one of two paths, `break`, `continue` and `return` from nested blocks, a destructor that releases something itself, `exit` and a runtime error in a destructor, and no memory left at each kind of request.

For [moving directly](#moving-directly), the tests always include:

- a struct without an array that is moved between two elements, two fields, two variables of a module, and through a `ref`: one `copy_memory`, and no slot
- a move to itself, as `a[i] <- a[j];` with the same index, `a <- a;` for a variable of a module, and through two references to the same value
- a local variable and a parameter as the source: no comparison, and nothing is written to it
- a field with a default value that is not 0, which the source has after the move
- what still needs a temporary place: a zero value with a constructor, a struct with a destructor, a struct with a `string`, and the result of a call
- an index outside the array on each side, after which nothing has changed
