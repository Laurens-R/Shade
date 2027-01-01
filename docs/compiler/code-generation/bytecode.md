# Bytecode

This document describes the contents of the bytecode: the parts of a program, the types and the instructions. For its role and its form, see [Code generation](../code-generation.md#bytecode). How each part of the language is translated to it is not described here.

## Parts of a program

| Part | Contents |
|---|---|
| functions | see [Functions](#functions) |
| start function | the function that contains the module-level statements, in the order in which they run |
| end function | the function that releases the variables of all modules, see [Objects and ownership](objects-and-ownership.md#variables-of-modules). It does not exist if nothing must be released. |
| release functions | the numbers of the functions "release an object" and "release a value", if the program has them. The host needs them to release its own values. |
| module variables | the size, alignment and [path](../../language/modules.md#paths) of each one. Their memory is filled with zeros when the program is loaded. |
| constant data | the texts of string literals, each followed by a null character, and with two [numbers](strings.md#how-a-string-is-stored) in front of it. The texts cannot be changed. The bytecode only contains the texts, which must be valid UTF-8: the [backend](backend.md#constant-data) adds the rest. |
| external functions | the declaration, signature and libraries of each function with `@external_c` or `@external_host`, see [External functions](external-functions.md#in-the-bytecode) |
| functions for the host | the declaration of each function that the host can call. In a release build, only those that [are still there](../optimizer.md#what-the-host-loses). |
| tests | the path, function and position of each [test](../../language/attributes.md#tests) in the main file, in the order of the source. Only in a [test build](../../runtime/testing.md#a-test-build). |
| function types | for each function type that the host can use: its text, and the function that calls [a value of the host](functions-as-values.md#values-that-the-host-makes) with it. Also the number of the function that releases such a value. |
| SIMD data | the constants and positions of the SIMD instructions, see [SIMD data](simd.md#simd-data) |
| types | what the [host interface](../../runtime/host-interface.md#requirements-for-other-designs) needs to compare, create and release structs and enums: for each struct its fields, step function, number of steps, constructors with their parameter types, and the function that writes its zero value. For each enum its names and zero value. |

The program also contains whether it is a debug build, for the checks that the runtime does itself, and whether it is a [test build](../../runtime/testing.md#a-test-build).

Every part has a number, its index in the list of its kind. Instructions refer to the number, and never to a name.

## Types

A register has one of these types:

| Type | Contents |
|---|---|
| `i8` `i16` `i32` `i64` | an integer of this size, without a sign of its own |
| `f32` `f64` | a floating-point number |
| `bool` | 0 or 1 |
| `address` | an address of 64 bits, or 0 for null |
| `i8x16` to `f64x4` | a [SIMD value](simd.md#types-of-a-register) |

- `u32` and `i32` in Shade are both an `i32` here. Where the sign matters, there are two instructions, such as `divide_signed` and `divide_unsigned`.
- An enum has the type of its integer.
- A size or length is an `i64`. It is never negative, and is treated as unsigned.
- Values of 16 bytes use [two registers](../code-generation.md#values).

## Functions

A function has:

- parameters: a list of types. The parameters are those of its first block.
- an *object parameter*, only for the method of a lambda: an `address` after all others, see [The object parameter](functions-as-values.md#the-object-parameter). The text shows it as `object`.
- results: a list of zero, one or two types. Two are used for a value of 16 bytes.
- stack slots: a list of places on the stack, each with a size and an alignment. A slot exists until the function ends, and its contents are undefined at the start.
- blocks: a list, of which the first one is where the function starts. No instruction can jump to the first block.
- whether it *reports at the caller*: its errors then have the position of the call of this function, see [Position of an error](functions-as-values.md#position-of-an-error).
- whether it is a *macro*, as `is_macro`. `bytecode_emitter` copies this from the attribute [`@macro`](../../language/attributes.md#macros) of the function, or of the instance. Only the [optimizer](../optimizer.md#macros) uses it. The text shows it as `macro`, after the results. A test in `tests/emit` checks it for a function, a method, a constructor and an instance, and that a lambda in a macro is not one.
- whether it is *preserved*, as `is_preserved`. `bytecode_emitter` gets this from [`preserved_definitions`](code-organisation.md#preserved-definitions), and only the [optimizer](../optimizer.md#7-functions-without-a-use) uses it. The text shows it as `preserved`, after `macro`.

A struct or fixed array is passed as an address:

| | How it is passed |
|---|---|
| parameter | The caller makes a copy in its own stack slot, or moves the value there, and passes the address. The function can change that memory. |
| result | The caller passes the address of memory without a value as the first parameter. The function stores the result there, and has no result in a register. |

This only holds between functions of Shade. The machine layer applies the [rules of C](../code-generation.md#calling-c-functions) for a C function.

## Notation

The bytecode can be written as text, for tests and for finding errors. There is no step that reads this text.

```text
function 3 "largest" (i32, i32) -> i32
  slot 0: size 4, alignment 4

  block 0 (%0: i32, %1: i32):
    %2 = less_signed i32 %0, %1
    branch %2, block 1, block 2(%0)

  block 1:
    jump block 2(%1)

  block 2 (%3: i32):
    return %3
```

- `%2` is a register.
- The type after the name of an instruction is that of its operands, or of the value in memory. For a conversion, it is the type of the result: `%1 = extend_signed i64 %0`.
- What an instruction refers to comes first, followed by its operands: `%2 = call 1, %0, %1` calls function 1. Only the error of a `check` and the number of [SIMD data](simd.md#simd-data) come last.
- A check or call ends with its position: `check_divisor i32 %0 at 0:12` is line 12 of file 0.
- An integer constant is written as a signed number.

### A complete program

The text of a program starts with everything that the instructions refer to by its number, followed by all functions. A part without contents is left out. The command writes this text with [`--dump-bytecode`](../../runtime/loading-and-running.md#options).

```text
debug build
start function: 2
end function: 5

files:
  0: "main.shade"

module variables:
  0: "count", size 4, alignment 4

constant data:
  0: "hello\n"

external functions:
  0: "print" (address, i64)

signatures:
  0: (i32) -> i32

function 0 "largest" (i32, i32) -> i32
  ...
```

- `debug build` is only written for one, and so is `test build`, on the line after it. The start function and the end function are written if the program has them.
- Special characters in a text are written as in the source, such as `\n`.
- The signatures are those of the [calls](#calls) to an address.
- The parts that only the host uses, such as the types, are left out. The only exception is `preserved structs`, before the functions: the number and path of each struct that is [preserved](code-organisation.md#preserved-definitions), such as `1: "m::b"`.

## Instructions

`a`, `b` and so on are registers. A number that is written as part of the instruction, and is therefore known during compilation, is called *fixed*.

### Constants and addresses

| Instruction | Result |
|---|---|
| `constant` type, fixed value | the value. For an `address`, 0 is null and any other value is a raw address. |
| `slot_address` slot | the address of a stack slot |
| `variable_address` variable | the address of a module variable |
| `data_address` data | the address of constant data |
| `function_address` function | the address of the code of a function |
| `offset_address` a, fixed offset | `a` plus a number of bytes, for a field |
| `element_address` a, index, fixed size | `a` plus the index multiplied by the size, for an element. The index is an `i64`. |

### Memory

| Instruction | Effect |
|---|---|
| `load` type, address, fixed offset | reads a value from the address plus the offset |
| `store` type, address, fixed offset, value | writes a value |
| `copy_memory` target, source, size | copies a number of bytes. The two areas can overlap: the result is as if the source was read completely first. |
| `clear_memory` target, size | fills a number of bytes with zeros |

- The size of `copy_memory` and `clear_memory` is a register of type `i64`.
- An address is always a multiple of the alignment of the type, except possibly an address that comes from a `ptr`. A `load` and `store` must therefore also work for every other address.
- These instructions do not check anything.

### Integers

Both operands have the same integer type, which is also the type of the result.

| Instruction | Result |
|---|---|
| `add` `subtract` `multiply` | the lowest bits of the result, so it [wraps around](../../language/expressions.md#overflow) |
| `negate` | 0 minus the operand, which also wraps around |
| `divide_signed` `divide_unsigned` | the quotient, see [Division](#division) |
| `remainder_signed` `remainder_unsigned` | the remainder, see [Division](#division) |
| `bitwise_and` `bitwise_or` `bitwise_xor` `bitwise_not` | the operation for each bit |
| `shift_left` | shifted, filled with zeros |
| `shift_right_signed` | shifted, filled with the sign |
| `shift_right_unsigned` | shifted, filled with zeros |

For a shift, the second operand has the same type as the first one. Only its lowest 3, 4, 5 or 6 bits count, as the [language](../../language/expressions.md#bitwise-operators) prescribes.

#### Division

- The quotient is rounded towards zero, and the remainder has the sign of the first operand, see [Rounding of a division](../../language/expressions.md#rounding-of-a-division).
- The divisor is never 0: `check_divisor` comes first. Without that check, the result is undefined.
- The smallest number divided by -1 does not fit in its type. It wraps around, so the quotient is that same number, and the remainder is 0. An x64 processor stops the program for this, so the machine layer must handle it.

### Floating point

Both operands are an `f32` or both an `f64`, which is also the type of the result. The calculations follow IEEE 754, and round to the nearest value.

| Instruction | Result |
|---|---|
| `float_add` `float_subtract` `float_multiply` `float_divide` | the result of the calculation. A division by 0 gives infinity or NaN. |
| `float_remainder` | the remainder with the sign of the first operand, NaN if the divisor is 0 |
| `float_negate` | the operand with the other sign, also for 0 and NaN |

Two calculations are never combined into one with a single rounding, such as a multiplication and an addition. The results would then differ for each platform.

### Comparisons

The result is a `bool`.

| Instruction | Operands |
|---|---|
| `equal` `not_equal` | two integers, `bool`s or addresses of the same type |
| `less_signed` `less_equal_signed` `less_unsigned` `less_equal_unsigned` | two integers of the same type |
| `float_equal` `float_not_equal` `float_less` `float_less_equal` | two floating-point numbers of the same type |

- For `>` and `>=`, the operands are swapped.
- If one of the operands is NaN, `float_not_equal` is true and the other three are false. `!(a < b)` can therefore not be replaced by `a >= b` for floating-point numbers.
- `logical_not` gives the other value of a `bool`. `&&` and `||` have no instruction, because the right operand may have to be skipped.

#### Choosing a value

| Instruction | Result |
|---|---|
| `select` type, bool, a, b | `a` if the `bool` is true, and otherwise `b` |

- `a` and `b` have the same type, which is also the type of the result. Every type is allowed, except for SIMD values.
- Both values already exist, so there is no `branch`. In the text, the type is that of the values: `%3 = select f64 %2, %0, %1`.
- It never calculates with the values. Infinity, NaN and -0 are therefore given as they are, with the same bits.
- The emitter does not use it. Only the [optimizer](../optimizer.md#values-chosen-without-a-branch) makes it.

### Conversions

| Instruction | From | To | Result |
|---|---|---|---|
| `extend_signed` | integer | larger integer | the same number, read as signed |
| `extend_unsigned` | integer or `bool` | larger integer, or for a `bool` any integer | the same number, read as unsigned |
| `truncate` | integer | smaller integer | the lowest bits |
| `signed_to_float` `unsigned_to_float` | integer | `f32` `f64` | the nearest value |
| `float_to_signed` `float_to_unsigned` | `f32` `f64` | integer | see below |
| `float_extend` | `f32` | `f64` | the same number |
| `float_truncate` | `f64` | `f32` | the nearest value |
| `integer_to_address` | `i64` | `address` | the same bits |

- Everything that is rounded to the nearest value becomes the even one if it is exactly halfway.
- `float_to_signed` and `float_to_unsigned` round to an integer. A value outside the range of the integer type becomes the nearest limit, and NaN becomes 0.
- A number becomes a `bool` through a comparison with 0.

### SIMD

See [SIMD](simd.md#instructions).

### Checks

A check does nothing if the condition holds. Otherwise it causes a [runtime error](../code-generation.md#runtime-errors).

| Instruction | Condition | Used for |
|---|---|---|
| `check_null` address | the address is not 0 | use of a `ref`, `string`, dynamic array or function value |
| `check_bounds` index, length | the index is less than the length, both read as unsigned | an element, or a character of a string |
| `check_divisor` integer | the number is not 0 | `/` and `%` with integers |
| `check` bool, fixed error | the value is true | every other runtime error, such as a negative size, a different number of elements, or a number that is no value of an enum |

- An index is extended to an `i64` with its own sign before `check_bounds`. A negative index is then a very large unsigned number, so one comparison is enough.
- The instructions are the same for a debug and a release build. Only the optimizer makes a difference.

### Calls

| Instruction | Calls |
|---|---|
| `call` function, arguments | a function in the bytecode |
| `call_address` address, signature, arguments, object | the function at an address. The object is an `address`, and is passed exactly if the signature has it. That of a function value always has it, and a function without an object parameter then ignores it. That of a [step function](objects-and-ownership.md#step-functions) never has it, because these are not called through a function value. |
| `call_external` external function, arguments | a function with `@external_c` or `@external_host` |
| `call_runtime` runtime function, arguments | a function of the runtime |

- A call has as many results as the function.
- `call_runtime` is used for everything that needs more than a few instructions, or memory: creating and releasing memory, working with strings, and converting numbers to text. The list of these functions is in [Memory manager](../../runtime/memory.md#functions-for-the-generated-code) and [Strings in the runtime](../../runtime/strings.md#functions-for-the-generated-code).
- A call can cause a runtime error. The program does not continue after the call then.

### End of a block

Each block ends with exactly one of these, and they are not allowed anywhere else:

| Instruction | Effect |
|---|---|
| `jump` block, arguments | continues with the block |
| `branch` bool, block, arguments, block, arguments | continues with the first block if the value is true, and otherwise with the second one |
| `return` values | ends the function with its results |
| `exit` code | [ends the program](../../language/statements.md#ending-the-program), with an `i32` |

## Order

Instructions have their effect in the order in which they are written. An optimization may only change that if the program cannot notice it. Memory, calls, checks and `exit` have effects that a program can notice. Every other instruction only gives a result, and can be removed if that is not used.

## Positions

Each check and each call has a position in the source: the number of the [file](../source-loading.md#bytecode) and the line. No other instruction can cause a runtime error.

## Verification

The rules for SIMD are in [SIMD](simd.md#verification).

A verifier checks whether the bytecode of a function is correct. It runs in the tests and in a debug build of the compiler, after emitting and after each optimization. It returns the first error. That is a mistake in the compiler, which gives a `compiler_exception` for it.

- Each register gets a value once, and that happens before every use, on every path.
- The number and the types of the operands, arguments, parameters and results are correct.
- Each block ends with one of the instructions for that, and has no others of them.
- Every number refers to something that exists.
- Each check and each call has a position.
- Only an external function of C has a `c_signature`, so only a call of such a function can have variable arguments. The alignment of a struct in it is at most 8. See [External functions](external-functions.md#verification).
- The start function, the end function and each test have no parameters and no results. Only a test build has tests.
- The functions for releasing and creating values, which the host uses, have the parameters that belong to them. *Release an object* and *release a value* exist if a struct in the list has a step function, and the first one also if the list of function types is not empty. A step function can only exist if the number of steps is not 0. In a debug build, it must then exist. *Release a value of the host* exists if there is a function for such a type.
- The signature of a host function, of a function that the host can call, of the functions for a value of the host and of a constructor in a struct description fits the types in its declaration. `host_function_verifier` checks this.
