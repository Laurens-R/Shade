# Optimizer

This document describes step 2 of the [code generation](code-generation.md#steps): from bytecode to better bytecode. For the instructions themselves, see [Bytecode](code-generation/bytecode.md).

## Where code is optimized

Only the bytecode is optimized, before the compiler returns it. The AST is not, and neither is anything in the backend.

| Part | What it may do |
|---|---|
| parser and type checker | Calculate the [constant expressions](parser/constants.md) that the language needs, such as the size of an array. That is a rule of the language, and not an optimization. |
| emitter | Choose a good translation, such as [one request for memory](code-generation/strings.md) for a complete `a + b + c`. It never changes the AST, and never looks back at the bytecode that it has made. |
| optimizer | Everything that can be written as a change from bytecode to bytecode |
| backend | Choose the machine instructions and registers for the bytecode that it gets |

The last two rows are the boundary: **if a change can be expressed in the bytecode, it belongs in the optimizer.** The backend never removes or moves a check, a call or an access to memory, and never puts a function at the place of its call.

What the backend already does is on the right side of this boundary, because the bytecode cannot express it:

- a constant or a distance [inside an instruction](code-generation/backend.md#known-values)
- a comparison and a `branch` or `select` that become [one operation](code-generation/backend.md#blocks)
- [using a register again](code-generation/backend.md#using-a-register-again)
- leaving out a jump to the next block, and blocks without a path to them

It does this in debug and release builds.

### Why not the AST

- The bytecode has basic blocks and registers that get a value once. The AST would first need all of that.
- Checks, flags, step functions and the counting of texts only exist in the bytecode.
- The AST describes the source, for the type checker, the code analysis and the errors.
- With both, each rule about overflow or NaN would exist twice.

If the optimizer needs something that only the AST knows, the emitter writes it in the bytecode, see [Changes to the bytecode](#changes-to-the-bytecode).

## Place in the compiler

All code of the optimizer is in the folder `compiler/frontend/optimize`, as a part of `lib_shade_compiler`.

`compiler` calls it after the emitter and the check of the [limits](code-generation/limits.md#size-of-a-function-and-a-program), if there is no error and it is not a debug build:

```cpp
class bytecode_optimizer {
    public:
        /// The program must be correct. It is still correct afterwards, and does the same. Returns the calls of macros that stayed.
        static std::vector<remaining_macro_call> optimize(bytecode_program &program);
};
```

- It only uses `shared`. It does not know the AST or any other part of the compiler, and the backend does not know the optimizer.
- No other folder contains a pass, or code that only the optimizer needs. In `shared` are the bytecode itself, what others use as well, such as `block_dominance`, and the numbers in [`limits.hpp`](#limits).
- It never reports an error about the source. An overflow or a division by zero that only becomes visible here keeps its behaviour at runtime. Otherwise a release build would refuse a program that a debug build accepts. It only returns the [calls of macros that stay](#macros), for which the compiler gives a warning.
- It is the same for every platform.

## Rules for every pass

A *pass* is one kind of change to a function. The result of the program must be [the same without it](code-generation.md#steps). There are two exceptions: [how deep calls can go](#1-calls-replaced-by-the-function), and [what the host can find and create](#what-the-host-loses).

### What a program can notice

- **Runtime errors.** The first error stays the same, with the same file and line. A check never moves to a place before another effect, and never to a path that did not have it.
- **Memory.** A `store` keeps its place relative to checks, calls and `exit`, because the host can see that memory after an error. The only exception is a [slot that nothing else can reach](#2-variables-in-registers). A `store` that is [overwritten](#stores-that-are-overwritten) before the next check, call or end of the block can be removed, because nobody can see its value.
- **Calls.** The host can do anything in a call, also call Shade again. After it, all memory that can be reached can have changed.
- **Memory of the runtime.** Requests for blocks are not removed, added or moved: the host can [see and limit](../runtime/memory.md#showing-and-limiting-memory) them.
- **Loops without an end.** A loop is not removed because it has no effect. It could run forever.

### What a pass may assume

- A pass only uses what follows from the bytecode. It never concludes that code cannot run because it would otherwise do something that is [not checked](../language/structs.md#using-a-released-object), as C compilers do.
- Two addresses can refer to the same memory, unless it is certain that they do not: they come from two different slots, variables of modules or texts, they are parts of the same address that do not overlap, or one of them comes from a [slot that nothing else can reach](#2-variables-in-registers).
- An element with an index that is not known counts as its complete slot or variable.

### Calculations

- An integer calculation wraps around, as in the [bytecode](code-generation/bytecode.md#integers).
- A floating-point calculation is only done during compilation if the result is not NaN, because the bits of a NaN differ for each processor.
- There are no rules such as `x + 0.0 = x` for floating point. That one is wrong for -0.

### Limits

- A function stays below the [largest size](code-generation/limits.md) after each pass, and so does the program. A pass that would exceed it leaves the function as it is.
- Every number that a pass uses to decide, such as the largest size of a function that is put at the place of its call, is a constant in `shared/limits.hpp`. It is chosen with a measurement. Only the room for the slots of [macros](#macros), `maximum_macro_slots_size`, and the [stack of the caller](#stack-of-the-caller), `maximum_replacing_stack_size`, are not, because they are about the stack and not about speed. A `static_assert` in that file checks that they are smaller than the stack for Shade.
- A comparison that is only used by the `branch` or `select` directly after it stays there. The backend can then make one operation of them.

## Order

The functions are optimized in the order of their calls: a function comes after the ones that it calls. What is put at the place of a call has then been optimized already, so each pass runs once for each function. Only after a [loop with few rounds](#loops-with-few-rounds) is replaced do pass 2 and 3 run a second time. If functions call each other in a circle, the one with the lowest number comes first.

| # | Pass | Folder in `compiler/frontend/optimize` |
|---|---|---|
| 1 | [Calls replaced by the function](#1-calls-replaced-by-the-function) | `calls` |
| 2 | [Variables in registers](#2-variables-in-registers) | `variables` |
| 3 | [Known values and branches](#3-known-values-and-branches) | `values`, `branches` |
| 4 | [Equal calculations and checks](#4-equal-calculations-and-checks) | `repeated` |
| 5 | [Counting of texts](#5-counting-of-texts) | `texts` |
| 6 | [Code without a use](#6-code-without-a-use) | `unused` |
| 7 | [Functions without a use](#7-functions-without-a-use), for the whole program: before pass 1, and again after pass 6 of the last function | `unused` |
| 8 | [Loops](#8-loops), between pass 4 and 5 | `loops` |
| 9 | [Rounds together](#9-rounds-together), once for each function after the last pass 7 | `loops` |

## Files

**Each optimization has a class of its own, in its own `.cpp` and `.hpp` file.** A pass that consists of several optimizations has a file pair for each of them. No file contains two optimizations, and a new one never goes in the file of another.

| Folder | Class | Responsibility |
|---|---|---|
| | `bytecode_optimizer` | The entry point: runs the passes in their order, and does nothing else |
| | `function_rewriter` | Shared by all passes: replaces registers, and gives the registers, blocks, slots, operands and positions that are left new numbers without gaps |
| | `instruction_effects`, `function_references` | What an instruction does, and which functions something refers to |
| | `register_definitions`, `register_replacements` | The instruction that gives a register, and which register is used instead of another one |
| | `memory_places` | Which bytes an instruction reads or writes, and whether two places can overlap. `load_reuser` and `overwritten_store_remover` use it. |
| | `joined_comparison` | Whether the backend can make one operation of a comparison and the `branch` or `select` after it |
| | `instruction_removals`, `added_constants` | Instructions that a pass removes, and constants that it adds |
| | `integer_bits` | Reading the bits of a constant as a number of its type |
| `calls` | `call_order` | The order of the functions, and which ones call each other in a circle. `circle_finder` in `shared/utils` finds the circles, because the [code analysis](code-analysis.md#macros-that-call-themselves) needs them too. |
| | `call_replacer` | Puts a function at the place of its call |
| | `code_room`, `remaining_macro_call` | How much code can still be added, and a call of a macro that stays |
| `variables` | `slot_places` | In which slot an address is and at which distance, also for an element with a constant index, and whether something else can reach a slot. `copied_parts` and `slot_uses` use it. |
| | `divided_slot` | The parts of one slot, without an overlap, and the integers for the bytes between them |
| | `copied_parts` | Which slots are divisible, and the parts of each copy |
| | `copy_divider` | Replaces the copies of structs by a `load` and `store` for each part |
| | `slot_uses` | Which slots can be removed, and their parts |
| | `joined_parts` | The blocks where a part needs a parameter |
| | `slot_remover` | Puts the parts of a slot in registers |
| `values` | `value_simplifier` | Chooses the class for an instruction, and does nothing else |
| | `value_context` | What the classes below know about the function, such as the constants |
| | `constant_calculator` | Calculations with only constants |
| | `neutral_operand_remover` | Calculations that give their own operand, such as `x + 0` |
| | `power_of_two_simplifier` | Multiplications and divisions that become a shift or `bitwise_and` |
| | `address_simplifier` | `offset_address` and `element_address` |
| | `select_simplifier` | A `select` of which the result is known |
| | `known_call_simplifier` | `call_address` of a known function |
| | `simd_simplifier` | `simd_splat` of a constant, and `simd_reinterpret` of another one |
| `branches` | `known_branch_remover` | A `branch` of which the target is known |
| | `jump_shortener` | A target that passes a constant to a block that only does a `branch` on it |
| | `select_maker` | A `branch` that only chooses between values |
| | `incoming_targets` | How many targets each block has |
| | `block_joiner` | Two blocks that become one |
| | `unreachable_block_remover` | Blocks without a path to them |
| `repeated` | `repetition_remover` | Chooses the class for an instruction, and does nothing else |
| | `equal_instructions` | Finds an equal instruction that has always run before |
| | `calculation_reuser` | Equal calculations |
| | `load_reuser` | Equal `load`s, and a `load` after a `store` |
| | `repeated_check_remover` | A check that has already been done |
| | `known_check_remover` | A check that can never fail because of its operands |
| | `compared_check_remover` | A `check_bounds` that a `branch` has already decided |
| `loops` | `loop_structure` | The loops of a function with their blocks, from the inside to the outside, and the block that enters each one |
| | `counted_loops` | The counter, start, limit and step of each counted loop |
| | `address_steps` | How many bytes an address moves for each round. It follows at most `maximum_address_calculations` instructions. `swappable_loops` uses it. |
| | `index_ranges` | The values that an index can have in a counted loop. `counted_check_remover` and `swappable_loops` use it. |
| | `counted_check_remover` | A `check_bounds` that the counter can never fail |
| | `loop_check_mover` | Checks that are only needed before the loop |
| | `swappable_loops` | Whether two loops inside each other can be swapped, and whether that helps |
| | `loop_swapper` | Two loops inside each other that are swapped |
| | `calculation_mover` | Calculations that are only needed once |
| | `round_copier` | A copy of one round. `loop_unroller` and `round_joiner` use it. |
| | `loop_unroller` | A loop that is replaced by its rounds |
| | `round_joiner` | Several rounds with one condition |
| `texts` | `text_count_remover` | Pairs of "share a text" and "release a text" |
| `unused` | `unused_code_remover` | Instructions and block parameters |
| | `overwritten_store_remover` | Writes to memory that is written again before something can read it |
| | `read_places` | Which slots or variables something reads, and the writes to the others. `unused_slot_remover` and `unused_variable_remover` use it. |
| | `unused_slot_remover` | Slots that nothing reads, with their `store`s |
| | `unused_function_remover` | Functions |
| | `needed_parts` | The functions and types that are needed, with one list of those that still have to be visited |
| | `exchanged_types` | The types that the program can still exchange with the host |
| | `unused_variable_remover` | The `store`s of variables of modules that nothing reads |
| | `unused_data_remover` | Variables of modules, texts, signatures, C functions and rows of [SIMD data](code-generation/simd.md#simd-data) |

The classes in `values` and `repeated` look at one instruction at a time. `value_simplifier` and `repetition_remover` go through the function once and ask each of them, so that separate files do not mean separate walks.

## Passes

### 1. Calls replaced by the function

The instructions of a small function are put at the place of its `call`. This also shows the values of the arguments to the passes after it.

A call is replaced if all of these are true:

- It is a `call`, and the function is not part of a circle of calls.
- The function is small: its size is at most `maximum_replacing_function_size`. If this is its only call and [pass 7](#7-functions-without-a-use) removes it afterwards, its size can be up to `maximum_only_call_function_size`. See [Functions with one call](#functions-with-one-call).
- The stack slots that it still has fit in the 64 bytes that the caller may get for all of its replaced calls together. The calls get that room in the order of the code. One without slots needs none, so it can always be replaced. Without this limit, a function with many calls that also calls itself would need the room of all of them each time, also if it does not reach them.
- All slots of the caller together stay within 512 KiB, `maximum_replacing_stack_size`. A function without slots needs none, so it can always be replaced. See [Stack of the caller](#stack-of-the-caller).
- It does not [report at the caller](code-generation/functions-as-values.md#position-of-an-error).
- It is not one of the two functions that [count texts](code-generation/strings.md#sharing-and-releasing), because pass 5 must recognize their calls.

For a function with `@macro`, the rules for the size and the slots are different, see [Macros](#macros).

| In the function | At the place of the call |
|---|---|
| parameters, and the object parameter | the arguments |
| `return` | a `jump` to the code after the call, with the results as arguments |
| slots | new slots of the caller |
| positions of checks and calls | the same file and line |

The [check of the stack](code-generation/backend.md#stack) of that function disappears with the call. A program can therefore get the error for [calls that are too deep](../language/functions.md#calling-a-function) at another depth than in a debug build, or not at all. The same is true when pass [2](#2-variables-in-registers) or [6](#6-code-without-a-use) removes a slot, because the function then needs less of the stack. That is allowed: the depth already [differs for each processor](code-generation/limits.md#stack).

#### Functions with one call

Replacing the only call of a function does not make the program larger, because the function itself disappears. It still has a limit, which is higher than that of other functions:

- **What it gives** does not grow with the function: one call less, and arguments of which the value is known.
- **What it costs** does grow. The caller is optimized again with all of that code, and the backend assigns registers for the complete caller at once. More values are then also in use at the same time.

The size is that of `bytecode_size`, after the function has been optimized itself. It includes the functions that were put in it before. A chain of functions that each have one call is therefore not put together without an end.

`maximum_only_call_function_size` is 1,024. With 2,048, a program with functions of 500 lines takes 18% longer to compile, and no measured program becomes faster.

#### Stack of the caller

After a call is replaced, the caller always needs the slots of that function, also if it does not reach the call. A caller that almost fills the 768 KiB of the [stack](code-generation/limits.md#stack) could then never run, while the debug build works. Its slots, with those of all replaced calls, can therefore be at most 512 KiB together. If the caller has more itself, only functions without slots are replaced.

- The limit is lower than 768 KiB, because the program has always used a part of the stack before the first function starts. With 768 KiB, the rule would have no effect. This was measured on ARM64: 330 to 460 bytes are in use at that moment.
- The slots are counted with their alignment by `get_stack_size` of `bytecode_size` in `shared/bytecode`, which the backend uses for its [check of the stack](code-generation/backend.md#stack) too. The 64 bytes and the 4 KiB only count the sizes of the slots.
- A function that is called deep inside other calls can still reach the end of the stack earlier or later than in a debug build, as described above.

#### Macros

A function with [`@macro`](../language/attributes.md#macros) has the property [`is_macro`](code-generation/bytecode.md#functions). Its calls are replaced in the same way, with other limits:

| | Other functions | Macros |
|---|---|---|
| size of the function | `maximum_replacing_function_size`, or `maximum_only_call_function_size` if this is its only call | no limit |
| slots that all replaced calls add to one caller | 64 bytes, `maximum_replacing_slots_size` | 4 KiB, `maximum_macro_slots_size`. They do not use the room of the other functions. |
| room up to the [largest size](code-generation/limits.md) of the caller and the program | what the macros in the same caller leave | before all other functions, in the order of the code |

- A call of a macro stays if there is no room for its size or its slots. It also stays if all slots of the caller together would be more than the 512 KiB for the [stack of the caller](#stack-of-the-caller). Macros get that room before all other functions too.
- For each call of a macro that stays, the pass returns a `remaining_macro_call`: the `bytecode_position`, the name of the macro and the reason. `compiler` gives it to `log_warning` of `compile_context`, with the position that `source_table` [makes of it](source-loading.md#bytecode). A place in the source is only returned once, also if its code was copied or belongs to several instances. The position has no column, because the bytecode only has the file and the line. A call without a line is not in the source, such as that of a constructor in the function for a zero value that the host uses. It gives no warning.
- The warning is ``This call of the macro `a` was not replaced by its code, because <reason>.``, with one of these reasons:

  | Reason | Text |
  |---|---|
  | the macro is part of a circle of calls | the macro can call itself through a lambda |
  | no room in the caller | the function around it would become too large |
  | no room in the program | the program would become too large |
  | the 4 KiB | the macros in this function would need more than 4096 bytes of the stack |
  | all slots of the caller | the function around it would need more than 524288 bytes of the stack |

- The caller always needs the room of these slots, also on a path that does not reach the call, and at each level if it calls itself. With 4 KiB, a function that calls itself can still go up to 192 levels deep. A macro with more slots, such as a large local array, stays a call.
- The pass adds up the macros of a caller before it replaces the first call. An ordinary function that comes earlier in the code can then not use their room.
- Only a `call` that exists when this pass runs is replaced. One that [pass 3](#3-known-values-and-branches) makes out of a `call_address` stays, because it is a call of a function value in the source. It gives no warning.
- The order of the functions already puts a macro in another macro before that one is copied. If each macro calls the previous one twice, the size doubles at each level, until a limit stops it.
- The function itself is removed by [pass 7](#7-functions-without-a-use), unless something else still needs it, such as its use as a value. A call in a function that is removed before pass 1 gives no warning.

The code analysis reports a [macro that calls itself](code-analysis.md#macros-that-call-themselves). The bytecode can still have a circle that it does not report, through a lambda that is called where it is written. The macro is then part of a circle of calls, so all its calls stay, as for every other function, with a warning. A destructor makes no circle, because the function that releases a value gets the address of the step function.

### 2. Variables in registers

A slot is removed if nothing else can reach it: every use of its address is, directly or through `offset_address`, the address of a `load` or `store`, or of a `clear_memory` with a constant size. If the address is stored, passed to a call or given to a `copy_memory` that is not [divided](#copies-of-structs), the slot stays. So does a slot with an `element_address`, unless its index is a constant.

- The slot is divided into parts, each with one distance and one type. A `ref`, `string` or dynamic array has two parts, and a struct one for each field that is used. If two uses overlap without being the same part, the slot stays. The only exception is an [element of a SIMD value](code-generation/simd.md#elements-in-registers).
- Each part becomes a register. Where several paths with different values join, the block gets a parameter, but only if the value is still read after that. This matters: the backend never [shares the register](code-generation/backend.md#using-a-register-again) of a block parameter.
- A part that is read on a path without a `store` gets 0. Its contents were undefined.

The [flag](code-generation/objects-and-ownership.md#flags) of a moved variable is a slot as well. Pass 3 then removes its `branch` if the value is known.

#### Copies of structs

Almost every use of a struct copies it: `point p = items[i]`, a parameter that is passed by value, and a result. The emitter makes one `copy_memory` of it, which would keep the slots of both sides. The values of the fields then go through memory with each copy, and in a loop, each round waits for the one before it.

`copy_divider` therefore runs first. It replaces a `copy_memory` by a `load` and a `store` for each part of the struct, so that the slots can be removed in the same way as all others. This is known as *scalar replacement of aggregates*. For `point p = items[i]; p.x += 1; items[i] = p;`:

| Bytecode | After `copy_divider` | After pass 2 |
|---|---|---|
| `copy_memory %p, %item, 16` | `%1 = load i64 %item, 0`<br>`%2 = load i64 %item, 8`<br>`store i64 %p, 0, %1`<br>`store i64 %p, 8, %2` | `%1 = load i64 %item, 0`<br>`%2 = load i64 %item, 8` |
| `%3 = load i64 %p, 0`<br>`%4 = add i64 %3, 1`<br>`store i64 %p, 0, %4` | the same | `%4 = add i64 %1, 1` |
| `copy_memory %item, %p, 16` | `%5 = load i64 %p, 0`<br>`%6 = load i64 %p, 8`<br>`store i64 %item, 0, %5`<br>`store i64 %item, 8, %6` | `store i64 %item, 0, %4`<br>`store i64 %item, 8, %2` |

**Which slots.** A slot is *divisible* if it could be removed without its copies: nothing else can reach it, and each `copy_memory` that uses it has a constant size and a place that is completely inside the slot. Everything else is *other memory*: an element of an array, an object, a parameter that is a `ref`, and a slot that stays.

**Which copies.** A `copy_memory` is divided if at least one side is a divisible slot. A copy from other memory to other memory never changes. One of 0 bytes is removed.

**Which parts.** The bytecode does not know the fields of a struct. The parts of a divisible slot are found in this order:

1. Each `load` and `store` in the slot gives a part, with its distance and type. An [element of a SIMD value](code-generation/simd.md#elements-in-registers) is no part of its own if there is a part with the complete value.
2. If a copy has a divisible slot on both sides, each part inside the copied bytes of one side is also a part of the other side. This is repeated until nothing changes, because copies can follow each other.
3. What is left of the copied bytes, such as a field that is never used separately, is filled with integers: `i64`, `i32`, `i16` and `i8`, each time the largest one that fits. They become parts of both sides too. These are never SIMD values, because a program with those [needs another processor](code-generation/simd.md#registers-and-processors).

A part that is never read, such as the bytes between two fields, costs nothing in a register: pass 6 removes its `load`. It is still written if the struct is copied to other memory.

**What stays.** A slot is not divisible after all if one of these is true:

| Rule | Reason |
|---|---|
| Two parts overlap, or have the same place and another type | The slot would stay in any case. |
| A `copy_memory` or `clear_memory` starts or ends inside a part | The same |
| One copy has more than `maximum_copied_parts` parts | Each part needs an instruction and a register. |
| Both sides of one copy are in the same slot | The parts would have to match themselves at another distance. This is rare, because the index of both elements must be a constant. |
| No `load` or `store` uses the slot, or a divisible slot that is connected to it by copies | The struct is only copied, as in a swap. One `copy_memory` is then [faster](code-generation/backend.md#copying-and-clearing-memory) than its parts. |

The slot then counts as other memory, and the parts are determined again without it. Each time, at least one slot drops out, so this always ends. A copy between that slot and another one can still be divided for the other one.

**Order.** All `load`s of a copy come before its first `store`, in the order of their distance. Two places of a `copy_memory` [can overlap](code-generation/backend.md#copying-and-clearing-memory), and this gives the same result. They are at the place of the `copy_memory`, so they stay on the same side of each check and call. They cannot fail, as the copy could not.

**Size.** If the function would become larger than the [largest size](#limits), no copy in it is divided. If `slot_remover` then has no room itself, the slots stay, and the program is still right.

**Effect on other passes.** A function without slots can [always be replaced](#1-calls-replaced-by-the-function). Functions are optimized before the ones that call them, so more calls with structs are now replaced, and the room of 64 bytes for slots is needed less often. A parameter that is passed by value to a function that stays a call is still a slot, because the call gets its address.

A debug build does not change: every struct stays in memory there.

### 3. Known values and branches

| Bytecode | Becomes |
|---|---|
| a calculation, comparison or conversion with only constants | a `constant` |
| `x + 0`, `x * 1`, `x \| 0` and so on, with integers | `x` |
| a multiplication or `divide_unsigned` by a power of two | a shift. A `remainder_unsigned` becomes a `bitwise_and`. |
| `offset_address` of an `offset_address`, or `element_address` with a constant index | one `offset_address` |
| `call_address` with a `function_address` | a `call`. The object is only passed if the function has an [object parameter](code-generation/functions-as-values.md#the-object-parameter). |
| `select` with a constant `bool`, or with the same register twice | that value |
| `branch` with a constant, or with two equal targets | a `jump` |
| a `jump` or `branch` that passes a constant to a block that only does a `branch` on it, as for `if (a && b)` | the same with the right target |
| a `branch` that only chooses between values | a `select`, see [below](#values-chosen-without-a-branch) |
| a block with one `jump` to it, from a block that ends with that `jump` | one block |
| a block without a path to it | nothing |

A division or remainder by a constant 0 is not calculated. The `check_divisor` in front of it always fails, and stays.

#### Values chosen without a branch

A processor guesses which side of a `branch` runs, and loses time if it guessed wrong. If both sides only give a value, `select_maker` lets both values exist, and chooses one with [`select`](code-generation/bytecode.md#choosing-a-value). This is `a > b ? a : b` with two `f64`:

```text
  block 0 (%0: f64, %1: f64):               block 0 (%0: f64, %1: f64):
    %2 = float_less f64 %1, %0                %2 = float_less f64 %1, %0
    branch %2, block 1, block 2               %3 = select f64 %2, %0, %1
                                              return %3
  block 1:
    jump block 3(%0)

  block 2:
    jump block 3(%1)

  block 3 (%3: f64):
    return %3
```

An `if` that only gives a variable another value has the same form after [pass 2](#2-variables-in-registers), so it is replaced as well.

The `branch` is replaced if all of these are true:

- Both sides come together in the same block. A side is either the block itself, or a block in between that only the `branch` continues with, without parameters, that ends with a `jump` to it.
- A block in between only has instructions with the [effect](#changes-to-the-bytecode) `none`. A check, call, `load` or `store` would otherwise also run on the path that did not have it.
- It has no division or remainder, for integers and for floating point. These take longer than a wrong guess.
- No value that is chosen is a [SIMD value](code-generation/simd.md#optimizer), because `select` does not accept it.
- No value that is chosen is a `bool`. `&&` and `||` have the same form, and `jump_shortener` makes better code of them if a condition uses the result.
- The instructions of both sides and the `select`s together are at most `maximum_select_instruction_count` in `shared/limits.hpp`, because all of them always run afterwards. A `constant` does not count, and neither does an instruction that nothing uses anymore. The earlier passes leave such instructions, and pass 6 removes them.
- There is room for it in the [largest size](code-generation/limits.md) of the function and the program.

Then:

- The instructions of both sides are placed directly before the comparison, if only the `branch` uses that. Otherwise they come at the end of the block. The comparison is therefore still directly before the first `select`.
- Each parameter that gets a different register from the two sides gets a `select`. A `ref` or dynamic array consists of two values, so it can need two. A parameter that gets the same register needs none.
- The `branch` becomes a `jump` with the results. `block_joiner` joins the blocks if nothing else continues with the second one.
- The condition is never turned around, so a comparison with NaN chooses the same value as the `branch`.

`select_maker` runs after `jump_shortener`, and before `unreachable_block_remover`, which removes the blocks in between. It does not count targets in blocks without a path to them. For choices inside each other, only the innermost one is replaced. Choices after each other, such as `min(max(a, low), high)`, are all replaced.

What this means for a program:

- **Infinity, NaN and -0** need no rule of their own. `(f64(a > b) * a) + (f64(a <= b) * b)` also chooses without a `branch`, but gives NaN if one of the values is infinite, because `0 * infinity` is NaN. A `select` does not calculate, so `a > b ? a : b` is right for every value.
- It is an optimization, and not a promise of the language. A debug build keeps the `branch`.

### 4. Equal calculations and checks

An instruction that only gives a result is replaced by the result of an equal one that has always run before it: in the same block, or in one that [dominates](code-generation/code-organisation.md#the-bytecode) it. Equal means the same instruction, type, fixed value and operands.

A `load` gets the value of an equal `load`, or of a `store` with the same type to the same place, if that is in the same block and nothing in between can write there.

A check is removed if it can never fail:

| Check | Removed if |
|---|---|
| every check | the same check with the same operands has always run before it. The first one reports the error, so the position does not change. |
| `check_null` | the address comes from a slot, a variable of a module, a text or a function |
| `check_bounds` | the index and length are constants, and the index fits |
| `check_bounds` | it only runs if a `less_unsigned` of the same index and length was true: the `branch` on it dominates the check through its first side, and nothing else continues with that block |
| `check_divisor` | the divisor is a constant other than 0 |
| `check` | the value is the constant `true` |

### 5. Counting of texts

"Share a text" followed by "release a text" with the same register has no effect if the text is not released in between. Both calls are removed if they are in the same block, and only these are between them:

- instructions that are not a call
- calls of the runtime other than `free_block`, `add_released` and `take_step`
- other calls of "share a text"

The text still has the count that it had before the pair, so it exists until after it.

### 6. Code without a use

The pass starts with every instruction that a program can notice, and marks everything that these need. The rest is removed: instructions, block parameters with their arguments, and slots. Two variables of a loop that only need each other are therefore removed as well.

- A `load` without a use is removed, and so is a call of a runtime function that [only reads](#changes-to-the-bytecode).
- A `store` in a slot is removed if nothing reads that slot, and nothing else can reach it. This is done before the rest, because the stored value can then be without a use as well.
- A `store` that is [overwritten](#stores-that-are-overwritten) is removed before both, because its value or a slot that it reads can then be without a use.

#### Stores that are overwritten

A [constructor](code-generation/structs-and-references.md#constructors) first gives every field its default value or zero value, and then runs its body. If the body assigns the field, the first value is often never read:

```shade
@macro
constructor() {
    r = 0;
    g = 0;
    b = 0;
    a = 0;
}
```

If the fields are in a slot that [pass 2](#2-variables-in-registers) removes, nothing is left of this. In all other memory, such as that of an object made with `new`, an element of an array, or a slot that stays because of a `copy_memory`, each field is written twice. The same holds for the constructor itself, if one of its calls is not replaced.

`overwritten_store_remover` removes a write if every byte of it is certainly written again before something can read it. This is known as *dead store elimination*. For this constructor, the result is:

```text
  block 0 (%0: address):
    %1 = constant i8 0
    %2 = offset_address %0, 1
    %3 = offset_address %0, 2
    %4 = offset_address %0, 3
    store i8 %0, 0, %1
    store i8 %2, 0, %1
    store i8 %3, 0, %1
    store i8 %4, 0, %1
    return
```

The values play no part: the first `store` is also removed if the second one writes something else. The emitter keeps writing every field, because this can be expressed as a change to the bytecode, see [Where code is optimized](#where-code-is-optimized).

The class goes through each block from the last instruction to the first. It remembers the *overwritten ranges*: the bytes that are written later in the block, before anything can read them. There are none at the end of a block, also not before a `return`.

| Instruction | What happens |
|---|---|
| `store`, or `clear_memory` with a constant size | It is removed if all its bytes are in an overwritten range. Otherwise, its bytes become one. |
| `copy_memory` with a constant size | The same for the bytes of its target. If it stays, the bytes of its source are then treated as those of a `load`. In this order, it is also right if the two overlap. |
| `clear_memory` or `copy_memory` with another size | It stays, and its target adds nothing. The source of `copy_memory` counts as read, with an unknown size. |
| `load` | The bytes that it can read are not overwritten anymore. |
| a check, a call, or a runtime function that only reads | All ranges are forgotten. |
| everything else | Nothing |

- **Place.** A range has a start, a distance from it and a size. The start is the address that is left after every `offset_address` has been followed back, so it can also be an `element_address` with an unknown index. Two ranges can only be compared if they have the same register as their start.
- **Joining.** Ranges with the same start that touch or overlap become one. A `clear_memory` of a complete struct is therefore removed if a `store` for each field follows. If there are bytes between the fields that nothing writes, it stays.
- **Reading.** A `load` with the same start only takes its own bytes out of a range, so what is left of the range can still be used. A `load` with another start removes the whole range, unless `memory_places` is certain that the two are [in other memory](#what-a-pass-may-assume).
- **Partly overwritten.** A write of which only some bytes are overwritten stays as it is. It is not made smaller.
- **Size.** A write of 0 bytes is removed. A constant size that is so large that the end does not fit in a signed distance of 64 bits counts as one that is not known.
- **Number of ranges.** At most `maximum_overwritten_ranges` in `shared/limits.hpp` are remembered, because each instruction is compared with all of them. If there is no room, the oldest is forgotten. If a `load` divides a range in two, both parts are as old as the range was. That is always safe, because a write then only stays. The first value is 32, as for `maximum_remembered_values`, and a [measurement](#measuring-overwritten-stores) decides.

`memory_places` follows an address back, and decides whether two places can overlap. `load_reuser` uses it too, so that both classes have the same rules.

The order matters. Passes 4 and 5 come first, because they remove a `load`, check or call that would otherwise stand between the two writes. `unused_slot_remover` comes after it, because a removed `copy_memory` can be the only one that read a slot.

What stays:

- **A check or call between the two writes.** In `constructor() { r = next(); }`, the called function could read `r`, and the host can see it if `next` gives an error.
- **A field that must be released**, such as a `string`. Assigning it releases the old value, which is a `load` and a call.
- **Writes in different blocks**, such as a field that is assigned in an `if`. See [Later](#later).

### 7. Functions without a use

Only what the program itself can reach stays. Every other function, method and constructor is removed, also if it is public. Nothing is kept for the host, or for code that could be added later, unless the source asks for it with [`@preserve`](../language/attributes.md#functions-that-stay). There is no option of the compiler for this: a release build always does it, and a debug build never does.

These are needed from the start:

- the start function, which also calls `main`
- the end function
- in a test build, every [test](../runtime/testing.md#a-test-build)
- every function that is [preserved](code-generation/bytecode.md#functions)
- for every struct that is [preserved](code-generation/objects-and-ownership.md#in-the-bytecode): all functions in its description, and what the host needs for the [types](#types-that-are-exchanged) of its fields

From there, everything is needed that a needed function refers to:

| A needed function has | Then this is needed as well |
|---|---|
| a `call` or `function_address` | that function |
| a `call_external` of a function of the host, or of a value of the host | what the host needs for the [types in its declaration](#types-that-are-exchanged) |

The pass runs twice:

1. **Before pass 1.** The other passes then spend no time on code that is removed anyway. It also counts the calls better: a call in a function without a use does not count anymore, so a function more often has only one call, and [pass 1](#1-calls-replaced-by-the-function) can then replace it up to a [higher limit](#functions-with-one-call). That a function is preserved counts as a use, so this does not hold for a preserved function with one call: its code would exist twice. The same holds for the functions that are preserved with it.
2. **After pass 6 of the last function.** Functions of which all calls have been replaced are now without a use. This often includes `main` itself, which then only exists in the start function.

The functions that are left get new numbers. Then everything is removed that only the removed functions used:

- **Lists of the program.** A function for the host, a function type, and the function of a constructor or zero value in the [description of a struct](code-generation/objects-and-ownership.md#in-the-bytecode) are never a reason to keep a function, unless the struct is preserved. They disappear together with it.
- **Texts, signatures and SIMD data** that no instruction refers to.
- **C functions** without a call, and the functions of the runtime for a [value of the host](code-generation/functions-as-values.md#values-that-the-host-makes) that is not exchanged. The runtime then does not search their library anymore. Nobody notices this, because a C function that is never called is [not reported](../language/functions.md#external-functions).

These stay, because they are only data and `load` compares them with the host:

- the declaration of each function with `@external_host`, because a missing one must be [reported, also if it is never called](../language/functions.md#external-functions)
- the path, size and fields of each struct, and the description of each enum

#### Types that are exchanged

A program that calls a function of the host can give it an object, or get one. The host must then be able to release it. Without that, memory would be lost and destructors would not run, in a program that works in a debug build. For these types, the pass therefore keeps what the host needs to release them or to pass them on:

- the step function of a struct, and the functions *release an object* and *release a value*
- the function for a [function type](code-generation/functions-as-values.md#values-that-the-host-makes), and the functions that release a function value

`exchanged_types` finds these types. They are all types in the declarations of:

- the functions of the host, and the values of the host, that a needed function calls
- the functions for the host that are preserved or needed for another reason, because `find_function` can still find those
- the constructors that are needed for another reason, if their struct is exchanged

A preserved struct is always one of them, with the types in its constructors.

It looks at any depth: the elements of an array, what a `ref` or `ptr` refers to, the parameters and result of a function type, and the fields of a struct. A new type can make a new function needed, and the other way around. Both are therefore handled with one list of what still has to be visited, and each is visited once.

Constructors and zero values are not kept for these types, unless the struct is preserved. Without them, the host gets an error before it makes a value, so no memory is lost.

The description of a struct that is not exchanged has no function at all, also if Shade still uses one of them itself. The host can then never create such a struct. Otherwise, it would depend on the other passes whether it can, and it could take an object out of a field that it cannot release.

#### What the host loses

In a release build:

- `find_function` only finds a function that is still there. It can also be gone if Shade does use it, because its calls can have been replaced. A function that the host has to find needs `@preserve`. A function that the program gives to the host as a value also stays, because its name as a value is a `function_address`.
- `create_object`, `create_value` and `create_array` cannot use a constructor or zero value that is gone. For a preserved struct, none is gone. They throw a `std::logic_error`, and never make a value without it.

See [What a release build removes](../runtime/host-interface.md#what-a-release-build-removes).

#### Variables of modules without a use

`unused_variable_remover` removes a variable of a module if nothing reads it, with every `store`, `clear_memory` and `copy_memory` that writes to it. The rule is that of a [slot that nothing reads](#6-code-without-a-use), but for all functions together: every use of its address is, directly or through `offset_address` or `element_address`, the target of such an instruction.

- If its address is stored, returned or given to a call, the variable stays. The host can therefore never see that one is missing.
- A call that calculates the value stays, because it can have other effects. Only storing its result is removed.
- A variable that must be released stays, because the end function reads it.
- A variable that is only changed with its own value, as in `count += 1`, stays too, because that reads it. This does not hold if [pass 4](#4-equal-calculations-and-checks) already knows the old value, because no `load` is left then.
- A variable of which a [state](code-generation/structs-and-references.md#variables-of-modules) is checked keeps that state.

This runs after the second time of the pass above. The functions that it changed then get [pass 6](#6-code-without-a-use) again, because the values can now be without a use. That can remove the last use of a function or of another variable, so the two are repeated until nothing is removed, and at most `maximum_unused_removal_rounds` times, a constant in `shared/limits.hpp`. The first value is 4. Most programs need one round. `unused_data_remover` runs once, after the last one.

### 8. Loops

This pass runs between pass 4 and 5. In a *loop*, a block goes back to an earlier one that [dominates](code-generation/code-organisation.md#the-bytecode) it. That earlier block is the *first block* of the loop, and every block on a path between the two belongs to it. One time through the loop is a *round*. Inner loops come before the loops around them.

The classes run in this order, because each one needs the ones before it:

| # | Class | What it does |
|---|---|---|
| 1 | `counted_check_remover` | Removes a `check_bounds` that the counter can never fail |
| 2 | `loop_check_mover` | Moves a check to before the loop |
| 3 | `loop_swapper` | Swaps two loops inside each other |
| 4 | `calculation_mover` | Moves calculations to before the loop |
| 5 | `loop_unroller` | Replaces a loop with few rounds by its rounds |

What moves to before a loop is put at the end of the only block that enters it. If there are several, or if that block also continues somewhere else, `loop_structure` first puts a new block in between.

#### Counted loops

Most of these classes only change a *counted loop*. All of this must be true:

- One block of the loop goes back to the first block.
- The first block has an integer parameter, the *counter*. The block that goes back passes the counter plus a constant larger than 0, the *step*.
- The first block ends with a `branch` on `less_signed` or `less_unsigned` of the counter and a *limit*. The loop continues if it is true.
- The value with which the counter starts and the limit come from before the loop.
- The counter cannot wrap around: the step is 1, or the start and the limit are constants for which it does not happen.

The number of rounds is therefore known before the first one, and the loop always ends, unless something in a round does not.

#### Checks of an index

`counted_check_remover` removes `check_bounds index, length` if the block is only reached when the condition of the loop was true, and one of these is true:

| Counter | Length |
|---|---|
| starts at a constant of 0 or more, with a constant limit. The index is the counter plus a constant, possibly extended to an `i64`, and always stays from 0 up to the length. | a constant |
| an `i64` that starts at a constant of 0 or more, and is the index itself | the same register as the limit |

The loop can also be further out: in the inner loop of `a[y][x]`, both indexes are checked this way.

A check that directly follows from a comparison needs no loop, so [pass 4](#4-equal-calculations-and-checks) removes it. This is `i < lengthof(a)` with a `u64`, also in an `if`.

#### Checks before the loop

A check of which each operand is a constant or comes from before the loop gives the same result in each round, so it is only needed in the first one. `loop_check_mover` moves it if it is the first thing in the loop that a program can notice. Only instructions that just give a result, and checks that are moved as well, can come before it. The first error then stays the same, and no path gets a check that it did not have.

- This always holds for the first block of the loop, which every entry runs. An example is the `check_null` for `lengthof(a)`.
- It also holds for the block after it, if the condition is certainly true in the first round because the start and the limit are constants.
- Otherwise the loop could have no rounds, and the check stays where it is.

#### Swapped loops

A `T[n][m]` stores its rows after each other. A loop that goes through the rows inside one that goes through the elements takes a large step in memory each time:

```shade
for (i32 x = 0; x < 64; x++) {
    for (i32 y = 0; y < 64; y++) {
        total += a[y][x];           // the next row each time
    }
}
```

`loop_swapper` swaps the counters with their start, limit and step. The inner loop then goes through one row, as if `y` was the outer loop. All of this must be true:

- Both are counted loops, and the start and limit of the inner one come from before the outer one. Nothing uses a counter after its loop.
- The outer loop only contains the inner one and instructions with the [effect](#changes-to-the-bytecode) `none`. Those that the inner loop needs are moved into it.
- No check, call, `exit` or `return` is left in the two, and only their first blocks leave them.
- Each other parameter of the two loops is a sum of integers: every round only replaces it by an `add`, `multiply`, `bitwise_and`, `bitwise_or` or `bitwise_xor` of itself with something else, always the same one, and uses it for nothing else. The order then makes no difference. For **floating point** it does, so these loops stay.
- Each `store` writes another element for each pair of counters. That is certain if the start and limit of both loops are constants, and a complete row is not larger than the distance to the next one.
- Each `store` and every other access to memory are certainly [in other memory](#what-a-pass-may-assume), or use the same address. Two parameters with a `ref` or `T[]` can refer to the same memory, so these loops stay.
- For every `load` and `store`, the step of the inner counter in memory is larger than that of the outer one.

The order in which memory is written changes. Nobody can notice that: without a check, call or end in the loops, the host only sees the memory after both.

#### Calculations before the loop

`calculation_mover` moves an instruction to before the loop if its effect is `none` and all its operands come from before the loop, or are moved too. It can then run although the loop has no rounds, which nobody can notice.

These stay:

- **Integer divisions and remainders**, unless the divisor is a constant other than 0. Otherwise the result is [undefined](code-generation/bytecode.md#division), and the `check_divisor` stays behind.
- **[Known values](code-generation/backend.md#known-values)**, such as an integer `constant` or an `offset_address`, unless something that is moved needs them. The backend makes them again at each use, so moving them gives nothing. A `constant` of floating point does move.
- **A comparison** that only the `branch` or `select` directly after it uses, see [Limits](#limits).
- **Everything in a loop with a call.** The backend saves and loads each value in a register around every call. Whether moving is still faster is [measured](#measuring-loops), and the user decides.
- **More than `maximum_moved_calculations`** for each loop, because each of them needs a register during the complete loop.

#### Loops with few rounds

`loop_unroller` replaces a counted loop by its rounds, one after the other, if:

- the start and the limit are constants, and there are at most `maximum_unrolled_rounds` rounds
- all rounds together are at most `maximum_unrolled_size`, and there is room for them in the [largest size](code-generation/limits.md) of the function and the program
- only its first block leaves the loop. A `break` therefore keeps it, but a `return` or `exit` does not.

In each round, the counter is a `constant`. All effects keep their order, so checks and calls are allowed. The loop certainly ends, so this does not conflict with [loops without an end](#what-a-program-can-notice).

If at least one loop was replaced, `value_simplifier` runs for the function, and then pass 2 and 3 once more. The indexes must be constants before pass 2 can put the elements of a local array in registers. This is the only exception to "each pass runs once for each function", and it never happens twice: the second time, `loop_unroller` does not run.

### 9. Rounds together

This pass runs once for each function, after everything else, when pass 7 has removed the last function. A function that was put at the place of its call would otherwise get this change twice, and would look larger than it is when that is decided.

#### Rounds together

Each round of a small loop also has a comparison, a `branch` and a jump. `round_joiner` puts `joined_round_count` rounds after each other, with one condition:

```text
before:                         after:
  while counter < limit           if there are at least 4 rounds
    round                           while counter < limit - 3 * step
                                      round, round, round, round
                                  while counter < limit
                                    round
```

- It must be a counted loop without another loop, without a call, and with a size of at most `maximum_joined_round_size`. Only its first block may leave it.
- `limit - 3 * step` is calculated once, before the loop. That is only done if the distance from the start to the limit is large enough, so it cannot wrap around.
- The second loop is the original one. It does the rounds that are left, and what comes after the loop does not change.
- Afterwards, `block_joiner` makes one block of the rounds, and `unused_code_remover` removes the comparisons that decided nothing.
- All effects keep their order, so checks are allowed, and a sum of floating-point numbers gives the same result.
- It stays as it is if there is no room in the [largest size](code-generation/limits.md) of the function or the program.

#### Prefetching

An instruction that asks the processor for memory that is needed a few rounds later was built and measured on an Apple M2, and is **not** part of the optimizer. For objects that an array refers to, it made the loop slower, for a few objects and for more than fit in any cache, at each of the distances 4, 8, 16 and 32. For large steps through memory, it made no difference. This processor already does both by itself.

### What stays in a loop

- **A check of an index with a limit that has nothing to do with the array**, such as `i < n`. It can fail halfway, after other effects.
- **A `load`**, such as the length of an array in a field. See [Later](#later).
- **Loops that count down**, or with `<=` or `!=` as their condition. They are not counted loops.

## Example

This is the result for `sum` in [Translation](code-generation/translation.md#example):

```text
function 0 "sum" (i32) -> i32

  block 0 (%0: i32):
    %1 = constant i32 0
    jump block 1(%0, %1)

  block 1 (%2: i32, %3: i32):
    %4 = less_signed i32 %1, %2
    branch %4, block 2, block 3

  block 2:
    %5 = add i32 %3, %2
    %6 = constant i32 1
    %7 = subtract i32 %2, %6
    jump block 1(%7, %5)

  block 3:
    return %3
```

## Changes to the bytecode

The optimizer has no instructions of its own. It needs four things that the bytecode tells it:

- **Which functions are macros.** Each function has the property [`is_macro`](code-generation/bytecode.md#functions).
- **Which functions and structs are preserved.** Each function has the property [`is_preserved`](code-generation/bytecode.md#functions), and so has each [description of a struct](code-generation/objects-and-ownership.md#in-the-bytecode). The emitter has already [passed it on](code-generation/code-organisation.md#preserved-definitions) to everything that they use, because the bytecode does not know which structs a function uses.
- **Which functions count texts.** `bytecode_program` has their numbers, as it has for "release an object". The verifier checks their signatures.
- **What an instruction does.** Each instruction has an `effect` in its [properties](code-generation/code-organisation.md#properties-of-an-instruction):

| `effect` | Instructions |
|---|---|
| `none` | everything that only gives a result |
| `reads_memory` | `load` |
| `writes_memory` | `store` `copy_memory` `clear_memory` |
| `can_fail` | the checks |
| `calls` | the calls |
| `ends_block` | the end of a block |

For `call_runtime`, the effect depends on the function. `runtime_function` therefore has the same property: `reads_memory` for `equal_texts`, `compare_texts`, `get_character`, `get_character_bytes` and `read_character`, and `calls` for the others.

`block_dominance` also gives the closest block that dominates another one, the blocks that continue with a block, and the order of the blocks, which pass 2, 3 and 4 need.

## Measuring

The optimizer makes the program faster, but also takes time before it starts. Fewer instructions make the backend faster, while values that live longer make the choice of registers in `asmjit` slower. Only a measurement shows the sum.

- `optimize_benchmarks` measures the optimizer for each [kind of program](benchmarks.md#kinds-of-programs).
- `compiler_benchmarks` measures from source to a program that can run, with and without the optimizer.
- `emitted_program` gives the bytecode with and without the optimizer, so that `backend_benchmarks` shows what it means for the backend.
- `runtime_benchmarks` measures the [large program](benchmarks.md#the-large-program) and the [repeated programs](benchmarks.md#repeated-programs), with and without the optimizer.

The guideline is that a release build takes at most 15% longer because of the optimizer. This is the time from source to a program that can run, for the mixed program of 50,000 lines. The time that the backend saves counts as well. That program has no macros: the time for the code that they add is a choice of the program.

If it takes much longer, first try to make the optimizer itself faster. See [Guidelines](benchmarks.md#guidelines).

A pass that does not make programs measurably faster is reported to the user, who decides whether it stays. `value_simplifier` and `text_count_remover` stay: the measured programs have little of the code that they work on.

### Measuring `select`

A `select` waits for both values, while a `branch` that is guessed right does not wait for the condition. It is therefore faster if the choice cannot be predicted, and can be slower if it is almost always the same. The [repeated programs](benchmarks.md#repeated-programs) get three programs for this:

- the largest of two numbers without a pattern
- the largest of two numbers where the first is almost always larger
- an `if` with three calculations, the most that `maximum_select_instruction_count` allows

They are measured with and without `select_maker`. If the second one becomes slower, that is reported to the user.

`maximum_select_instruction_count` is 4. An `if` that cannot be predicted is then more than twice as fast. One of which the side almost never runs is about 5% slower, because its calculations now always run. With 8, that is up to 18%.

### Measuring overwritten stores

The [repeated programs](benchmarks.md#repeated-programs) get two programs for this:

- an array of a small struct that gets a new value for each element, from a constructor that assigns every field
- objects with more fields that are made with `new`, from a constructor that assigns every field

They are measured with and without `overwritten_store_remover`. The time from source to a program that can run is measured for the mixed program, with 8, 32 and 128 for `maximum_overwritten_ranges`. It must stay within the 15% above.

The array becomes 6% faster and the objects 1%. The optimizer itself takes 3% to 4% longer for the mixed program. There is no clear difference between 8, 32 and 128, so `maximum_overwritten_ranges` stays 32.

### Measuring removed functions

The size of the bytecode and the time from source to a program that can run are compared with those before this change, for:

- each [kind of program](benchmarks.md#kinds-of-programs). Less code makes the optimizer and the backend faster, but a function that is replaced because it has only one call makes its caller larger, for which the backend needs more time.
- a small program that imports the whole standard library and uses one function of it

The repeated programs show whether the larger functions are also faster.

- The program with the standard library has 1 function instead of 160, and 3 KB of bytecode instead of 38 KB. The large program has 27% fewer functions and 6% less bytecode.
- The release build of the mixed program of 50,000 lines takes 9% to 12% longer because of the optimizer, which is within the 15%.
- Most repeated programs run as fast as before. `small functions` is 8% slower and `points with four fields` 5%, because their loop is now in the start function. For the first one, the number of rounds became a constant that does not fit in a comparison of ARM64, so the backend makes it again [in each round](code-generation/backend.md#known-values). The cause for the second one is not known.

### Measuring copies of structs

The [repeated programs](benchmarks.md#repeated-programs) get three programs for this:

- a sum of points that are passed by value and returned
- an array of structs that are read, changed and written back
- an array of structs with 16 fields of one byte, of which one changes. This is the worst case.

They are measured with and without `copy_divider`, and so are the sorting program, and the benchmarks of `list`, `vec2f`, `quaternion4f` and `matrix4f` in the standard library. The time from source to a program that can run is measured for the mixed program, with 8, 16 and 32 for `maximum_copied_parts`. It must stay within the 15% above.

The times for each element, in ns on ARM64:

| | without | with |
|---|---|---|
| sum of points with two `i64`, by value | 6.3 | 0.63 |
| a struct with two `i64` that is read, changed and written back | 1.10 | 0.63 |
| all of 16 `i32` fields change | 7.5 | 2.8 |
| `mul(a, b)` of `matrix4f` | 6.1 | 4.1 |
| `matrix4f_look_at` | 20.2 | 8.8 |
| one of 16 fields of one byte changes | 0.95 | 1.54 |

- The sum and the changed struct are now as fast as with loose variables.
- Sorting, `list`, `quaternion4f` and the repeated programs that existed before stay the same. Most functions of `vec2f` become up to 10% faster, and `project` and `reject` almost 20%.
- `maximum_copied_parts` is 16. With 8, a struct of 16 `i32` of which all fields change takes 7.6 and not 2.9. With 32, only structs of 32 fields become faster, by about 15%. These two were measured with an experiment before it was built.
- The size of a struct needs no limit of its own: 16 fields of 8 bytes go from 8.5 to 3.6.
- The last row is accepted: it is a rare struct, and the same struct becomes faster if all its fields change, from 4.0 to 2.7.
- The time from source to a program that can run does not change measurably for the mixed program, with each of the three limits. Storing the bytecode of `large_program.shade` takes almost 3% longer.

### Measuring loops

The [repeated programs](benchmarks.md#repeated-programs) get these programs:

- the sum of an array with `i < lengthof(a)`, with `foreach`, and with a constant limit
- a calculation with the same two numbers in each round, in a loop with and without a call
- a local array of 4 numbers, with a loop that fills it and one that reads it
- the sum of a `T[n][m]` by column, for one that fits in the fastest cache and one that does not fit in any
- the sum of a field of objects that are in memory in another order than in the array, for a few objects and for more than fit in any cache

Each class is measured with and without it, and the numbers in `shared/limits.hpp` with these values:

| Limit | Value | Also measured | Result |
|---|---|---|---|
| `maximum_moved_calculations` | 8 | 4, 16 | No difference. |
| `maximum_unrolled_rounds` | 8 | 4, 16 | No difference. |
| `maximum_unrolled_size` | 128 | 64, 256 | With 64, the local array is almost four times slower. 256 makes no difference. |
| `joined_round_count` | 4 | 2, 8 | 2 gains less. 8 is a little faster for larger rounds, but slower for the sum of an array, and twice as large. |
| `maximum_joined_round_size` | 64 | 16, 32, 48, 96, 128 | With 16, no loop qualifies. 32 helps the sums, and 64 also the loops with calculations. More makes no difference. |

Results on an Apple M2, each time without one class and with all others:

- `round_joiner` gives the most: without it, loops over an array, small structs and calculations take 1.2 to 1.9 times as long.
- The rows of a large `T[n][m]` are read by column 7.5 times as fast with `loop_swapper`. `loop_check_mover` is needed for that, because a check that stays prevents swapping.
- A local array of 4 numbers is 4.5 times as fast with `loop_unroller`.
- `calculation_mover` only helps together with `round_joiner`, because the processor otherwise does the calculation beside the rest of the round. A loop with a division then takes 26% less.
- `compared_check_remover` makes no difference in these programs, because `counted_check_remover` removes the same checks of their loops. It is the only one for a check in an `if`.
- In loops with a call, moving calculations makes no difference.

All numbers are in [performance.md](../../agent/performance.md#loops).

- All programs that existed before must stay as fast, also `lambdas` and `small functions`.
- The time from source to a program that can run is measured for the mixed program after each step. The guideline stays 15%. It is not a hard rule: if it is exceeded, that is reported with the measurements, and the user decides whether something changes.

## Order of building

Each step is complete with its tests and a measurement before the next one starts.

1. `bytecode_optimizer`, `function_rewriter`, the changes to the bytecode, the benchmarks, and pass 6.
2. Pass 2, which most of the others need.
3. Pass 3.
4. Pass 4.
5. Pass 1 and 7, which make functions larger and need the others to clean up after them.
6. Pass 5, which finds most of its pairs after pass 1.
7. `select`: first the instruction in the bytecode, then `select` and `select_if` in the machine layer for both processors, then the backend, and then `select_simplifier` and `select_maker` with the measurement.
8. Overwritten stores: first `memory_places`, with `load_reuser` giving the same results as before, and then `overwritten_store_remover` with the measurement.
9. Functions without a use: first `@preserve`, in the parser, in [`preserved_definitions`](code-generation/code-organisation.md#preserved-definitions), and as a property of the function and the struct. Then the changes to the [description of a struct](code-generation/objects-and-ownership.md#in-the-bytecode), its verifier and the errors of the host interface. Then `exchanged_types` and the new rule in `unused_function_remover`, before pass 1 and after pass 6. Then the C functions, and then `unused_variable_remover`. The measurement is last.
10. Copies of structs: first the three programs for the measurement, then `copied_parts`, and then `copy_divider` with the measurement.
11. Checks in loops: first the programs for the measurement, then `compared_check_remover`, `loop_structure`, `counted_loops`, `counted_check_remover` and `loop_check_mover`.
12. `calculation_mover`, with the measurement of loops with a call.
13. `loop_unroller` with the second run of pass 2 and 3, and then `round_joiner`.
14. `address_steps` and `loop_swapper`.
15. Prefetching, only if the measurement shows a gain. It did not, see [Prefetching](#prefetching).

## Tests

| Folder | Tests |
|---|---|
| `tests/optimize` | One file for each class, in the same folders. Bytecode is made with the `function_builder`, and the text of the result is compared. Each pass also has tests for what it must *not* change. |
| `tests/programs` | Every program already runs in a [debug and a release build](../runtime/loading-and-running.md#tests), which must give the same result. That compares each of them with and without the optimizer. |
| `random_programs` in `tests/programs` | Programs that `random_program` makes from a number, so that a failure can be repeated. They record values through the host, and must record the same ones with and without the optimizer, with the same number of blocks in use. A few hundred are part of every test run. |

For [macros](#macros), these tests are needed:

- `call_replacer`: a macro that is too large for an ordinary function and has several calls, one with more than 64 bytes of slots, and one that never returns
- `call_replacer`: a call that stays because of the size of the caller, the size of the program, the 4 KiB, and the slots of the caller. Each with the largest value that still fits.
- `call_replacer`: an ordinary function before a macro does not take its room, and the slots of a macro do not take the 64 bytes
- `call_replacer`: a macro in a circle, and a macro in a macro
- `call_replacer`: an ordinary function and the slots of the caller, with the largest value that still fits, and after a macro that takes a part of that room
- `tests/programs`: a function that almost fills the stack, with a call that it does not reach. If it runs in a debug build, it also runs in a release build.
- `tests/programs`: macros with errors at runtime, `exit`, destructors, texts, a `ref` parameter, generic code, and use as a value and by the host. Also the circle that the code analysis does not report.
- `random_programs`: some of the functions are a macro

For [`select`](#values-chosen-without-a-branch), these tests are needed:

- `tests/bytecode`: `select` as text, in a file, and each mistake that the verifier must find: a condition that is not a `bool`, and values or a result of another type
- `select_maker`: each form of the two sides, two parameters, a parameter that gets the same register, and an instruction in a side with a comparison that something else uses as well
- `select_maker`: what must not change: a side with a check, call, `load`, `store` or division, a `bool`, a side that something else continues with, and one instruction more than the limit. Also the largest function that still fits.
- `select_simplifier`: a constant condition and equal values, also after a call is replaced
- `tests/backend/machine`: `select` and `select_if` for each type of the values with each kind of comparison, for integers and floating point. With NaN on each side, infinity, -0, other values in the undefined bits, and a constant.
- `tests/backend`: a `select` with its comparison directly before it, one further away, and two with the same comparison
- `tests/programs`: the smallest and largest of two numbers for every number type, with the limits of the type, infinity, NaN and -0, `min(max(a, low), high)`, and a `ref`
- `random_programs`: conditional expressions and an `if` that only gives a variable a value

For [overwritten stores](#stores-that-are-overwritten), these tests are needed:

- `memory_places`: the same address, distances after each other, an element with an unknown index, two slots, a slot and a parameter, and a distance before the start
- `overwritten_store_remover`: the constructor above, with equal and with other values, and a field that is written three times
- `overwritten_store_remover`: each combination of `store`, `clear_memory` and `copy_memory` as the first and the second write. Also a `clear_memory` that several `store`s overwrite together, and an element with an unknown index.
- `overwritten_store_remover`: a `load` of another field in between, and a `copy_memory` of which the source and target overlap or are equal
- `overwritten_store_remover`: what must not change: a `load` of the same bytes or a part of them, a `load` through another address, a check, a call, a runtime function that reads, a second write that is smaller, bytes between the fields, a size that is not constant, the same place through two registers with an unknown index, and a second write in another block
- `overwritten_store_remover`: one range more than `maximum_overwritten_ranges`
- `bytecode_optimizer`: a check, `load` or call that an earlier pass removes between the two writes, and a slot that is only read by a `copy_memory` that is removed
- `tests/programs`: constructors that assign all fields, some fields, and a field that uses another one, for a local variable, an element and `new`. Also a runtime error between the two writes, after which the host reads the first value.
- `random_programs`: structs with a constructor that assigns some of its fields, in an array and with `new`

For [functions without a use](#7-functions-without-a-use), these tests are needed:

- `unused_function_remover`: a public function, method, constructor and zero value without a use, functions that only call each other, and a function that is only used by one that is removed. All disappear, with their place in the lists of the program.
- `unused_function_remover`: what must stay: a function that is only used as a value, a destructor of an object that is released, and a lambda
- `unused_function_remover`: a preserved function, `private` function and instance without a use, with everything that they use. Also a preserved macro and a preserved small function of which all calls are replaced.
- `unused_function_remover`: a preserved struct without a use, with two constructors, a method, a destructor and a zero value, and a field with a function type that has another struct as its parameter. The constructors and methods of that one disappear, and its step function stays.
- `call_replacer`: a large preserved function with one call, which stays a call
- `call_replacer`: a function with one call of the largest size that is still replaced, and of one more
- `tests/emit`: `is_preserved` for a function, an instance, and each constructor and method of a preserved struct
- `tests/emit`: `preserved_definitions`, with each row of [its table](code-generation/code-organisation.md#preserved-definitions), and each kind of field, parameter and result: a value, `T[n]`, `T[]`, `ref`, `owned ref`, `ptr` and `ptr ptr`. What is used is one, two and three steps away. Also each way to have an instance, a method and a constructor that is called, a function as a value, a lambda, functions and structs in a circle, an instance of a generic struct next to another one that is not used, and a definition of another file. What uses a preserved definition, a struct that is only in a function type, and everything in a program without `@preserve` are not preserved.
- `tests/runtime`: in a release build, a preserved function and struct that the host uses, with a function, a struct and a `list<T>` that only these use
- `exchanged_types`: a type as a parameter and as a result, in an array, behind a `ref`, in a function type, in a field of a field, and in two structs that refer to each other. Also a function of the host that is declared but not called, which keeps nothing.
- `unused_variable_remover`: a variable that is only written, one that is read in another function, one of which the address is stored or passed to a call, one that must be released, and one that is only used to calculate another one without a use. Also one round more than `maximum_unused_removal_rounds`.
- `unused_data_remover`: a C function with and without a call, and a function of the host without a call, which stays
- `bytecode_optimizer`: a function with two calls of which one is in a function without a use, and a macro that only stays in such a function, which gives no warning
- `tests/runtime`: in a release build, `find_function` for a function that is gone and for a preserved one, each way to create a value of which the constructor or zero value is gone, and a function value that the host keeps and calls after `run`
- `tests/runtime`: in a release build, each way to create a value of a preserved struct that Shade never uses, also in an array and with a destructor
- `tests/runtime`: in a release build, objects with a destructor that go to the host and come from it, as a parameter, a result, in an array and through a function value. The number of blocks that are left is 0, and the same destructors run as in a debug build.

Existing tests in `tests/runtime` and `tests/programs` use `find_function` or create values with a constructor that Shade does not use. The functions that the host finds and the structs that it creates get `@preserve`, so that these tests still run in both builds.

After a change to the optimizer, also run the 60,000 programs of the test that is normally disabled: `--gtest_also_run_disabled_tests --gtest_filter=*random_programs*`. A mistake that they find gets a test of its own for the pass.

The [verifier](code-generation/bytecode.md#verification) runs after each pass, in the tests and in a debug build of the compiler.

For the [copies of structs](#copies-of-structs), these tests are needed:

- `slot_places`: distances that are added, an unknown index, a place outside the slot, and what makes a slot reachable with and without copies
- `divided_slot`: parts next to each other, parts that overlap, elements of a SIMD value, and the integers between parts
- `copied_parts`: a slot with a `load` and a `store`, one that is only used in a part, one with a field that is never used, and one with bytes between its fields. Also a struct in a struct, of which the complete value and one field are copied.
- `copied_parts`: two and three slots that are connected by copies, with a field that only the last one uses, and a circle of copies in a loop
- `copied_parts`: a complete SIMD value, one of which an element is used in another slot, and a program without SIMD types that still has none
- `copied_parts`: each row of the table with what stays. Also that the other slot of such a copy is still divided, and that the one after it is too.
- `copied_parts`: an address that is stored, passed to a call or given to a block, an unknown index, a size that is not a constant, and a copy that ends outside the slot, in code after a check that always fails
- `copied_parts`: `maximum_copied_parts`, and one part more
- `copy_divider`: a copy from and to other memory, between two slots, and of 0 bytes. The order of the `load`s and `store`s, and a copy between two checks.
- `copy_divider`: the largest function that still fits, and one that does not
- `bytecode_optimizer`: `slot_that_is_only_read_by_an_overwritten_copy` needs another program, because the copies of its structs are now divided. The rule that it tests stays: use a struct that is only copied.
- `bytecode_optimizer`: no slot is left for a struct that is read, changed and written back, passed by value to a small function, returned, and given a value on one of two paths
- `tests/programs`: structs with each type of field and with a `bool`, a `ref`, a `string`, an enum and a `T[n]`, which are copied, moved, compared, and passed by value. Also a swap, a copy to itself, a struct that the host sees after an error between two copies, and NaN with other bits than usual, which must stay the same.
- `random_programs`: variables of a struct type that are copied, changed, and read from and written to an array

For [loops](#8-loops) and [rounds together](#9-rounds-together), these tests are needed:

- `loop_structure`: loops inside and after each other, two blocks that go back, several blocks that enter a loop, and a block without a path to it
- `counted_loops`: each condition of the list, with a step of 1 and more, and a limit for which the counter would just wrap around
- `compared_check_remover`: a comparison in a loop and in an `if`. What must not change: the other side of the `branch`, a block that something else continues with too, `less_signed`, and another length.
- `counted_check_remover`: an index that just fits and one that is one too large, with a distance, a start below 0, a smaller type that is extended, and a check after the loop
- `loop_check_mover`: a check in the first block and in the one after it. What must not change: a `store`, call or other check before it, a loop that could have no rounds, and an operand from the loop.
- `loop_swapper`: the example, and each condition of which one is not true. Also a sum of floating-point numbers, two parameters that could overlap, and an array that is read and written at the same element and at another one.
- `calculation_mover`: one and two loops outwards, a division by a constant, by 0 and by a parameter, a floating-point constant, a comparison, a loop with a call, and one more than the limit
- `loop_unroller`: 0 rounds, 1 round, the most that is allowed and one more, a value that is used after the loop, a loop in a loop, a `break`, a `return`, a check that fails in the second round, and the largest function that still fits
- `round_joiner`: 0 rounds up to twice `joined_round_count`, a limit that is the smallest or largest value of its type, a start above the limit, a signed and an unsigned counter, and the largest function that still fits
- `bytecode_optimizer`: no slot is left for a small local array that is filled and read by two loops, and a function that is put at two places has its rounds joined once in each
- `tests/programs`: every kind of loop with a runtime error in the first, a middle and the last round, after which the host reads the memory. Also a `foreach` that replaces its array, and objects that are null or released.
- `random_programs`: loops inside each other with constant and unknown limits, over `T[n]`, `T[n][m]` and `T[]`

## Later

These are not part of the first version. Each one needs a measurement that shows its use, and its own design:

- a constant that does not fit in an instruction, which a loop now makes again in each round, in a register before the loop. This needs a change to the [backend](code-generation/backend.md#known-values).
- moving a `load` out of a loop, such as the length of an array in a field
- dividing loops into blocks that fit in the cache, and joining loops after each other
- counted loops that count down, or have another condition
- small structs in registers as the parameters and results of a call that stays, and the captured variables of a lambda
- equal `load`s in different blocks
- a `store` that is overwritten in every block that follows, and one in a slot that is not read anymore before the function returns
- a `store` of the value that the memory already has
- a `store` that is overwritten after a `load` through an address that is not known, in a slot that [nothing else can reach](#2-variables-in-registers). `memory_places` does not know which slots these are, but `slot_places` does.
- pairs of text counts in different blocks or around a call
- parameters and results of a function that no call needs
- a division by another constant as a multiplication, which needs a new instruction
- a `select` for choices inside each other
- one instruction for the smallest or largest of two floating-point numbers. x64 has `minsd` and `maxsd`, which give the same as `a < b ? a : b` and `a > b ? a : b`, also for NaN and -0. ARM64 has no instruction with the same result for NaN.
