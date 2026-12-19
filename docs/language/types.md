# Types

## Primitive types

Primitive types are always available, in every module.

| Type | Description | Size in bytes |
|---|---|---|
| `bool` | `true` or `false` | 1 |
| `u8` `u16` `u32` `u64` | unsigned integers | 1, 2, 4, 8 |
| `i8` `i16` `i32` `i64` | signed integers | 1, 2, 4, 8 |
| `f32` `f64` | floating point | 4, 8 |
| `string` | text, see [Strings](#strings) | 16, without the text itself |

There is no `void` keyword. A function without a return value has no return type.

### Strings

A `string` holds text as UTF-8 bytes.

- The text can be changed in place, as with a dynamic array of bytes.
- `=` copies the whole text. `<-` moves it without copying.
- One extra null character is always stored after the text, so that the string can be passed to C. It does not count in `length` and cannot be accessed.

```shade
string a = "hello";
string b = a;       // copy
a[0] = 'j';         // a is "jello", b is still "hello"
```

Indexing and `length` count bytes, not characters. `s[i]` is a `u8`.

```shade
string s = "héllo";
length(s);          // 6: é takes two bytes
s[0];               // 104, the letter h
s[0] = '€';         // error: 8364 does not fit in a u8
```

Changing single bytes can produce invalid UTF-8. For example, `s[0] = 'é';` is valid, because 233 fits in a `u8`, but that byte is not the UTF-8 form of `é`. Working with whole characters is left to library functions.

These operators work on strings:

| Operators | Meaning |
|---|---|
| `+` | join two strings into a new one |
| `+=` | append to the string, which can grow |
| `==` `!=` | compare the text |
| `<` `>` `<=` `>=` | compare the text byte by byte |

A number or `bool` is [converted](#automatic-conversions) to text automatically wherever a string is required, for example in `string s = 5;`. This also holds if one side of `+` is a string and the other a number or a `bool`. `+` is evaluated from left to right, so the position matters:

```shade
"total: " + 5;      // "total: 5"
1 + 2 + "a";        // "3a"
"a" + 1 + 2;        // "a12"
```

A character literal directly next to a string is joined as the character itself. A variable is always joined as a number:

```shade
"a" + 'b';          // "ab"

u8 c = 'b';
"a" + c;            // "a98"
```

A floating-point number is written with the fewest digits that give exactly the same value when read back. It always has a decimal point or an exponent:

```shade
"" + 0.1;           // "0.1"
"" + 2.0;           // "2.0"
"" + 1.0 / 3;       // "0.3333333333333333"
```

## User-defined types

A program can define two kinds of types: [structs](structs.md) and enums.

### Enums

An enum is a fixed list of names, each with an integer value.

```shade
enum color {
    red,            // 0
    green,          // 1
    blue = 10
}

color c = color::red;
i32 n = i32(c);     // 0
i32 m = c;          // error: convert explicitly
```

- The first name has the value 0, and every other name the value of the previous one plus 1, unless a value is given.
- The value is stored as an `i32` by default. Another integer type can be given before the name: `enum u8 color { red, green }`. A value that does not fit in that type is a compile error.
- There is no comma after the last name.
- An enum is a type of its own. It only mixes with numbers through an explicit [conversion](#conversions).

A number is converted to an enum with the name of the enum: `color(1)` is `color::green`. If no name has that value, it is a compile error if the compiler can see it, and otherwise a runtime error. An enum variable therefore always has one of its named values.

## Type expressions

A type expression is used wherever a type is written: variable declarations, parameters, return types and fields.

```ebnf
type_expression = [ "owned" ] [ "const" ] [ "ref" ] [ "ptr" ]
                  type_name [ generic_arguments ]
                  { "[]" | "[" array_size "]" } ;
```

The modifiers are optional, but their order is fixed: `const` or `owned` comes before `ref` or `ptr`. `ref const i32` is an error. The grammar accepts more than is valid; see [Modifiers](#modifiers) for the allowed combinations.

Examples:

| Type expression | Meaning of the parts |
|---|---|
| `i32` | plain type |
| `const i32` | constant |
| `ref i32` | reference |
| `ptr i32` | pointer |
| `const ref i32` | constant, reference |
| `const ptr i32` | constant, pointer |
| `owned ref i32` | owning, reference |
| `i32[5]` | array with a fixed size of 5 elements |
| `i32[]` | dynamic array |
| `ref i32[5]` | reference to an array with a fixed size of 5 elements |

The type name can be a primitive type, or the [path](modules.md#paths) of a struct or an enum. For the type of a function, see [Functions as values](functions.md#functions-as-values).

### Modifiers

**`owned`** means unique ownership.

- A value has exactly one owner.
- The value is released automatically when its owner goes out of scope.
- `<-` transfers ownership. See [Assigning to references](#assigning-to-references) for what happens to the source.

**`ref`** is a safe reference.

- It refers to a valid value, or is [null](#null).
- It is used like the value itself.
- It consists of an address and a size, 128 bits in total. The size makes safety and bounds checks possible.

**`ptr`** is a raw pointer.

- It is a raw 64-bit address, without a size, so access through it cannot be bounds-checked.
- It can be null.
- It is meant for low-level code and for working with C. `ref` is the safer alternative.

**`const`** means that nothing about the variable can change.

- The value cannot be changed.
- For `const ref` and `const ptr`, this applies to both parts: the value cannot be changed through it, and it cannot be pointed at something else.

**Valid combinations** are `const`, `ref`, `ptr`, `const ref`, `const ptr` and `owned ref`. Every other combination is a compile error, including `owned T`, `owned ptr T`, `owned const ref T` and `ref ptr T`.

**With an array**, `ref`, `ptr` and `owned ref` apply to the array as a whole, not to its elements: `ref i32[5]` is one reference to an array of 5 elements, and takes 16 bytes.

### Arrays

- `T[n]` is an array with a fixed number of elements. `n` is an integer value of at least 1 that is known during compilation: a literal, or a calculation with literals and `const` variables that have such a value.
- `T[]` is a dynamic array. Its size is chosen at runtime, when the array is created, and cannot change afterwards.

An array value is created in one of two ways:

```shade
i32[3] a = { 1, 2, 3 };
i32[]  b = { 1, 2, 3 };     // size 3
i32[]  c = i32[n];          // n elements with the value zero
```

- A list in braces gives the elements in order, without a comma after the last one. For a fixed array, the number of elements must equal the size of the array.
- `T[n]` creates a dynamic array of `n` elements, each with the [zero value](variables.md#zero-value) of `T`. `n` can be any integer expression. A negative size is a runtime error, or a compile error if the compiler can see it. Size 0 gives an empty array, which is not `null`.

An element is accessed with `items[i]`. The first element has index 0.

Access is always bounds-checked, in debug and release builds:

- An index that the compiler can see is out of bounds is a compile error.
- Any other index that is out of bounds stops the program with a runtime error.
- Access through a `ptr` is not checked, because a `ptr` has no size.

```shade
i32[5] items;
items[10];      // compile error
items[i];       // runtime error if i is greater than 4
```

`=` copies all elements, for fixed and dynamic arrays alike. `<-` moves an array without copying. An array whose elements cannot be [copied](structs.md#copying-and-moving) can only be moved.

```shade
i32[] d = c;        // copy of all elements
i32[] e <- c;       // move; c cannot be used afterwards
```

An array is released automatically when it goes out of scope.

`length(items)` gives the number of elements of a fixed or dynamic array, as a `u64`. It also works for [strings](#strings).

The elements of an array can be arrays themselves, with any number and combination of `[]` and `[n]`. Indexes follow the order in which the brackets are written.

```shade
i32[3][4] grid;     // 3 rows of 4 elements
grid[2][3];         // the last element

i32[][] rows;       // dynamic; every row can have its own size
i32[][4] lines;     // dynamic; every row has 4 elements
```

When an array value is created with `T[n]`, all brackets directly after the type name are sizes. Use parentheses to index a new array directly.

```shade
i32[][]  a = i32[n][m];     // n rows of m zeros
i32[][4] b = i32[n][4];     // n rows of 4 zeros
(i32[n])[4];                // element 4 of a new array
```

### Null

`null` means that there is no value.

| Type | Can be null |
|---|---|
| `ref`, including `const ref` and `owned ref` | yes |
| `ptr`, including `const ptr` | yes |
| `string` | yes |
| `T[]` | yes |
| numbers, `bool`, structs and `T[n]` | no |

`null` has no type of its own: the context determines it. It is a compile error if there is no such context:

```shade
var a = null;       // error: there is no type to infer
if (null) { }       // error: null itself does not convert to bool
null == null;       // error: neither side has a type
```

Using a `ref`, `string` or dynamic array that is null stops the program with a runtime error, in debug and release builds. A `ptr` is not checked.

The compiler does not have to check at every access. It can leave out a check if an earlier one already covers it, for example when several fields of the same object are used in a row.

```shade
ref point r = null;
r.x;                // runtime error

ptr point p = null;
p.x;                // not checked
```

### Assigning to references

`=` changes the value that a `ref` refers to. `:=` changes what the `ref` refers to.

| Statement | Meaning if `a` is a `ref` |
|---|---|
| `a = b;` | The value of `b` is assigned to the value that `a` refers to. This also holds if `b` is a `ref`: its underlying value is used. |
| `a := b;` | If `b` is not a reference, `a` now refers to `b`. If `b` is a reference, `a` and `b` now refer to the same thing. |
| `a = null;` | `a` now refers to nothing. |

```shade
a = 5;          // changes the value that a refers to
a := y;         // a refers to y
a = null;       // a refers to nothing
```

These rules apply to regular references only. An `owned ref` can only be made to refer to something else by moving, with `<-`. The value that it owned before is destroyed first, and then the other reference is moved in.

The only other assignment to an `owned ref` is `= null`, which destroys the value and makes the owner null.

```shade
owned ref node a <- b;
a = null;       // the value is destroyed, a is null
a <- c;         // a owns something again
```

`<-` works for every type and always transfers the complete value. A variable that is moved cannot be used until it gets a new value, whatever its type. This also holds for a number or a regular `ref`:

```shade
i32 x = 5;
i32 y <- x;
print(x);           // error: x was moved
```

A variable counts as moved if it may have been moved on any path. It can be used again once it has a new value.

```shade
if (done) {
    a <- b;
}
b.value;                // error: b may have been moved

b <- new node(6);
b.value;                // ok: b has a new value
```

A field or an array element can also be moved. It then gets the [zero value](variables.md#zero-value) of its type and can still be used. If the type has no zero value, because its constructors all need parameters, the move is a compile error.

```shade
owned ref node a <- items[i];   // items[i] is now null
owned ref node b <- n.next;     // n.next is now null
i32 c <- p.x;                   // p.x is now 0
```

| Type | What `a <- b;` transfers |
|---|---|
| numbers, `bool`, enums, `ptr` | the value |
| `string`, arrays, structs | the value, without copying the text or the elements |
| `ref` | the reference: `a` now refers to what `b` referred to |
| `owned ref` | the ownership |

[Generic code](generics.md#storing-a-value-of-a-generic-type) uses this to store a value of any type.

A `ref` is also declared with `:=`. In a declaration, `=` is only allowed with `null`:

```shade
ref i32 r := x;     // r refers to x
ref i32 s = null;   // s refers to nothing
ref i32 t = x;      // error: use :=
```

The same rules apply to a `ptr`. In addition, `:=` can assign a raw address to a `ptr`:

```shade
ptr i32 p := x;         // the address of x
p = 5;                  // x is now 5
p := 0xFFFF0000;        // a raw address
p = null;               // no address
```

A variable on the right of `:=` always gives its own address. A literal is a raw address. For a raw address in a variable or a calculation, use `ptr(...)`:

```shade
u64 a = 0xFFFF0000;

ptr u64 p := a;         // the address of a
p := ptr(a);            // the raw address in a
p := ptr(a + 8);        // a calculated raw address
```

Fields in an [initializer list](structs.md#creating-a-struct-value) and fields with a default value use the same operators as a declaration.

### Comparing references

`==` and `!=` compare the underlying values. `:==` and `!==` compare the references or pointers themselves.

```shade
a == b;         // do a and b have the same value?
a :== b;        // do a and b refer to the same thing?
a !== b;        // do a and b refer to different things?
a == null;      // does a refer to nothing?
```

## Inferred types

`var` takes the place of the complete type in a variable declaration, including the modifiers. It cannot be combined with `const`, `ref`, `ptr` or `owned`. An initial value is required.

The operator decides the kind of type:

| Declaration | Type |
|---|---|
| `var a = b;` | a plain value of the type of `b`; if `b` is a reference, the type of its underlying value |
| `var a := b;` | a `ref` to the type of `b` |
| `var a <- b;` | the complete type of `b`, such as `owned ref node` |
| `foreach (var a in b)` | a `ref` to the element type of `b`, see [foreach](statements.md#foreach) |

```shade
var total = 10;     // i64
var r := total;     // ref i64
var none;           // error: no initial value
var empty = null;   // error: null has no type
```

`var` cannot be used as the type of a struct field or as the element type of an array. Those types are always written out.

```shade
struct point {
    var x;          // error: write the type
}

var[3] values;      // error: write the element type
```

## Types of literals

A number literal takes the type that its context requires, if its value fits in that type. If it does not fit, it is a compile error.

```shade
u8  a = 10;     // 10 is a u8
u8  b = 300;    // error: 300 does not fit in a u8
f32 c = 1.5;    // 1.5 is an f32
i32 d = 1.5;    // error: floating-point literal for an integer
i32 e = 2.0;    // error, also without a fraction
i32 f = i32(1.5);   // 2
```

A floating-point literal cannot be used where an integer is required. The automatic [rounding](#automatic-conversions) only applies to values that are not literals.

If the context does not require a type, as with `var`, the literal gets a default type:

| Literal | Default type |
|---|---|
| Integer, in any notation | `i64` |
| Floating point | `f64` |
| `true`, `false` | `bool` |
| String | `string` |

## Conversions

### One set of rules

Every expression results in a value with a type. If the place where that value goes requires another type, the rules in this section decide whether and how it is converted.

These rules are a property of the type system. They are the same everywhere in the language: for an initial value, an assignment, an argument, a `return`, a field, an array element and an operand. No part of the language has conversion rules of its own. An operator only decides which type its operands need, see [Operands of different types](expressions.md#operands-of-different-types).

### Automatic conversions

| From | To | Automatic? |
|---|---|---|
| integer | integer | if every value of the type fits in the target type |
| integer | floating point | always; precision can be lost |
| floating point | integer | always, except for a [literal](#types-of-literals); the value is rounded to the nearest integer |
| `f32` | `f64` | always |
| `f64` | `f32` | always; the value becomes the nearest `f32` |
| number, `bool` | `string` | always; the value becomes text, see [Strings](#strings) |
| `string` | number | never, because the text may not contain a valid number |
| number | `bool` | always; `true` if the number is not 0 |
| `bool` | number | always; `false` is 0 and `true` is 1 |
| `ptr`, `string`, `T[]` | `bool` | always; `true` if the value is not `null` |
| `ref` | `bool` | always; follows the underlying value if that converts to `bool`, and is otherwise `true` if the reference is not `null` |

Every other conversion must be written explicitly.

Between integers, this means:

| From | Converts automatically to |
|---|---|
| `u8` | `u16` `u32` `u64` `i16` `i32` `i64` |
| `u16` | `u32` `u64` `i32` `i64` |
| `u32` | `u64` `i64` |
| `i8` | `i16` `i32` `i64` |
| `i16` | `i32` `i64` |
| `i32` | `i64` |
| `u64` `i64` | none |

```shade
i32 count = 3;
f64 price = 1.2;

i32 total = count * price;      // 3.6 is rounded to 4

func show(i32 x) { }
show(price);                    // 1.2 is rounded to 1
```

A value exactly halfway between two integers is rounded to the even one, as is the default in IEEE 754: 1.5 and 2.5 both become 2, and 3.5 becomes 4.

An explicit conversion rounds in the same way: `i32(1.6)` is 2.

NaN ("not a number") becomes 0.

### Examples between integers

```shade
i32 a = 10;
i64 b = a;      // every i32 fits in an i64
i16 c = a;      // error: the value may not fit
u32 d = a;      // error: the value may be negative
```

### Explicit conversions

An explicit conversion uses the name of the target type, followed by the value in parentheses:

```shade
i16 c = i16(a);
f32 x = f32(a + b) / 2;
```

When the value does not fit:

- An integer keeps its lowest bits: `u8(a)` gives 44 if `a` is 300.
- A floating-point value outside the range of an integer type becomes the nearest limit of that type.

## Layout

The memory layout of a struct is the same as in C, so a struct can be exchanged with C directly.

- Fields are placed in declaration order.
- Each field is aligned to the alignment of its own type. For a primitive number this is its size.
- The size of the struct is rounded up to its largest alignment.
- An empty struct takes 0 bytes, also as a field. Standard C has no empty struct; GCC and Clang do the same in C.

```shade
struct sample {
    u8  a;      // offset 0
    i32 b;      // offset 4
    u8  c;      // offset 8
}               // 12 bytes
```

A `string` and a dynamic array each take 16 bytes: an address and a length, as in a `ref`. The text or the elements are stored separately.
