# Null and references

## Value and address

A `ref` or `ptr` has an address, and there is a value at that address. The operator decides which of the two is meant, always and for every type:

| Operators | Work on |
|---|---|
| `=` `==` `!=` | the value |
| `:=` `:==` `!==` | the address |

This also holds for `null`:

| | Value | Address |
|---|---|---|
| set to null | `a = null;` | `a := null;` |
| is it null? | `a == null` | `a :== null` |

All other operators that calculate or compare, such as `+`, `<` and `+=`, work on the value. `<-` [moves](#moving) the complete value of a variable, which for a `ref` is the reference itself.

Two [functions as values](../functions.md#functions-as-values) are the same for `:==` if both the function and the object that it belongs to are the same. Two lambdas that were created by the same code, but at different moments, are therefore different.

## Null

`null` means that there is no value.

| Type | Can be null | Meaning |
|---|---|---|
| `ref`, including `const ref` and `owned ref` | its address | it refers to nothing |
| `ptr`, including `const ptr` | its address | it refers to nothing |
| `string` | its value | there is no text |
| `T[]` | its value | there is no array |
| numbers, `bool`, enums, structs, functions and `T[n]` | no | |

A `ref string` can therefore be null in two ways: `r :== null` if it refers to nothing, and `r == null` if it refers to a `string` that is null.

`null` has no type of its own: the context determines it. It is a compile error if there is no such context:

```shade
var a = null;       // error: there is no type to infer
if (null) { }       // error: null itself does not convert to bool
null == null;       // error: neither side has a type
null :== null;      // error: the same
```

Using `null` for something that cannot be null is a compile error too. For a comparison, the answer would always be the same:

```shade
i32 a = 5;
a == null;          // error: a number cannot be null
a :== null;         // error: a variable always has an address

ref point r := p;
r = null;           // error: a struct cannot be null
r == null;          // error: a struct cannot be null
r := null;          // ok: r refers to nothing
r :== null;         // ok: true
```

Using a `ref`, `string` or dynamic array that is null stops the program with a runtime error, in debug and release builds. A `ptr` is not checked. `:=`, `:==` and `!==` only use the address, so they are always allowed. `=`, `==` and `!=` use the value that a `ref` refers to.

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
ref point r := null;
r.x;                // runtime error

ref string s := null;
s == null;          // runtime error: there is no string to compare
s :== null;         // true

ptr point p := null;
p.x;                // not checked
```

## Assigning to references

`=` changes the value that a reference refers to. `:=` changes what it refers to.

| Statement | Meaning if `a` is a `ref` |
|---|---|
| `a = b;` | The value of `b` is assigned to the value that `a` refers to. This also holds if `b` is a `ref`: its underlying value is used. |
| `a = null;` | The value that `a` refers to becomes null, as for a `ref string`. A compile error if a value of that type cannot be null. |
| `a := b;` | If `b` is not a reference, `a` now refers to `b`. If `b` is a reference, `a` and `b` now refer to the same thing. |
| `a := null;` | `a` now refers to nothing. |

```shade
a = 5;          // changes the value that a refers to
a := y;         // a refers to y
a := null;      // a refers to nothing
```

The same rules apply to a `ptr`. In addition, `:=` can assign a [raw address](#raw-addresses) to a `ptr`.

`:=` gives the target another address, so the target must be a `ref` or `ptr` that still exists after the statement. It can be a variable, a field or an element. The result of a call is a compile error, because that reference is gone right after the statement. `this` is a compile error too: it refers to the same value until the end of the method. The same holds for `<-`.

```shade
list.get(0) = x;        // ok: changes the value that the result refers to
list.get(0) := x;       // error: only changes the result itself
this = other;           // ok: changes the value that the method works on
this := other;          // error
```

### In a declaration

A `ref` or `ptr` is declared with `:=`, also with `null`, or with `<-`. `=` is always a compile error there, because the new reference does not refer to a value yet that could be changed:

```shade
ref i32 r := x;     // r refers to x
ref i32 s := null;  // s refers to nothing
ref i32 t;          // the same
ref i32 u = x;      // error: use :=
ref i32 v = null;   // error: use :=
```

This also holds for fields, for the [default value](../functions.md#default-values) of a parameter, and for an [initializer list](../structs.md#creating-a-struct-value).

### Owned references

`=` works on the value here as well: `a = b;` assigns the value of `b` to the object that `a` owns. `a` keeps owning the same object.

An object has exactly one owner, so `:=` cannot make an `owned ref` refer to something that exists already. Only `null` and a new object are allowed after it. A new object comes from `new`, or is a [lambda](../functions.md#lifetime-of-a-lambda). Everything else needs `<-`.

| Statement | Meaning if `a` is an `owned ref` |
|---|---|
| `a := new node(5);` | The object that `a` owned is destroyed, and a [new one](../structs.md#objects-with-their-own-memory) takes its place. |
| `a := null;` | The object that `a` owned is destroyed, and `a` refers to nothing. |
| `a <- b;` | The object that `a` owned is destroyed, and `a` takes over the one that `b` owned. |

```shade
owned ref node a := new node(5);
owned ref node b <- a;      // b owns the object, a cannot be used
owned ref node c := b;      // error: use <-
b := null;                  // the object is destroyed
```

## Moving

`<-` works for every type and every value, and always transfers the complete value. A variable that is moved cannot be used until it gets a new value, whatever its type. This also holds for a number or a regular `ref`:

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

b := new node(6);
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

A value that is not stored anywhere yet can be used as well, such as a literal, a calculation or the result of a call. It goes directly into the target. `null` is allowed if the target can be null.

```shade
i32 a <- 5;
i32 b <- a + 1;             // a is only used, not moved
owned ref node n <- make();
```

A plain value, a `ref`, a `ptr` and an `owned ref` cannot be mixed: both sides must be the same kind. Otherwise a value could be taken away through a reference, while the variable that it belongs to does not know that.

```shade
file f = file("a.txt");
ref file r := f;

file g <- r;                // error: r is a reference, and g is not
ref file s <- r;            // ok: s refers to f, and r cannot be used
```

## What can be referred to

A `ref` cannot refer to a literal or another temporary value, such as the result of a calculation, because a change to it would be lost. A `const ref` can: the value then exists until the end of the block. A [new struct value](../structs.md#objects-with-their-own-memory) is allowed for both.

```shade
ref i32 a := 5;             // error
const ref i32 b := 5;       // ok
const ref i32 c := x + 1;   // ok
```

A `ref` or `ptr` to a `const` variable must be `const` as well, see [Modifiers](type-expressions.md#modifiers).

### Raw addresses

`:=` can assign a raw address to a `ptr`:

```shade
ptr i32 p := x;         // the address of x
p = 5;                  // x is now 5
p := 0xFFFF0000;        // a raw address
p := null;              // no address
```

A variable on the right of `:=` always gives its own address. A literal is a raw address. For a raw address in a variable or a calculation, use `ptr(...)`:

```shade
u64 a = 0xFFFF0000;

ptr u64 p := a;         // the address of a
p := ptr(a);            // the raw address in a
p := ptr(a + 8);        // a calculated raw address
```

`ptr(...)` gives an address without the type of what is stored there. The place where it goes determines that type, so it can be used for every `ptr`. It can also be compared with `:==` and `!==`, also with `null`, and converted to `bool`. Everything else needs the value at that address, and is a compile error.

```shade
ptr point q := ptr(a);  // the same address, for another type
if (q :== ptr(a)) { }   // true

ptr(a) + 1;             // error: the type of the value is not known
ptr(a).x;               // error
```

## Comparing references

`==` and `!=` compare values. `:==` and `!==` compare addresses.

```shade
a == b;         // do a and b have the same value?
a :== b;        // do a and b refer to the same thing?
a !== b;        // do a and b refer to different things?
a :== null;     // does a refer to nothing?
a == null;      // is the value that a refers to null?
```

`:==` and `!==` use the same address as `:=`: a reference gives the address of what it refers to, and every other variable, field or element gives its own.

```shade
i32 x = 1;
i32 y = 1;
ref i32 r := x;

r :== x;        // true: r refers to x
r :== y;        // false
r == y;         // true: both values are 1
x :== y;        // false: two different variables
```

Next to a `ptr`, an integer literal is a raw address, as it is after `:=`. Any other literal or temporary value has no address, which is a compile error:

```shade
r :== 5;        // error
r :== x + 1;    // error
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| `null` without a type | No type follows from the context, as in `var a = null;`, `if (null)`, `null == null` and `null :== null` | compile |
| `null` for a type that cannot be null | `null` is assigned with `=` or `<-`, or passed, to a number, `bool`, enum, struct or `T[n]`. This includes `r = null;` if `r` is a reference to such a value. | compile |
| Comparison with `null` that is always the same | `null` is compared with `==` or `!=` to a value that cannot be null, also through a reference, or with `:==` or `!==` to something that is not a `ref` or `ptr` | compile |
| Use of a null value | The value of a `ref` is used while the `ref` is null, or the content of a `string` or dynamic array that is null is accessed, see the [table](#null) | runtime |
| `=` in the declaration of a reference | A variable, field or parameter with the type `ref`, `ptr` or `owned ref` is declared with `=`, whatever the value is | compile |
| `:=` with a target that cannot refer | The target of `:=` is not a `ref` or `ptr`. In a lambda, a variable that is [captured by reference](../functions.md#capturing-a-reference) counts as what it is outside the lambda. | compile |
| `:=` with an `owned ref` | The target of `:=` is an `owned ref`, and the value is not `null`, `new` or a lambda | compile |
| Address of a temporary reference | The target of `:=` or `<-` is the result of a call, or `this` | compile |
| Reference to another type | The underlying types differ, as in `ref i64 r := a;` if `a` is an `i32`. See [Passing arguments](../functions.md#passing-arguments). | compile |
| `ref` to a temporary value | A `ref` that is not `const` is made to refer to a literal or another temporary value that is not a new struct value, as in `ref i32 r := 5;` | compile |
| Reference to a `const` without `const` | A `ref` or `ptr` that is not `const` is made to refer to a `const` variable, or to a part of one | compile |
| Move of a `const` | The source of `<-` is a `const` variable, or a part of one | compile |
| Calculated address without `ptr( )` | The right side of `:=` is a calculation with addresses, such as `p := a + 8;` | compile |
| Address without a type | The value at the address in `ptr(...)` is used directly, as in `ptr(a) + 1` | compile |
| Move between different kinds | One side of `<-` is a plain value, `ref`, `ptr` or `owned ref`, and the other side is another one of these. `null` is allowed for everything that can be null. | compile |
| Use of a moved variable | A variable is used after it was moved, or may have been moved on any path, and has not been given a new value since | compile |
| Move without a zero value | A field or array element is moved, and its type has no [zero value](../variables.md#zero-value) | compile |
| Comparison without an address | One side of `:==` or `!==` is a literal or another temporary value. An integer literal next to a `ptr` is allowed. | compile |

Not checked: the use of a `ptr` that is null.

For a `ref` to an object that has been released, see [Structs](../structs.md#errors).
