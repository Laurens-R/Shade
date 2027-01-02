# Structs, arrays and references

This document describes part 3 of the [order of building](translation.md#order-of-building): enums, structs, fixed arrays, `ref` and `ptr`. How these are exchanged with C and with the host is in [External functions](external-functions.md#structs-and-addresses) and in [External functions in the runtime](../../runtime/external-functions.md#types-of-part-3).

## What belongs to this part

| Built now | Built later |
|---|---|
| enums: values, comparisons, conversions | |
| structs: fields, methods, `this`, constructors, initializer lists, copies | a struct with a destructor, or with something that must be released (part 4) |
| fixed arrays: lists, elements, copies, `lengthof`, `foreach` | `T[]`, also one that refers to a fixed array (part 4) |
| `ref` and `ptr`: `:=`, `:==`, `!==`, null, parameters, results, `ptr(...)` with an integer | `owned ref`, `new` and `<-` (part 4), `ptr(...)` with a string (part 5) |

- Everything that is built later still gives a `compiler_exception` in the emitter.
- The [use of a released object](../../language/structs.md#using-a-released-object) is not checked, so no code is generated for it.
- No new instruction is needed in the bytecode, and no new operation in the machine layer, except for structs in a call to C.

## How a value is stored

`type_translator` divides all types into three kinds:

| Kind | Types | A value of an expression is |
|---|---|---|
| one register | numbers, `bool`, enums, `ptr`, [SIMD values](simd.md) | the register |
| two registers | `ref` | the address, and the size as an `i64` |
| in memory | structs, `T[n]` | the address of the memory that contains it |

- An enum has the register type of its integer type, and the sign of that type.
- The size in a `ref` is that of the type that it refers to, such as 8 for a `ref i64`. Only the address tells whether the `ref` is null. The size of a null `ref` has no meaning, and can be 0.
- In memory, the address of a `ref` is at offset 0 and the size at offset 8.
- An expression with a value in memory does not copy it. The code that uses the value copies it at once, before anything else is emitted that could change it.

## Places

A variable that is a reference has two addresses. `place_emitter` therefore answers two questions:

| Method | Gives | For a `ref` `r` that refers to `x` | Used for |
|---|---|---|---|
| `emit` | the place of the *value* | the address of `x`, after `check_null` | `=` `==` and every other use of the value |
| `emit_storage` | the place of the variable itself | the address of `r` | the target of `:=` |

For something that is not a reference, both give the same.

| Expression | Place of the value |
|---|---|
| variable | the address of its slot or of the module variable |
| a `ref`, in any of these places | `load` the address from there, and `check_null` |
| a `ptr` | `load` the address. Nothing is checked. |
| `a.x` | the place of `a`, and `offset_address` with the offset of the field |
| `x` and `this.x` in a method | `offset_address` from the address of `this`, without a check, see [Methods](#methods) |
| `a[i]` with a `T[n]` | the place of `a`, the index, `check_bounds` with `n`, and `element_address` |
| `p[i]` with a `ptr` | the address in `p`, the index, and `element_address`. Nothing is checked. |
| a call that returns a `ref` or `ptr` | the address in the result, with `check_null` for a `ref` |
| a call that returns a struct or array, or another new value | the address of a [temporary place](#new-values) |

- An index is extended to an `i64` with its own sign.
- A check is done when its part is reached, from left to right. In `r.x = f()`, the check of `r` therefore comes before the call, because the [parts of the target come first](../../language/expressions.md#order-of-evaluation). The address does not change anymore, also if `f` makes `r` refer to something else.
- The emitter does not leave out a check, also not when a check before it already covers it. That is up to the optimizer.

## References

`reference_emitter` gives the address that `:=` stores. The *type of the target* decides which one that is, as in [Assigning to references](../../language/types/references.md#assigning-to-references):

| Value | Address |
|---|---|
| a `ref` or `ptr` with as many levels of `ptr` as the target | the address that it has, without a check |
| a variable, field or element that is not a reference | its own address |
| a `ptr T`, for a `ptr ptr T` | its own address |
| `null` | `constant address 0` |
| an integer literal, or `ptr(...)` with an integer | the integer, extended to an `i64` with its own sign, and `integer_to_address` |
| `ptr(...)` with an array or a `string` | the address of the first element or of the text, without the length. It can be null. |
| a new struct value, or a temporary value for a `const ref` | the address of a [temporary place](#new-values) that contains the value |
| `c ? a : b` | a block for each value, which both jump to the end with their address |

For a `ref` target, a `constant` with the size of its type follows as the second register.

| Expression | Bytecode |
|---|---|
| `a := b` | the storage of `a`, the address of `b`, and a `store` of one or two registers |
| `a :== b` `a !== b` | `equal` or `not_equal` with both addresses. The size plays no part. |
| `ptr` to `bool` | `not_equal` with a null address |
| `ref` to `bool` | the conversion of the value that it refers to, if that converts to `bool`. Otherwise as for a `ptr`. |

A temporary place exists until the function ends, which is always long enough: a `const ref` to a temporary value needs it until the end of the block. In a loop, each pass uses the same place again.

## Enums

| Expression | Bytecode |
|---|---|
| `color::red` | `constant` with the value of the name |
| `==` `<` and so on | the comparison for the integer type, with its sign |
| enum to a number | the conversion from the integer type |
| number to an enum | the conversion to the integer type, followed by a check that a name has that value |
| zero value | `constant` with the value of the *first* name, which is not always 0 |

The conversion to the integer type keeps the lowest bits, as every [explicit conversion](../../language/types/conversions.md#explicit-conversions). The type checker does the same for a [constant](../type-checker.md#enums), so a constant and a variable with the same number always give the same result.

`enum_conversion_emitter` sorts the values of the names, and joins those that follow each other to a range. Each range needs one comparison: `value - lowest <= highest - lowest`, without a sign. With several ranges, a block for each of them jumps to the end as soon as one fits. The end does `check no_enum_name`. Most enums have a single range, and need no extra blocks.

## New values

A struct or array that is created by an expression is written directly to the memory where it must go, so nothing is copied. `memory_value_emitter` therefore receives a node *and* the address of memory without a value:

| Node | What is written |
|---|---|
| `initializer_list` | each field of the list, in the order of the source, and then the default values of the other fields |
| `array_list` | each element, in the order of the source |
| `zero_value`, or a declaration without a value | see [Zero values](#zero-values) |
| `function_call` | the address is the first argument of the call, see [Calls](#calls) |
| `conditional_expression` | a block for each value, which both write to the same address |
| every other expression | `copy_memory` from the address of its value |

A part that is a struct or array itself is written in the same way, to the address of that part.

Where the memory comes from:

| Use | Memory |
|---|---|
| declaration | the variable itself. It cannot be used in its own initial value, so nobody can notice that it is not complete yet. |
| assignment of a new value to something that exists | a temporary place, followed by `copy_memory` to the target |
| argument | a temporary place, which is then the copy for the function |
| `return` | the address for the result that the caller gave |
| everything else, such as `make().x` | a temporary place |

- An assignment needs the temporary place because the value can still use the target: `p = { x = p.y, y = p.x };` swaps the two fields.
- If the value of an assignment exists already, as in `a = b;`, it is copied directly. `copy_memory` allows that both are the same variable. For `a <- b;`, see [Moving directly](objects-and-ownership.md#moving-directly).
- A temporary place is a stack slot of its own. The emitter does not use a slot twice. Since part 4, a [large one](objects-and-ownership.md#large-temporary-places) for an assignment is in a block of the memory manager.

### Zero values

- If every byte of the zero value is 0, it is one `clear_memory`. `zero_value_emitter` determines that from the type.
- Otherwise, each field gets its default value or its own zero value. A field with a struct that has a constructor calls it. The type checker tells which one, as for the [declaration](../type-checker.md).
- For an array, one element is written in a loop over all elements. `element_loop` makes that loop.

### Variables of modules

A function can use a variable of a module [before its declaration has run](../../language/modules.md#program-start). What happens depends on the zero value of its type:

| Zero value | Before the declaration |
|---|---|
| all bytes 0 | the memory already contains it |
| a [constant](translation.md#variables), whatever its zero value is | if a function refers to it, the start function writes its value before the first statement |
| something else, without a constructor | if a function uses the variable, the start function writes it before the first statement |
| needs a constructor, or does not exist | a runtime error |

For the last one, the program gets an extra variable of the type `bool`, which becomes `true` directly after the declaration. Each use of the variable in a function first does `check variable_without_value` with it. The start function itself does not check it, because the compiler already reports such a use there. `module_variable_states` keeps these variables, and has no entry for a variable that is only used in the start function.

## Structs

### Methods

A method is a function with an extra parameter: the address of `this`, as one register of the type `address`.

- The size is not passed, because the method knows its struct. If `this` is used as a `ref`, the size is added as a constant.
- The caller does `check_null` if the value is reached through a `ref`. `this` is therefore never null inside a method, and is not checked there again. Through a `ptr`, nothing is checked.
- The address of the value is determined before the arguments.
- `this = other;` copies to that address.

### Constructors

A constructor is a method without a result. The caller gives the address of memory without a value.

1. The constructor first gives each field its default value or zero value, in the order of declaration. This code is in the constructor itself, so it exists only once.
2. A field without a zero value is skipped. The [code analysis](../code-analysis.md) has checked that the body assigns it before it is used.
3. The body follows.

### Copies

`=` with a struct or array is one `copy_memory` with the size of the type, including the bytes between the fields. A struct that needs more than that cannot be copied, and is only created or moved.

A struct or array with a size of 0 is not copied at all.

## Calls

The parameters of a function in the bytecode are, in this order:

| # | Parameter | Only if |
|---|---|---|
| 1 | the address for the result | the function returns a struct or array |
| 2 | the address of `this` | it is a method or constructor |
| 3 | the parameters of the source: one register, two for a `ref`, or the address of a copy | |

- The caller makes the copy of a struct or array, in a place that is not used for anything else. The function can change it.
- A new value is written directly to that place, so it is not copied.
- The memory for the result never contains a value yet, and nobody else has its address. The function can therefore write to it before it has calculated everything.
- A function that returns a `ref` has two results.
- A default value is emitted by the caller, as for a [number](translation.md#calls).

`type_translator::get_signature` is the only place that knows this order.

## foreach

For a fixed array, `foreach` becomes a loop with an index of the type `i64` in a slot of its own:

1. Before the loop: the place of the array, once, and the index 0.
2. Condition: the index is less than the number of elements.
3. Body: the `element_address`. The variable gets a copy of the element, or refers to it. The [conversions](../../language/types/conversions.md) are the same as for every other value. The statements follow.
4. Update: the index plus 1. `continue` jumps here.

No `check_bounds` is needed. The number of elements of a fixed array never changes, so reading it again for each pass makes no difference.

`lengthof` of a fixed array is a `constant`. The array itself is still emitted, because it can contain a call.

## Types in the bytecode

The program gets a list of the structs and enums, which the runtime compares with those of the host:

| Kind | Contents |
|---|---|
| struct | path, size, alignment, and for each field its name, type and offset |
| enum | path and integer type |

- A type is written as text, as in a [function declaration](external-functions.md#in-the-bytecode).
- Every struct and enum of the source is in the list, and each instance of a generic struct, with its full name such as `box<i32>`. Templates, the structs of lambdas and structs with a [SIMD value](simd.md#host) in them are not.
- The code that releases a struct is added in part 4.

## Example

```shade
struct point {
    i32 x;
    i32 y;

    func sum() -> i32 {
        return x + y;
    }
}

func total(ref point p) -> i32 {
    return p.sum();
}
```

```text
function 0 "point::sum" (address) -> i32
  slot 0: size 8, alignment 8

  block 0 (%0: address):
    %1 = slot_address 0
    store address %1, 0, %0
    %2 = slot_address 0
    %3 = load address %2, 0
    %4 = offset_address %3, 0
    %5 = load i32 %4, 0
    %6 = slot_address 0
    %7 = load address %6, 0
    %8 = offset_address %7, 4
    %9 = load i32 %8, 0
    %10 = add i32 %5, %9
    return %10

function 1 "total" (address, i64) -> i32
  slot 0: size 16, alignment 8

  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:11
    %5 = call 0, %4 at 0:11
    return %5
```

## Classes

These are added to the folders of [the emitter](code-organisation.md#from-the-ast-to-bytecode):

| Folder | Class | Responsibility |
|---|---|---|
| `emit` | `type_translator` | Also tells the [kind](#how-a-value-is-stored) of a type, and makes the complete signature |
| | `emitted_value` | Nothing, one register, two registers, or the address of a value in memory |
| | `reference_emitter` | The address for `:=`, `:==` and a reference parameter |
| | `function_context` | Also makes a slot for a temporary value |
| | `program_context` | What all functions share |
| | `type_list_emitter` | The list of structs and enums |
| | `zero_values` | Tells whether the zero value of a type is all zeros, or needs a constructor |
| | `module_variable_states` | Whether a [variable of a module](#variables-of-modules) already has its value |
| `places` | `field_emitter`, `element_emitter`, `this_emitter` | One kind of place each |
| `assignments` | `reference_assignment_emitter` | `:=` |
| `conversions` | `enum_conversion_emitter`, `reference_conversion_emitter` | To and from an enum, and from a reference to `bool` |
| `calls` | `method_call_emitter` | The address for `this`. A constructor is called by `function_call_emitter`, as every function. |
| `creation` | `first_value_emitter` | Chooses how a value is [written to memory](#new-values) that has none yet, and copies a struct or array |
| | `field_value_emitter` | The values of the fields that are not in a list, also at the start of a constructor |
| | `initializer_list_emitter`, `array_list_emitter` | One kind of list each |
| | `element_loop` | The loop over the elements of an array |
| `expressions` | `stored_value_emitter` | Loads the value of a place |
| | `enum_value_emitter`, `reference_comparison_emitter`, `length_emitter` | One kind of expression each |
| `statements` | `foreach_emitter` | |

In `shared/bytecode`, `struct_description`, `enum_description` and `field_description` are added. They only contain data.

## Order of building

Each step is tested with complete programs before the next one starts.

1. Enums.
2. The three kinds of values, and `ref` and `ptr` to numbers: places, `:=`, `:==`, parameters and results.
3. Structs without constructors: fields, initializer lists, zero values, copies, parameters and results.
4. Methods, `this` and constructors.
5. Fixed arrays: lists, elements, `lengthof` and `foreach`.
6. Structs, addresses and arrays for C, see [External functions](external-functions.md#structs-and-addresses).
7. The list of types, and the [types of the host](../../runtime/external-functions.md#types-of-part-3).

## Tests

| Folder | Tests |
|---|---|
| `tests/emit` | One file for each class, with the text of the bytecode |
| `tests/programs` | `enum`, `reference`, `struct`, `constructor` and `array` programs. They always include: a null `ref` in every kind of use, an index at both limits, a value that uses its own target, a struct in a struct in an array, an argument that the function changes, and the order in which calls run. |
| `tests/backend` | `copy_memory` and `clear_memory` with more sizes, and a function with an address for its result |

The backend already has all instructions that this part uses, so most tests are complete programs.
