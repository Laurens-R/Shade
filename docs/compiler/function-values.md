# Function values

This document describes how a [function as a value](../language/functions.md#functions-as-values) is stored. It is the same for an ordinary function, an instance of a generic function, an external function and a lambda, because the type `ref func(i32) -> i32` does not tell which of these it is.

## The value

A value with a function type takes 16 bytes, which is `address_with_length_size`:

| Offset | Contents | Lambda | Every other function |
|---|---|---|---|
| 0 | call address | the code of its method | the code of the function. For an external function, that of a [function around it](code-generation/functions-as-values.md#external-functions). |
| 8 | object address | its struct | null |

- A call reads both addresses from the value itself, so it needs no extra read from memory.
- `null` has a call address of null.
- Two values are the same for `:==` if both addresses are the same.

## The struct of a lambda

The struct is a [generated definition](generated-definitions.md). [Lambdas](parser/lambdas.md) describes how the parser makes it. Its fields are, in this order:

| Field | Type | Contents |
|---|---|---|
| release address | `ptr` without a type, see `type_expression::is_raw_address` | the code that releases the captured variables, or null if none of them needs that |
| one for each captured variable | `ref T`, `const ref T`, or the type of the variable | the reference or the copy, see [Types of the fields](parser/lambdas.md#types-of-the-fields) |

The release address is always at offset 0. It can therefore be found through the object address alone, without knowing the struct.

## Releasing a lambda

For an `owned ref point`, the type tells which destructor must be called. For an `owned ref func() -> string`, it does not: every lambda with that signature fits, and each has other captured variables. At the end of its lifetime, the generated code therefore does this:

1. If the object address is null, there is nothing to release.
2. If the release address is not null, call it with the object address and the number 1. It has the parameters of a [step function](code-generation/objects-and-ownership.md#step-functions), so that the memory manager can call it as every other one.
3. Release the memory of the object.

A lambda without an owner is released at the end of its block. Its struct is known there, so the captured variables are released directly, and the release address is not used.

How the object address is passed to the code, and how a function without an object ignores it, is in [Functions as values](code-generation/functions-as-values.md#the-object-parameter).
