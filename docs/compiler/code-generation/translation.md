# Translation

This document describes which [bytecode](bytecode.md) each part of the language becomes. The classes that do this are in [Organisation of the code](code-organisation.md#from-the-ast-to-bytecode).

## Order of building

Each part goes through all subsystems: the bytecode, the backend and the runtime. The next one starts when programs with this part run correctly.

| # | Part | Needs from the runtime |
|---|---|---|
| 1 | functions, numbers, `bool`, local variables, variables of modules, `if`, loops, `exit` | loading, running, runtime errors |
| 2 | external functions of the host and of C, with numbers | registering functions, loading libraries |
| 3 | enums, structs, fixed arrays, `ref` and `ptr` | |
| 4 | `new`, destructors, moves and dynamic arrays | the [memory manager](../../runtime/memory.md) |
| 5 | strings | the functions for text |
| 6 | function values and lambdas | function values of the host |

Part 1 is described here, part 2 in [External functions](external-functions.md), part 3 in [Structs, arrays and references](structs-and-references.md), part 4 in [Objects and ownership](objects-and-ownership.md), part 5 in [Strings](strings.md), and part 6 in [Functions as values](functions-as-values.md). [SIMD](simd.md) is described separately. Until a part has been built, code that needs them gives a `compiler_exception` in the emitter, which says what is not supported yet.

## Which functions

Every function with a body is emitted, also if it is never called. In a debug build, the [host](../../runtime/host-interface.md#calling-shade) can call all of them. In a release build, the optimizer removes the [functions without a use](../optimizer.md#7-functions-without-a-use). Templates are skipped. An instance of a generic function is emitted if its body has been parsed.

## Variables

- Each parameter and each local variable has its own stack slot, with the size and alignment of its type. At the start of the function, each parameter is stored in its slot.
- A variable in the body of a loop has one slot for all passes. Its declaration stores a value again in each pass.
- A variable without an initial value gets its [zero value](../../language/variables.md#zero-value) at its declaration.
- A variable of a module is in [static memory](../../language/variables.md#where-a-variable-is-stored): the memory for module variables, which starts with zeros. One that is declared in a block of a module-level statement is only visible there, and has a slot in the start function.
- A use of a [constant](../parser/constants.md#what-is-stored) becomes its value, and does not read the variable. The variable still has a place, because a reference can refer to it. If a function refers to a constant of a module, the start function writes its value there before the first statement, because the function can run before the declaration.

## Expressions

The operands are emitted from left to right, and each one is read at that moment. In `i + i++`, the first `i` is therefore the old value.

| Expression | Bytecode |
|---|---|
| literal | `constant` with the type of the node |
| variable | the address of its place, and a `load` |
| `+` `-` `*` | `add` `subtract` `multiply`, or those for floating point |
| `/` `%` with integers | `check_divisor`, and then the instruction for signed or unsigned |
| `/` `%` with floating-point numbers | `float_divide` `float_remainder` |
| `-a` | `negate` or `float_negate` |
| `&` `\|` `^` `~` | the bitwise instruction |
| `<<` `>>` | The number of positions is first extended or truncated to the type of the left operand. This keeps the lowest bits, which are the only ones that count. `>>` depends on the sign of the left operand. |
| comparisons | the instruction for signed, unsigned or floating point. For `>` and `>=`, the registers are swapped after both operands are emitted, so the order of evaluation stays the same. Two `bool`s are extended to an `i32` for `<` `>` `<=` `>=`. |
| `!a` | `logical_not` |
| `a && b` | `branch` on `a`: to a block that emits `b` and jumps to the end with its value, or directly to the end with `false`. The end has one parameter. |
| `a \|\| b` | the same, with `true` if `a` is true |
| `c ? a : b` | `branch` to a block for each value. Both jump to the end with their value. In a release build, the optimizer can make a [`select`](../optimizer.md#values-chosen-without-a-branch) of this. |
| `++` `--` | the address of the target once, `load`, `add` or `subtract` with 1, `store`. The value is the old or the new one. |
| `sizeof` | `constant` |

### Conversions

The AST contains a `conversion` node for each one, so only the types of the value and of the node count.

| From | To | Bytecode |
|---|---|---|
| integer | larger integer | `extend_signed` or `extend_unsigned`, by the sign of the *original* type |
| integer | smaller integer | `truncate` |
| integer | integer of the same size | nothing |
| integer | floating point | `signed_to_float` or `unsigned_to_float` |
| floating point | integer | `float_to_signed` or `float_to_unsigned`, by the sign of the new type |
| `f32` `f64` | the other one | `float_extend` or `float_truncate` |
| number | `bool` | `not_equal` or `float_not_equal` with 0 |
| `bool` | integer | `extend_unsigned` |
| `bool` | floating point | `extend_unsigned` to an `i32`, and then `signed_to_float` |

Those from and to a `char` are in [Characters](strings.md#characters).

## Assignments

1. Emit the address of the target.
2. For a compound operator: `load` the target, and convert it to the type of the calculation.
3. Emit the value.
4. For a compound operator: calculate, and convert the result to the type of the target.
5. `store` the result.

The address is emitted once, so a call in the target also runs once. This is the [order of the language](../../language/expressions.md#order-of-evaluation).

## Statements

A statement after a `return`, `exit`, `break` or `continue` in the same block can never run, and is not emitted.

### if

Each condition ends with a `branch` to its body, or to the next condition or `else`. Each body ends with a `jump` to a common end. If no body reaches that end, it is not made, and the statements after it are not emitted.

### Loops

| Block | `while` | `for` |
|---|---|---|
| before | | the initializer |
| condition | `branch` to the body or the end | the same |
| body | ends with a `jump` to the condition | ends with a `jump` to the update |
| update | | the update, and a `jump` to the condition |
| end | the code after the loop | the same |

- `break` jumps to the end. `continue` jumps to the condition of a `while`, or to the update of a `for`.
- The update of a `for` is always emitted, also if the body never reaches it.
- `while (true)` jumps from the condition to the body. Without a `break`, the end is not made, as in the [code analysis](../code-analysis.md#loops).

### return and exit

- `return` emits its value and ends the function with it. A function without a return type also gets a `return` at its end, if that can be reached.
- `exit` emits its code, or a `constant` 0, and becomes the instruction `exit`.

## Calls

The arguments are emitted from left to right, followed by a `call`. For an argument that is left out, the default value of the parameter is emitted at the place of the call.

## Start of the program

The start function contains the module-level statements of all modules, in the [order of the language](../../language/modules.md#program-start). It then calls `main`, if there is one, and returns. That call is not in the source, so its position is line 0.

## Example

```shade
func sum(i32 n) -> i32 {
    i32 total = 0;

    while (n > 0) {
        total += n;
        n--;
    }

    return total;
}
```

```text
function 0 "sum" (i32) -> i32
  slot 0: size 4, alignment 4
  slot 1: size 4, alignment 4

  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 1
    %3 = constant i32 0
    store i32 %2, 0, %3
    jump block 1

  block 1:
    %4 = slot_address 0
    %5 = load i32 %4, 0
    %6 = constant i32 0
    %7 = less_signed i32 %6, %5
    branch %7, block 2, block 3

  block 2:
    %8 = slot_address 1
    %9 = load i32 %8, 0
    %10 = slot_address 0
    %11 = load i32 %10, 0
    %12 = add i32 %9, %11
    store i32 %8, 0, %12
    %13 = slot_address 0
    %14 = load i32 %13, 0
    %15 = constant i32 1
    %16 = subtract i32 %14, %15
    store i32 %13, 0, %16
    jump block 1

  block 3:
    %17 = slot_address 1
    %18 = load i32 %17, 0
    return %18
```

The optimizer later removes the slots, and with them every `load` and `store` here.
