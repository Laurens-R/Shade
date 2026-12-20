# Null and references

## Null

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

Comparing a value that cannot be null with `null` is a compile error too, because the answer is always the same:

```shade
i32 a = 5;
a == null;          // error: a number cannot be null
```

Using a `ref`, `string` or dynamic array that is null stops the program with a runtime error, in debug and release builds. A `ptr` is not checked.

For a `string` or dynamic array, only access to its content counts as using it:

| Operation on a `string` or dynamic array that is null | Result |
|---|---|
| copying, moving, passing as an argument, returning | allowed; the new value is null too |
| `==` and `!=`, as far as the type supports them | allowed; a null `string` only equals another one that is null, so it does not equal `""` |
| `length`, indexing, `foreach` | runtime error |
| `+` `+=` `<` `>` `<=` `>=` on a `string` | runtime error |

```shade
string a;           // null
string b = a;       // ok: b is null
a == "x";           // false
a += "x";           // runtime error
length(a);          // runtime error
```

The compiler does not have to check at every access. It can leave out a check if an earlier one already covers it, for example when several fields of the same object are used in a row.

```shade
ref point r = null;
r.x;                // runtime error

ptr point p = null;
p.x;                // not checked
```

## Assigning to references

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

A field or an array element can also be moved. It then gets the [zero value](../variables.md#zero-value) of its type and can still be used. If the type has no zero value, because its constructors all need values, the move is a compile error.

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

[Generic code](../generics/using-parameters.md#storing-a-value-of-a-generic-type) uses this to store a value of any type.

A `ref` is also declared with `:=`. In a declaration, `=` is only allowed with `null`:

```shade
ref i32 r := x;     // r refers to x
ref i32 s = null;   // s refers to nothing
ref i32 t = x;      // error: use :=
```

This concerns variables and fields. The default value of a parameter follows the rules for [passing arguments](../functions.md#default-values) instead.

A `ref` cannot refer to a literal or another temporary value, such as the result of a calculation, because a change to it would be lost. A `const ref` can: the value then exists until the end of the block. A [new struct value](../structs.md#objects-with-their-own-memory) is allowed for both.

```shade
ref i32 a := 5;             // error
const ref i32 b := 5;       // ok
const ref i32 c := x + 1;   // ok
```

A `ref` or `ptr` to a `const` variable must be `const` as well, see [Modifiers](type-expressions.md#modifiers).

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

### Raw addresses

`ptr(...)` gives an address without the type of what is stored there. The place where it goes determines that type, so it can be used for every `ptr`. It can also be compared with `:==`, `!==` and `null`, and converted to `bool`. Everything else needs the value at that address, and is a compile error.

```shade
ptr point q := ptr(a);  // the same address, for another type
if (q :== ptr(a)) { }   // true

ptr(a) + 1;             // error: the type of the value is not known
ptr(a).x;               // error
```

Fields in an [initializer list](../structs.md#creating-a-struct-value) and fields with a default value use the same operators as a declaration.

## Comparing references

`==` and `!=` compare the underlying values. `:==` and `!==` compare the references or pointers themselves.

```shade
a == b;         // do a and b have the same value?
a :== b;        // do a and b refer to the same thing?
a !== b;        // do a and b refer to different things?
a == null;      // does a refer to nothing?
```

Both sides of `:==` and `!==` must be a `ref` or `ptr`. With any other value, it is a compile error:

```shade
i32 x = 1;
i32 y = 1;
x :== y;        // error: x and y are not references
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| `null` without a type | No type follows from the context, as in `var a = null;`, `if (null)` and `null == null` | compile |
| `null` for a type that cannot be null | `null` is assigned or passed to a number, `bool`, enum, struct or `T[n]` | compile |
| Comparison with `null` that is always the same | One side of `==` or `!=` is `null`, and the other cannot be null | compile |
| Use of a null value | A `ref` is used while it is null, or the content of a `string` or dynamic array that is null is accessed, see the [table](#null) | runtime |
| `=` in the declaration of a reference | A variable or field with the type `ref` or `ptr` is declared with `=` and a value other than `null` | compile |
| `=` with an `owned ref` | An `owned ref` is assigned with `=`, and the value is not `null` | compile |
| `:=` with a target that cannot refer | The target is not a `ref` or `ptr`, or is an `owned ref` | compile |
| Reference to another type | The underlying types differ, as in `ref i64 r := a;` if `a` is an `i32`. See [Passing arguments](../functions.md#passing-arguments). | compile |
| `ref` to a temporary value | A `ref` that is not `const` is made to refer to a literal or another temporary value that is not a new struct value, as in `ref i32 r := 5;` | compile |
| Reference to a `const` without `const` | A `ref` or `ptr` that is not `const` is made to refer to a `const` variable, or to a part of one | compile |
| Move of a `const` | The source of `<-` is a `const` variable, or a part of one | compile |
| Calculated address without `ptr( )` | The right side of `:=` is a calculation with addresses, such as `p := a + 8;` | compile |
| Address without a type | The value at the address in `ptr(...)` is used directly, as in `ptr(a) + 1` | compile |
| Ownership of something that is not owned | An `owned ref` is assigned with `<-` from a value that is not an `owned ref` | compile |
| Use of a moved variable | A variable is used after it was moved, or may have been moved on any path, and has not been given a new value since | compile |
| Move without a zero value | A field or array element is moved, and its type has no [zero value](../variables.md#zero-value) | compile |
| Reference comparison without references | One side of `:==` or `!==` is not a `ref` or `ptr`. This includes `null`. | compile |

Not checked: the use of a `ptr` that is null.

For a `ref` to an object that has been released, see [Structs](../structs.md#errors).
