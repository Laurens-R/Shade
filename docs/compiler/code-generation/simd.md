# SIMD

This document describes how [SIMD types](../../language/types/simd.md) become bytecode, and how the backend makes machine code of it. How the source is read and checked is in [SIMD in the parser](../parser/simd.md).

## Principles

- A SIMD value is in one register of the bytecode, as a number is. The [optimizer](../optimizer.md#2-variables-in-registers) therefore moves a variable from the stack to a register in the same way.
- No operation calls a function of the runtime or the host, except for what an array or object around the values needs anyway.
- The bytecode is the same for every platform. It has one instruction for each operation of the language, also for 256 bits. Only the machine layer knows that ARM64 needs two registers for these.
- An operation gives the same bits on every processor, except for the bits of a NaN that a calculation makes. Where one processor differs, its code for the operation corrects that.

## The same path as all other code

| Step | What handles SIMD | What is added |
|---|---|---|
| [Emitter](translation.md) | `expression_emitter` and the emitters for numbers. Where these choose between integers and floating point, SIMD is a third choice. | Those cases, and classes for what numbers do not have |
| [Bytecode](bytecode.md) | `opcode`, `opcode_table`, the verifier, the printer and the file, for each domain | A domain, 12 types and one kind of reference, `simd_data` |
| [Optimizer](../optimizer.md) | The same passes | The cases in [Optimizer](#optimizer) |
| Lowering | `instruction_lowering` calls the class of the domain | `simd_lowering` |
| [Machine layer](machine-layer.md) | `machine_code` has an object for each domain, with a file for each processor | `simd_operations` |
| Registers and calls | `asmjit`, as for every function | The alignment of a [`simd256` register](#calls) |
| Loading | `program_checker` | The [check of the processor](#registers-and-processors), and an [alignment of 16](#memory) |

Two things are different, and both are in the machine layer for x64 only: the [instructions of AVX](#instructions-of-avx-on-x64) for floating point, which every program uses, and `upper_half_pass`.

## Types of a register

The bytecode gets 12 types. As for integers, the sign is not a part of the type but of the instruction.

| Elements | 128 bits | 256 bits |
|---|---|---|
| `i8` | `i8x16` | `i8x32` |
| `i16` | `i16x8` | `i16x16` |
| `i32` | `i32x4` | `i32x8` |
| `i64` | `i64x2` | `i64x4` |
| `f32` | `f32x4` | `f32x8` |
| `f64` | `f64x2` | `f64x4` |

- `simd_shape` in `shared/bytecode` gives the element, the number of elements and the size of a type, and the type of its mask: `i32x4` for an `f32x4`.
- A SIMD value can be a parameter, argument, result and block parameter. `load`, `store`, `return`, `jump`, `branch` and the calls within the program work for these types without a change.
- `select` does not accept them. The [optimizer](#optimizer) therefore keeps a `branch` there.
- A function with a SIMD value as its result has no second result.

## Instructions

They form a [domain](code-organisation.md#domains) of their own, `simd_instructions`. The type after the name is that of the operands. For a value that is made, a `simd_reinterpret` and a [conversion](#conversions), it is that of the result: `%1 = simd_signed_to_float f32x4 %0`. All of them have the effect `none`.

### Values

| Instruction | Result |
|---|---|
| `simd_constant` type, fixed number | the value with this number in the [SIMD data](#simd-data) |
| `simd_splat` type, a | each element is the number `a` |
| `simd_extract` type, a, fixed index | the element, as a number |
| `simd_insert` type, a, fixed index, b | `a`, with the number `b` at the index |
| `simd_reinterpret` type, a | the same bits as another type of the same size |
| `simd_shuffle` type, a, b, fixed number | the elements at the positions with this number in the SIMD data. For one value, `a` and `b` are the same register. |

### Calculations

Both operands have the same type, which is also that of the result.

| Instruction | Elements |
|---|---|
| `simd_add` `simd_subtract` | integers |
| `simd_multiply` | `i16` `i32` |
| `simd_negate` `simd_and` `simd_or` `simd_xor` `simd_not` | integers |
| `simd_shift_left` `simd_shift_right_unsigned` | `i16` `i32` `i64`. The number of positions is an `i32`, of which only the lowest 4, 5 or 6 bits count. |
| `simd_shift_right_signed` | `i16` `i32`, in the same way |
| `simd_min_signed` `simd_min_unsigned` `simd_max_signed` `simd_max_unsigned` | `i8` `i16` `i32` |
| `simd_absolute` | `i8` `i16` `i32` |
| `simd_float_add` `simd_float_subtract` `simd_float_multiply` `simd_float_divide` `simd_float_negate` | `f32` `f64` |
| `simd_float_min` `simd_float_max` | `f32` `f64`: `a < b ? a : b` and `a > b ? a : b`, so `b` if one is NaN |
| `simd_float_absolute` `simd_float_square_root` | `f32` `f64` |
| `simd_float_floor` `simd_float_ceiling` `simd_float_truncate` `simd_float_round` | `f32` `f64` |
| `simd_sum` `simd_float_sum` | the result is a number. Neighbours are added first, as the [language](../../language/types/simd.md#functions) prescribes. |

### Comparisons and masks

| Instruction | Result |
|---|---|
| `simd_equal` `simd_not_equal` | a mask, for integers |
| `simd_less_signed` `simd_less_equal_signed` | a mask, for integers |
| `simd_less_unsigned` `simd_less_equal_unsigned` | a mask, for `i8` `i16` `i32` |
| `simd_float_equal` `simd_float_not_equal` `simd_float_less` `simd_float_less_equal` | a mask |
| `simd_select` type, mask, a, b | `(a and mask) or (b and not mask)`, for each bit |
| `simd_any` `simd_all` | a `bool`: whether any bit is 1, and whether every bit is |

For `>` and `>=`, the operands are swapped, as for [numbers](bytecode.md#comparisons).

### Conversions

`simd_signed_to_float`, `simd_unsigned_to_float`, `simd_float_to_signed` and `simd_float_to_unsigned` convert between elements of `i32` and `f32`. The rules are those of the [same instructions](bytecode.md#conversions) for numbers.

### SIMD data

The program gets one more [part](bytecode.md#parts-of-a-program): a list of short rows of bytes. Equal rows have the same number.

- For a `simd_constant`, a row has the 16 or 32 bytes of the value, with the lowest byte of each element first.
- For a `simd_shuffle`, it has one byte for each element of the result: the position.

The text shows them before the functions, after the signatures: `simd data:` with a row such as `0: 00 04 01 05`. In an instruction, the number of the row comes after the operands: `%2 = simd_shuffle i32x4 %0, %1, 0`. The [bytecode file](bytecode-file.md) contains the part too, and the version of the toolset is raised.

### Verification

Next to the types of the operands, the [verifier](bytecode.md#verification) checks that the instruction exists for the elements, that a fixed index is less than the number of elements, and that a row of SIMD data exists, has the right size, and only has positions that exist. A SIMD value must be the only result of a function or a call. A function with a SIMD type in its signature cannot be an external function, or one that the host can call. The same holds for a SIMD type in a signature of a function type for the host.

## From the AST to bytecode

`type_translator` gives one register for a SIMD type, so variables, fields, parameters, results, assignments and compound operators need no change: they `load`, calculate and `store` one register, as for a number. The calculations are in the emitters that exist:

| Emitter | For SIMD |
|---|---|
| `arithmetic_emitter` `bitwise_emitter` `comparison_emitter` | Next to the function for integers and the one for floating point, one for SIMD. `compound_assignment_emitter` uses the same functions. |
| `conversion_emitter` | A number to a SIMD value, and one SIMD type to another |
| `zero_value_emitter` | A `simd_constant` |
| `length_emitter` | The number of elements |
| `expression_emitter` | Calls the new classes for an `array_list` with a SIMD type, a `simd_call`, and a `subscript` of a SIMD value |

Only what numbers do not have is in new classes, in the folder `simd` of `compiler/frontend/emit`.

| Source | Bytecode |
|---|---|
| list with only literals or constants | `simd_constant` |
| list with other values | `simd_constant` with 0 at those places, followed by a `simd_insert` for each one. All values are first evaluated, in order. |
| a number for every element | `simd_constant` if it is a literal or constant with the type of the elements. Otherwise the number is converted to that type, followed by `simd_splat` |
| zero value | `simd_constant` |
| `v[2]` | the value, and `simd_extract` |
| `v[i]` | `check_bounds`. The value is stored in a slot of its own, and the element is loaded from there. |
| `v[2] = x`, `v[i] = x`, `v[i] += x` | as for an element of a [fixed array](structs-and-references.md): `element_emitter` gives the address of the element in `v`, with `check_bounds` if the index is not constant. Then a `store` of the number. |
| `lengthof(v)` | `constant` |
| `simd_load(items, i)` | the checks below, `element_address` and a `load` of the SIMD type |
| `simd_store(items, i, v)` | the same with a `store` |
| `simd_cast` | `simd_reinterpret`, or nothing if the type of the register is the same |
| `v << n` | `n` is extended or truncated to an `i32` first |

- A constant NaN is no `simd_constant`, because its bits differ for each processor.
- Reading an element never uses the address of `v` itself, so `v` can still be in a register. Assigning one does use the address, and the optimizer [removes that again](#elements-in-registers) if the index is a constant.
- For a compound operator or an element as the target, everything in the target is evaluated once, as in [Assignments](translation.md#assignments).
- The bounds of a load or store of `n` elements are checked with `check_bounds` for `i`, and then for `i + n - 1`. The first check makes sure that the addition cannot wrap around. For a constant index, only the second one is needed. A `ptr` has neither.

### Calculating with arrays

`value_assignment_emitter` and `compound_assignment_emitter` call `array_calculation_emitter` if the value is a calculation with arrays. It makes one loop of the complete calculation, with the `element_loop` that also copies and fills arrays:

1. Evaluate the target, and then every operand from left to right: the address and length of an array, or a single value. A `null` is reported here, as for an element.
2. Compare the length of each array with that of the target, with `check` and the error `different_number_of_elements`. Two sizes that are both known need no check.
3. For each index: `load` the element of each array, calculate, and `store` the result.

- The calculation for one element is emitted by `expression_emitter`, as for single values. `array_calculation_emitter` makes a copy of its nodes with the types for one element, and puts the registers of the operands in `known_values` of `function_context`. `expression_emitter` looks there first.
- `first_value_emitter` calls it too, for a fixed array that has no value yet.
- No index is checked in the loop, because step 2 is enough.
- The same array is loaded once in each pass, if it is the same variable and no operand between them can change that variable, as a call can. The optimizer does that for others where it can.
- `target = other;` without a calculation stays a [copy of an array](objects-and-ownership.md#copying-arrays).

```shade
func scale(simd128<f32>[] items, f32 factor) {
    items *= factor;
}
```

The loop, after the optimizer. It does the rounds that are left after the ones that are put [together](../optimizer.md#rounds-together):

```text
  block 1 (%4: i64):
    %5 = less_unsigned i64 %4, %1
    branch %5, block 2, block 3

  block 2:
    %6 = element_address %0, %4, 16
    %7 = load f32x4 %6, 0
    %8 = simd_float_multiply f32x4 %7, %3
    store f32x4 %6, 0, %8
    %9 = constant i64 1
    %10 = add i64 %4, %9
    jump block 1(%10)
```

`%3` is the `simd_splat` of the factor, which is made once before the loop.

## Optimizer

The passes treat the new instructions as every other one without an effect. The differences:

| Pass | For SIMD |
|---|---|
| [Variables in registers](../optimizer.md#2-variables-in-registers) | A part of a slot can have a SIMD type. Without a `store`, it gets a `simd_constant` of 0. An element can be assigned, see [below](#elements-in-registers). |
| [Known values](../optimizer.md#3-known-values-and-branches) | Nothing is calculated. `simd_splat` of a constant becomes a `simd_constant`. `simd_reinterpret` of a `simd_reinterpret` becomes one. |
| [Values chosen without a branch](../optimizer.md#values-chosen-without-a-branch) | The `branch` stays if a value that is chosen has a SIMD type. |
| `unused_data_remover` | Rows of SIMD data that nothing uses are removed. |
| [Equal calculations](../optimizer.md#4-equal-calculations-and-checks) | No change. The fixed number is a part of the comparison. |

A small function with SIMD parameters is usually put at the place of its call, which also removes the cost of passing them.

### Elements in registers

For `v[2] = x`, the emitter makes a `store` of a number inside the slot of `v`. That overlaps the part with the complete value, for which a slot normally stays. The pass [Variables in registers](../optimizer.md#2-variables-in-registers) accepts this overlap if the smaller use is exactly one element: its type is that of the elements, and its distance from the start of the value is a multiple of their size.

| On the stack | In a register |
|---|---|
| `store` of an element | `simd_insert` in the current value of `v`. The result is the new value. |
| `load` of an element, as for `v[2] += x` | `simd_extract` from the current value of `v` |

- The element is no part of its own. `slot_uses` gives the part with the complete value, and `slot_remover` replaces the instruction in its own place, so the number of instructions stays the same.
- A `store` of an element both reads and writes the part. `joined_parts` must count it as a read too, because the other elements keep their value.
- The slot stays if the index is not a constant, or if something else can reach it, as for every other variable. The `store` of the element then stays too, because one small `store` is faster than replacing the complete value in memory.
- In a debug build, `v` is on the stack, as every variable is.

## Backend

`simd_lowering` has one operation of the machine layer for each instruction. A `simd_constant`, and a constant number of positions of a shift, are [known values](backend.md#known-values).

- A register for a SIMD type can be [used again](backend.md#using-a-register-again) for every SIMD type of the same size.
- A parameter of 256 bits counts as two for the 31 [parameters](machine-layer.md#functions-and-calls) that are passed directly, on every processor.
- Registers that do not fit in the processor are on the stack, and the [128 KiB](limits.md#stack) that are kept free for that are not enough for many values of 32 bytes. `get_stack_size` of `bytecode_size` therefore adds the room for SIMD registers: those that are used in more than one block, and the largest number that exists at the same time within one block. The result is the same on every platform, and it counts for every limit that uses `get_stack_size`. `simd_usage` calculates it, and also tells whether a program uses SIMD at all.
- C++ cannot call a function with a SIMD type in its signature, so there is no [small function](backend.md#calls-from-c) for such a signature.

## Machine layer

### Registers and processors

`machine_type` gets `simd128` and `simd256`. An operation receives the kind of elements separately, as a `simd_element`. The operations are in `simd_operations`, and its parts in files of their own where an operation takes several steps.

| | x64 | ARM64 |
|---|---|---|
| `simd128` | one `xmm` register | one `v` register |
| `simd256` | one `ymm` register | two `v` registers. Most operations are done for both halves. |

On ARM64, all instructions belong to those that every processor has. On x64, there are two requirements:

| Program | Needs | Load error |
|---|---|---|
| every program | AVX | ``Shade needs a processor with AVX.`` |
| a program that contains a SIMD type | AVX2, for the calculations with integers and with 256 bits | ``The program uses SIMD, which needs a processor with AVX2.`` |

`processor_features` tells for both whether the processor and the operating system support it, with `CpuInfo` of `asmjit`. On ARM64, both are always supported. `program_checker` asks it while loading. Without AVX, only the first error is given.

### Instructions of AVX on x64

The older instructions for floating-point numbers, those of SSE, are slow on many processors while the upper half of a `ymm` register is in use. Each of them also exists in a newer form of AVX without that problem, such as `vaddsd` for `addsd`.

- Every program only uses the newer form, for all SIMD and floating-point operations, also if it has no SIMD type. A `simd128` is in an `xmm` register, but its instructions are `vaddps` and not `addps`. AVX is enough for the floating-point operations, and for the `load` and `store` of a `simd128`. `machine_code` therefore does not have to know whether a program uses SIMD.
- `float_instruction_set` has the instructions for `f32` and `f64` next to each other, and the code of an operation asks it for the right one.
- `asmjit` gets `set_avx_enabled` for each function, so that its own copies use the newer form too.
- Code of C can use the older form. No upper half may therefore be in use at a call or a return, unless it contains an argument or the result. `upper_half_pass` places a `vzeroupper` in front of each other call and return, in every function that uses a `ymm` register. A function without one then never has to do this, also not before it calls C. The pass runs after the registers have been chosen, so that no value is in an upper half then. `enter` does the same when it returns to C++, because `leave` can come from any function.
- `simd_preparation` prepares `asmjit` for this. For ARM64, it does nothing.

### Operations

"One" means one instruction, or one for each half on ARM64.

| Operation | x64 | ARM64 |
|---|---|---|
| `load` `store` | `vmovups`, which accepts every address | `ldr` `str`, two of them for 256 bits. `ldp` and `stp` do not reach far enough in a [large stack frame](machine-layer.md#large-stack-frames). |
| add, subtract, multiply, and the bitwise operations | one. `not` is an `xor` with all bits set. | one |
| `negate` for integers | 0 minus the value | one |
| shifts by a constant | one | one. 0 positions is a copy. |
| other shifts | the number is limited with `and`, and copied with `vmovd` | the number is limited with `and`, negated for a shift to the right, and copied to each element for `sshl` or `ushl` |
| smallest, largest and absolute value of integers | one | one |
| floating point: add, subtract, multiply, divide, square root | one | one |
| floating point: negate, absolute value | `vxorps` `vandps` with a constant | one |
| `float_min` `float_max` | `vminps` `vmaxps`, which already give the second value for NaN and two zeros | `fcmgt` and `bsl`, because `fmin` gives NaN |
| round, floor, ceiling, truncate | `vroundps` | `frintn` `frintm` `frintp` `frintz` |
| `equal` | one | one |
| `not_equal` for integers | `equal` and `not` | `cmeq` and `mvn` |
| `less_signed` | `vpcmpgt`, swapped | `cmgt`, swapped |
| `less_equal_signed` | `vpcmpgt` and `not` | `cmge`, swapped |
| `less_equal_unsigned`, `less_unsigned` | `vpminu` and `vpcmpeq`; for `less`, the opposite with swapped operands | `cmhs` `cmhi`, swapped |
| comparisons of floating point | `vcmpps` with the kind of comparison | `fcmeq` `fcmgt` `fcmge`, and `mvn` for `not_equal` |
| `select` | `vpand` `vpandn` `vpor` | `bsl` |
| `any` `all` | `vptest` | `umaxv` `uminv` over elements of 32 bits, and a comparison |
| `splat` | `vpbroadcast` | `dup` |
| `extract` `insert` | `vpextr` `vpinsr`, and for the upper half of 256 bits also `vextracti128` and `vinserti128` | `umov` or `dup`, and `ins` |
| `signed_to_float` | one | one |
| `unsigned_to_float` | both halves of 16 bits separately, with one rounding at the end | one |
| `float_to_signed` | `vcvtps2dq`, and then the largest value where the number is too large, and 0 for NaN | `fcvtns` |
| `float_to_unsigned` | in two ranges, below and from 2³¹, with the limits and NaN as above | `fcvtnu` |
| `sum` of integers | the upper half is added to the lower one until one element is left. `vpsadbw` for 8 bits. | `addv`, or `addp` for 64 bits |
| `float_sum` | `vhaddps` | `faddp` |

Names with `ps` are those for `f32`. The ones for `f64` end in `pd`.

### Shuffling

`simd_shuffle` chooses the code by the positions. `shuffle_pattern`, which is the same for both processors, recognises the special cases. The machine layer uses the first one that fits:

| Positions | x64 | ARM64 |
|---|---|---|
| the value itself | a copy | a copy |
| the same element everywhere | `vpbroadcast`, for element 0 | `dup` |
| two values: the lower or upper elements in turn | `vpunpckl` `vpunpckh`, for 128 bits | `zip1` `zip2`, for 128 bits |
| one value, elements of at least 32 bits | `vpshufd`, or `vpermd` for 256 bits | as everything else |
| everything else | `vpshufb` for each value, and for 256 bits also for each value with its halves swapped, joined with `vpor` | for each half of the result: `tbl` for the first register that it needs, and `tbx` for the others, of which there are 3 at most |

- If the first element comes from the second value, the two values are swapped first. Positions in only the second value, or in turn from the second and the first one, are then special cases too.
- `vpshufb` is left out for a value or half of which no byte is needed. On ARM64, a half of the result that is equal to a register is only a copy.
- `tbl` can also read several registers in one instruction, but they must follow each other. The `Compiler` of `asmjit` does not take care of that, and does not report it either. `tbx` keeps every byte of which the position does not fit in its register, so the positions are in memory once, and 16 is subtracted from them for each next register.

### Constants in memory

Large constants, such as the value of a `simd_constant` or the positions for `tbl` and `vpshufb`, are in memory that belongs to the code. `vector_constants` keeps each different value once, also if a value of 32 bytes has two equal halves of 16 bytes, and its address is known before the code is made. The code puts the address in a register, because neither processor can always reach it directly. A value with only zeros or only ones needs no memory.

### Calls

The functions of Shade keep using the [rules of C](machine-layer.md#functions-and-calls) of each platform, which `asmjit` applies:

| | Windows on x64 | macOS on ARM64 |
|---|---|---|
| parameter | the address of a copy on the stack of the caller | in `v` registers: one, or two for 256 bits. On the stack at a multiple of 16 if there are no registers left. |
| result | in `xmm0` or `ymm0` | in `v0`, or `v0` and `v1` |

- A called function only keeps the lowest 128 bits of a register on Windows, and the lowest 64 bits on ARM64. `asmjit` knows this, and stores larger values around the call.
- `asmjit` wants a value of 32 bytes on the stack at a multiple of 32, and would change the stack pointer at the start of each function for that. Every `simd256` register therefore gets an alignment of 16. `asmjit` still copies it with `vmovaps`, which stops the program at any other address. `unaligned_copy_pass` replaces these by `vmovups` after the registers have been chosen.
- For Windows, the machine layer makes the copy of a parameter itself and passes its address as an `i64`, because `asmjit` would align that copy to 32 as well. All calls in a function share one slot for these copies, `simd_arguments`, which the [check of the stack](machine-layer.md#check-of-the-stack) counts.
- `asmjit` puts a parameter on the stack directly after the previous one. An instruction of ARM64 cannot reach every place that is not a multiple of 16. The machine layer therefore moves each SIMD parameter to a multiple of 16, as the rules of C want, and the ones after it along with it.
- A function of the machine layer has at most two results, and on ARM64 a `simd256` takes both.

## Memory

The largest alignment of a type becomes 16. This changes:

| Where | Change |
|---|---|
| `limits::maximum_alignment` | 16. A new `maximum_external_alignment` stays 8, for the structs that are passed to C and for the [callables of the host](../../runtime/external-functions.md#creating-a-function), because the 40 bytes in front of those are not a multiple of 16. |
| [Blocks](../../runtime/memory.md#blocks) | The header takes 48 bytes in a debug build. `malloc` gives a multiple of 16 on every supported platform, which a `static_assert` checks. |
| [Variables of modules](../../runtime/memory.md#static-memory) | No change: their memory already has the largest alignment that a variable needs |
| [Loading](../../runtime/loading-and-running.md#loading) | Accepts an alignment of at most 16 |
| Stack | No change: the stack pointer is a multiple of 16 |

## Host

A function with a SIMD type in its signature is not in the list of functions for the host. Neither is a struct that contains one, or a function type with one. `find_function` therefore finds nothing, and registering such a struct gives *Type is unknown*. A constructor with a SIMD type in a parameter is left out of the description of its struct, so the host can only use the other ones.

## Classes

| Folder | Class | Responsibility |
|---|---|---|
| `shared/bytecode` | `simd_shape`, `simd_data` | The properties of the types, and the rows of bytes |
| | `simd_usage` | Whether a function or program uses SIMD, and the room that its registers can need on the stack |
| `shared/bytecode/instructions` | `simd_instructions` | The domain |
| `compiler/frontend/emit/simd` | `simd_list_emitter` | Lists, and a constant number for every element |
| | `simd_element_emitter` | `v[i]` as a value |
| | `simd_call_emitter` | The functions |
| | `simd_memory_emitter` | `simd_load` and `simd_store` |
| | `array_calculation_emitter` | The loop for arrays |
| `compiler/frontend/optimize/values` | `simd_simplifier` | `simd_splat` of a constant, and `simd_reinterpret` of another one |
| `compiler/backend/targets/native/lowering` | `simd_lowering` | The instructions |
| `compiler/backend/targets/native/machine` | `simd_operations`, `simd_element`, `simd_preparation`, `shuffle_pattern`, `vector_constants`, `processor_features` | As described above |
| `.../machine/x64` | `simd_to_integer`, `simd_to_float`, `simd_sum`, `simd_shuffle`, `float_instruction_set`, `element_instructions`, `upper_half_pass`, `unaligned_copy_pass` | What takes several steps on x64 |
| `.../machine/arm64` | `simd_shuffle`, `vector_elements`, `register_pair` | The same for ARM64, and the two registers of a `simd256` |

## Limits

The [size of the code](limits.md#size-of-a-function-and-a-program) for one instruction or operand can be at most 32 bytes. If one needs more, `bytecode_size` counts it as more. That is only the case for a `simd_shuffle` of 256 bits: on ARM64, it can need 160 bytes if both values, the result and the positions are far away on the stack. It counts as 6 instead of 3, also for one value.

These were measured on ARM64 on 2027-01-01, in functions with large stack slots and more values than there are registers. They have a size of about 4,000, because the code for each instruction does not depend on the size of the function:

| Function with only | Bytes for each one |
|---|---|
| jumps that pass values of 256 bits | 24 |
| jumps that pass constants of 256 bits | 22 |
| `simd_shuffle` of an `i8x32` | 22 |
| `simd_float_min` of an `f32x8` | 18 |
| `simd_shuffle` of an `i8x16` | 12 |
| `simd_select` of an `i32x8` | 12 |
| `simd_sum` of 256 bits, followed by a `simd_splat` | 6 |

## Order of building

Each step is complete with its tests, for both processors, before the next one starts.

1. **Alignment of 16** everywhere. Nothing else changes.
2. **Machine layer, the uncertain parts:** both types of registers, `load`, `store`, `splat`, adding, parameters, results, values that do not fit in registers, calls in between, and the instructions of AVX on x64. If `asmjit` does not do what is described in [Calls](#calls), the design changes here.
3. **Machine layer, the rest** of the operations.
4. **Bytecode and lowering:** the types, the domain, the SIMD data, the verifier, the printer, the file, and the check while loading.
5. **Parser and type checker** for single values.
6. **Emitter** for single values, and the optimizer. Complete programs now run.
7. **Calculations with arrays.**
8. **Benchmarks, the extension for the editor, and `large_program`.**

## Tests

| Folder | Tests |
|---|---|
| `tests/backend/machine` | Each operation for each type of elements and both sizes, compared with a calculation in C++ for each element. Always with the smallest and largest numbers, NaN, infinity, -0 and values halfway between two integers. Every position for a shuffle, and random ones. More values than there are registers, also around a call. |
| `tests/bytecode` | The types, the text, the file, and each mistake that the verifier finds |
| `tests/emit` | The bytecode of each row in [From the AST to bytecode](#from-the-ast-to-bytecode), and of a calculation with arrays |
| `tests/optimize` | A variable of which elements are read, or assigned with a constant index, is in a register. Also if the assignment is in a loop, in one of two branches, a compound operator, or in code that never runs, and for the first and last element of each type. The slot stays for an index that is not a constant, and for a variable with a `ref` to it. `? :` with SIMD values keeps its `branch`. |
| `tests/runtime` | Alignment of blocks in both builds. Both load errors, with a `processor_features` that the test itself makes: without AVX, and with AVX but without AVX2, each for a program with and without a SIMD type. |
| `tests/programs` | Complete programs, in a debug and a release build: each operator and function, loading and storing at every place around the bounds, arrays with 0, 1 and many elements, arrays with different numbers of elements, and a target that is also an operand |

The [benchmarks](../benchmarks.md) compare a loop over numbers with the same loop over `simd128` and `simd256`, and a calculation with arrays.
