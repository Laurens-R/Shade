# Variables

## Declaration

```shade
i32 count;
i32 total = 10 + 5;
const i32 limit = 100;
var name = "shade";
```

```ebnf
variable_declaration = ( type_expression | "var" ) identifier [ ( "=" | ":=" | "<-" ) expression ] ";" ;
```

- A declaration consists of a [type expression](types/type-expressions.md#type-expressions) and a name, with an optional initial value.
- With `var`, the type follows from the initial value, which is then required. See [Inferred types](types/type-expressions.md#inferred-types).
- `=` gives a value, `:=` gives a `ref`, `ptr` or dynamic array an address, and `<-` moves. These three therefore never get their initial value with `=`. See [Assigning to references](types/references.md#assigning-to-references).
- The name must be a valid [identifier](lexical-structure.md#identifiers).
- A declaration creates one variable: `i32 a, b;` is an error. This also holds for fields.

### Zero value

A variable without an initial value gets the zero value of its type.

| Type | Zero value |
|---|---|
| numbers | `0` |
| `bool` | `false` |
| enum | the first name in the list, whatever its value |
| types that can be [null](types/references.md#null), including `string` and `T[]` | `null` |
| `T[n]` | every element has its zero value |
| [SIMD types](types/simd.md) | every element is `0` |
| struct without a constructor | every field has its default value, or otherwise its zero value |
| struct with a constructor | the result of the constructor that can be called without values; if there is none, an initial value is required |

```shade
i32 count;      // 0
string name;    // null
point p;        // x is 0, y is 5 if that is its default value
```

The name of a type followed by `()` gives its zero value as an expression: `i32()` is 0, `string()` is null and `point()` is a `point` with its default values. The result always has that type, so `i32()` is not a literal that can take another type.

A constructor can be called without values if it has no parameters, or if all of them have a default value. If several can, one is chosen with the rules for [overloading](functions.md#overloading). The compiler calls it at the same places as if `()` was written, so a private constructor can only give a zero value inside its struct.

The elements of a new array get the zero value too: `counter[10]` calls that constructor for every element, and is a compile error if `counter` has constructors, but none that can be called without values.

The elements of an array get their value in order, the first one first, and the fields of a struct in the order of their declaration. They are [released](structs.md#order-of-release) in the reverse order.

### Constants

A `const` variable is a *constant* if its value is known during compilation:

- its type is a number type, `bool`, `char`, `string` or an [enum](types/enums.md#enums), without `ref`, `ptr` or `owned`,
- it has an initial value with `=`, and
- that value is a constant expression: literals, [`sizeof`](expressions.md#size-of-a-type), enum values, explicit [conversions](types/conversions.md#explicit-conversions) of integers to an integer type, `char` or an enum, and of a `char` to an integer type, other constants, and calculations with these.

A constant can be used wherever a constant expression is needed: in the size of a fixed array, in the value of an enum name, and in a default value. Only an integer constant can be a size or an enum value. A constant of a module can be used there wherever it is declared, as a type can. A statement still cannot use a variable of a module before its declaration, see [Program start](modules.md#program-start). A local constant can only be used after its declaration.

```shade
const u64 buffer_size = 4 * 1024;
const string default_name = "shade";

u8[buffer_size] buffer;                         // ok
func open(string name = default_name) { }       // ok
u8[max_count] items;                            // ok: declared below
const i32 max_count = 16;

func f(i32 n) {
    const i32 m = n;                            // not a constant: n is only known at runtime
    u8[m] a;                                    // error
    owned i32[][] b := i32[n][m];               // ok: m rows of new dynamic arrays
}
```

A `const` parameter or field, a `const ref`, and a `const` variable without an initial value are never constants: they get their value at runtime. They can be used as every other variable, but not in a constant expression. A `const` with a generic type, such as `const T x`, is not a constant either.

## Assignment

```shade
total = total + 1;
```

- The target must be a variable or field that already exists. Assigning to an unknown name is an error; it does not declare a variable.
- Assignment is a statement, not a value. An assignment cannot be used inside another expression, so `if (a = 5)` is an error.
- A statement contains at most one assignment, so `a = b = 1;` is an error.
- The target can be a member or an element of an array: `value.x = 1;`, `this.x = 1;` and `items[0] = 1;`.
- The target can contain a call that returns a `ref` or `ptr`, because the value it refers to still exists after the statement: `list.get(0).x = 1;` and `list.get(0) = 1;`. It is an error if the call returns the value itself or an `owned ref`, because that value is released right after the statement.
- `:=` and `<-` cannot have the result of a call or `this` as their target, see [Assigning to references](types/references.md#assigning-to-references).

For the other assignment operators, see [Expressions](expressions.md#assignment-operators).

## Scope

A variable can be declared in:

- a function body
- a module, or the global module
- the header of a `for` or `foreach` statement

See [Name lookup](modules.md#name-lookup) for the order in which names are found.

A local variable is visible from its declaration to the end of its block. A variable in the header of a `for` statement is visible in that statement, and that of a `foreach` only in its body.

Inside a function, a name that is still visible as a parameter or local variable cannot be declared again, also not in an inner block. After the end of the block, the name can be used again.

```shade
func f() {
    i32 a = 1;

    if (true) {
        i32 b = 2;
        i32 a = 3;      // error: a is still visible
    }

    b = 4;              // error: b no longer exists
    i32 b = 5;          // ok
}
```

This also holds for a block of a module-level statement: a variable of the same module that is declared before it cannot be declared again there. A variable of a module around it can.

```shade
i32 a = 1;

if (a) {
    i32 a = 2;          // error: a is still visible
}
```

A variable has no value yet in its own initial value, so using it there is an error. This also holds if a variable with the same name is hidden by it.

```shade
i32 a = a;              // error: a has no value yet
```

A parameter or local variable can have the same name as a field or a module variable, and then hides it. Use [`this`](structs.md#methods) or a [path](modules.md#paths) to reach the hidden one.

## Where a variable is stored

The place of a variable depends on where it is declared, and not on its size or type:

| Variable | Where its value is stored | How long it exists |
|---|---|---|
| local variable or parameter of a function | on the stack | until the end of its block |
| variable in a block of a module-level statement | on the stack | until the end of its block |
| variable of a module | in static memory: one fixed block for all modules together | until the program ends |

A plain value, a struct and an array with a fixed size are stored completely in the variable itself. `box[100] a;` therefore contains 100 elements, and no memory is requested for it. Only `new`, a new dynamic array, such as `box[n]`, a new text, and a [lambda](functions.md#lifetime-of-a-lambda) with an owner request memory on the heap. The `owned ref` or `owned T[]` that owns it is a normal variable, and only contains the address and the size.

The stack is small, so a large fixed array belongs in a module, or must be a dynamic array.

Replacing a value can need a temporary copy, for example because the new value can still use the old one, as in `a = make(a);`. A copy of more than 4 KiB is on the heap, and is released directly after the assignment. If there is no memory left for it, that is a runtime error, and nothing has changed.

**Static memory** is one block with a fixed place for each variable of a module:

- It exists from the moment the program is loaded until the program has been removed completely. Its size is known during compilation, and no variable is added or moved while the program runs.
- It starts with only zeros. The declaration of a variable gives it its value, in the order of the [module-level statements](modules.md#program-start). See [Variables of modules](modules.md) for a function that uses a variable before that.
- It is not the heap: a variable has no owner and is not requested or released on its own. What a variable owns is released [when the program ends](structs.md#constructors-and-destructors).
- All variables of all modules together can take 1 GiB. More is a compile error.

A variable of a module cannot be on the stack, because functions use it, and the [host](functions.md#exchanging-values-with-the-host) can still call these after the module-level statements and `main` have ended. The stack of those statements no longer exists by then. This is the same as for a global variable in C and C++.

```shade
box[100000] a;                      // static memory

func f() {
    box[100] b;                     // stack
    owned box[] c := box[100000];   // c is on the stack, its elements are on the heap
}
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Several variables in one declaration | A declaration contains more than one name, as in `i32 a, b;` | compile |
| Name is already in use | A parameter or local variable is declared with the name of a parameter or local variable that is still visible, also in an inner block. In a block of a module-level statement, this includes the variables of the same module that are declared before it. | compile |
| Variable is not visible | A local variable is used before its declaration, or after the end of its block, `for` or `foreach` statement | compile |
| Variable has no value yet | A variable is used in its own initial value, as in `i32 a = a;` | compile |
| Constant depends on itself | The value of a constant needs that same value, through other constants, enum values or the size of a struct, as in `const u64 a = sizeof(s);` with `struct s { u8[a] x; }` | compile |
| Missing initial value | A variable has no initial value, and its type has no zero value, because it is or contains a struct with constructors, but none that can be called without values | compile |
| No zero value | `T()` or an array value `T[n]` is used, and `T` has no zero value for the same reason | compile |
| Unknown target | The target of an assignment does not exist | compile |
| Invalid target | The target of an assignment is not a variable, field or element, or it is the result of a call that returns the value itself or an `owned ref` | compile |
| Assignment as a value | An assignment is used inside another expression, as in `if (a = 5)` | compile |
| Several assignments | A statement contains more than one assignment, as in `a = b = 1;` | compile |
| No memory left | There is no memory left for the temporary copy of a [large value](#where-a-variable-is-stored) | runtime |

For a value of another type, see [Literals and conversions](types/conversions.md#errors). For the operators `=`, `:=` and `<-`, see [Null and references](types/references.md#errors). For `const` and `var`, see [Type expressions](types/type-expressions.md#errors).
