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

A *pass* is one kind of change to a function. The result of the program must be [the same without it](code-generation.md#steps). The only exception is [how deep calls can go](#1-calls-replaced-by-the-function).

### What a program can notice

- **Runtime errors.** The first error stays the same, with the same file and line. A check never moves to a place before another effect, and never to a path that did not have it.
- **Memory.** A `store` keeps its place relative to checks, calls and `exit`, because the host can see that memory after an error. The only exception is a [slot that nothing else can reach](#2-variables-in-registers).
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

The functions are optimized in the order of their calls: a function comes after the ones that it calls. What is put at the place of a call has then been optimized already, so each pass runs once for each function. If functions call each other in a circle, the one with the lowest number comes first.

| # | Pass | Folder in `compiler/frontend/optimize` |
|---|---|---|
| 1 | [Calls replaced by the function](#1-calls-replaced-by-the-function) | `calls` |
| 2 | [Variables in registers](#2-variables-in-registers) | `variables` |
| 3 | [Known values and branches](#3-known-values-and-branches) | `values`, `branches` |
| 4 | [Equal calculations and checks](#4-equal-calculations-and-checks) | `repeated` |
| 5 | [Counting of texts](#5-counting-of-texts) | `texts` |
| 6 | [Code without a use](#6-code-without-a-use) | `unused` |
| 7 | [Functions without a use](#7-functions-without-a-use), once for the program | `unused` |

## Files

**Each optimization has a class of its own, in its own `.cpp` and `.hpp` file.** A pass that consists of several optimizations has a file pair for each of them. No file contains two optimizations, and a new one never goes in the file of another.

| Folder | Class | Responsibility |
|---|---|---|
| | `bytecode_optimizer` | The entry point: runs the passes in their order, and does nothing else |
| | `function_rewriter` | Shared by all passes: replaces registers, and gives the registers, blocks, slots, operands and positions that are left new numbers without gaps |
| | `instruction_effects`, `function_references` | What an instruction does, and which functions something refers to |
| | `register_definitions`, `register_replacements` | The instruction that gives a register, and which register is used instead of another one |
| | `joined_comparison` | Whether the backend can make one operation of a comparison and the `branch` or `select` after it |
| | `instruction_removals`, `added_constants` | Instructions that a pass removes, and constants that it adds |
| `calls` | `call_order` | The order of the functions, and which ones call each other in a circle. `circle_finder` in `shared/utils` finds the circles, because the [code analysis](code-analysis.md#macros-that-call-themselves) needs them too. |
| | `call_replacer` | Puts a function at the place of its call |
| | `code_room`, `remaining_macro_call` | How much code can still be added, and a call of a macro that stays |
| `variables` | `slot_uses` | Whether something else can reach a slot, and its parts |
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
| `texts` | `text_count_remover` | Pairs of "share a text" and "release a text" |
| `unused` | `unused_code_remover` | Instructions and block parameters |
| | `unused_slot_remover` | Slots that nothing reads, with their `store`s |
| | `unused_function_remover` | Functions |
| | `unused_data_remover` | Texts, signatures and rows of [SIMD data](code-generation/simd.md#simd-data) |

The classes in `values` and `repeated` look at one instruction at a time. `value_simplifier` and `repetition_remover` go through the function once and ask each of them, so that separate files do not mean separate walks.

## Passes

### 1. Calls replaced by the function

The instructions of a small function are put at the place of its `call`. This also shows the values of the arguments to the passes after it.

A call is replaced if all of these are true:

- It is a `call`, and the function is not part of a circle of calls.
- The function is small, or this is its only call and it is removed by [pass 7](#7-functions-without-a-use) afterwards.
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

#### Stack of the caller

After a call is replaced, the caller always needs the slots of that function, also if it does not reach the call. A caller that almost fills the 768 KiB of the [stack](code-generation/limits.md#stack) could then never run, while the debug build works. Its slots, with those of all replaced calls, can therefore be at most 512 KiB together. If the caller has more itself, only functions without slots are replaced.

- The limit is lower than 768 KiB, because the program has always used a part of the stack before the first function starts. With 768 KiB, the rule would have no effect. This was measured on ARM64: 330 to 460 bytes are in use at that moment.
- The slots are counted with their alignment by `get_stack_size` of `bytecode_size` in `shared/bytecode`, which the backend uses for its [check of the stack](code-generation/backend.md#stack) too. The 64 bytes and the 4 KiB only count the sizes of the slots.
- A function that is called deep inside other calls can still reach the end of the stack earlier or later than in a debug build, as described above.

#### Macros

A function with [`@macro`](../language/attributes.md#macros) has the property [`is_macro`](code-generation/bytecode.md#functions). Its calls are replaced in the same way, with other limits:

| | Other functions | Macros |
|---|---|---|
| size of the function | `maximum_replacing_function_size`, unless this is its only call | no limit |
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
- The function itself is removed by [pass 7](#7-functions-without-a-use), unless something else still needs it, such as the host.

The code analysis reports a [macro that calls itself](code-analysis.md#macros-that-call-themselves). The bytecode can still have a circle that it does not report, through a lambda that is called where it is written. The macro is then part of a circle of calls, so all its calls stay, as for every other function, with a warning. A destructor makes no circle, because the function that releases a value gets the address of the step function.

### 2. Variables in registers

A slot is removed if nothing else can reach it: every use of its address is, directly or through `offset_address`, the address of a `load` or `store`, or of a `clear_memory` with a constant size. If the address is stored, passed to a call or given to `copy_memory`, the slot stays. So does a slot with an `element_address`, unless its index is a constant.

- The slot is divided into parts, each with one distance and one type. A `ref`, `string` or dynamic array has two parts, and a struct one for each field that is used. If two uses overlap without being the same part, the slot stays. The only exception is an [element of a SIMD value](code-generation/simd.md#elements-in-registers).
- Each part becomes a register. Where several paths with different values join, the block gets a parameter, but only if the value is still read after that. This matters: the backend never [shares the register](code-generation/backend.md#using-a-register-again) of a block parameter.
- A part that is read on a path without a `store` gets 0. Its contents were undefined.

The [flag](code-generation/objects-and-ownership.md#flags) of a moved variable is a slot as well. Pass 3 then removes its `branch` if the value is known.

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
- A `store` in a slot is removed if nothing reads that slot, and nothing else can reach it. This is done first, because the stored value can then be without a use as well.

### 7. Functions without a use

A function stays if it can be reached from one of these, through a `call` or `function_address`:

- the start function and the end function
- every function that the [host can call](../runtime/host-interface.md#calling-shade)
- every function that another part of the [program](code-generation/bytecode.md#parts-of-a-program) refers to, such as a constructor in the description of a struct

The others are removed, and the functions that are left get new numbers. Texts and signatures without a use are removed in the same way. External functions and variables of modules stay, because the host supplies the first and they are both part of what the program declares.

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

The optimizer has no instructions of its own. It needs three things that the bytecode tells it:

- **Which functions are macros.** Each function has the property [`is_macro`](code-generation/bytecode.md#functions).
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

## Order of building

Each step is complete with its tests and a measurement before the next one starts.

1. `bytecode_optimizer`, `function_rewriter`, the changes to the bytecode, the benchmarks, and pass 6.
2. Pass 2, which most of the others need.
3. Pass 3.
4. Pass 4.
5. Pass 1 and 7, which make functions larger and need the others to clean up after them.
6. Pass 5, which finds most of its pairs after pass 1.
7. `select`: first the instruction in the bytecode, then `select` and `select_if` in the machine layer for both processors, then the backend, and then `select_simplifier` and `select_maker` with the measurement.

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

After a change to the optimizer, also run the 60,000 programs of the test that is normally disabled: `--gtest_also_run_disabled_tests --gtest_filter=*random_programs*`. A mistake that they find gets a test of its own for the pass.

The [verifier](code-generation/bytecode.md#verification) runs after each pass, in the tests and in a debug build of the compiler.

## Later

These are not part of the first version. Each one needs a measurement that shows its use, and its own design:

- moving calculations and checks out of a loop, and removing the checks of an index that a loop keeps within its bounds
- dividing a slot that is used by `copy_memory`, so that small structs are in registers as well
- equal `load`s in different blocks
- pairs of text counts in different blocks or around a call
- a division by another constant as a multiplication, which needs a new instruction
- a `select` for choices inside each other
- one instruction for the smallest or largest of two floating-point numbers. x64 has `minsd` and `maxsd`, which give the same as `a < b ? a : b` and `a > b ? a : b`, also for NaN and -0. ARM64 has no instruction with the same result for NaN.
