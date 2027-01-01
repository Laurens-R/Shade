# What a generic parameter supports

A declaration does not state what a generic parameter must support. Inside the function or struct, a value of type `T` can be used in any way. The compiler checks this for each type that is actually used, as in C++.

```shade
func max<T>(T a, T b) -> T {
    return a > b ? a : b;
}

max(1, 2);              // ok
max(p, q);              // error if p and q are structs, which have no >
```

The generic parameter itself can be used wherever the actual type could be written. If that type does not support it, it is a compile error.

```shade
func f<T>(u64 n) {
    T a;                        // the zero value
    T b <- T();                 // the zero value, as an expression
    T c = T(5);                 // a conversion or a constructor
    owned T[] d := T[n];        // an array of n zero values
    owned ref T e := new T(5);  // only if T has such a constructor
    box<T> g;
    u64 size = sizeof(T);
}
```

`T()` gives the [zero value](../variables.md#zero-value) of every type.

## Sizes that depend on a generic parameter

The size of a fixed array can depend on a generic parameter through [`sizeof`](../expressions.md#size-of-a-type). This is allowed wherever a type can be written, also for a field, a parameter or a return type.

```shade
struct buffer<T> {
    u8[sizeof(T) * 2] data;
}

buffer<i32> a;          // data is a u8[8]
buffer<f64> b;          // data is a u8[16]
```

When the actual type is known, the size is calculated, and the result is an ordinary fixed array. A `u8[sizeof(T)]` is then the same type as a `u8[4]` if `T` is an `i32`. It is a compile error if the size is less than 1 for that type.

Before that, two such sizes are only the same if the same calculation is written. The name of the generic parameter plays no part. This decides whether two functions can exist next to each other:

```shade
func f<T>(T x, u8[sizeof(T)] y) { }
func f<U>(U x, u8[sizeof(U)] y) { }         // error: the same parameters
func f<T>(T x, u8[sizeof(T) * 2] y) { }     // ok
```

A generic argument is never [derived](calls.md#calling-a-generic-function) from a size, because several types can have the same size.

```shade
func g<T>(u8[sizeof(T)] x) { }
func h<T>(T[sizeof(T)] x) { }

u8[4] a;
g(a);                   // error: T cannot be derived
g<i32>(a);              // ok

i32[4] b;
h(b);                   // ok: T is i32, from the elements
```

## Name lookup

Names inside a generic function or struct are looked up where it is defined, as for every other function. The module that uses it, and the module of the type that is filled in, play no part.

```shade
module lib {
    func show(string s) { }
    func run<T>(T x) { show(x); }   // always lib::show
}

module app {
    struct point { }
    func show(point p) { }
}

app::point p;
lib::run(p);            // error: lib::show has no version for point
```

A method of the type itself, such as `x.show()`, can be called.

## When errors are found

Every error that does not depend on a generic parameter is reported at the declaration, even if the function or struct is never used. This includes syntax errors, unknown names and type errors. Only what depends on a generic parameter is checked when a type is known.

```shade
func f<T>(T x) {
    i32 a = "text";     // error, always
    unknown();          // error, always
    x.foo();            // error when f is used with a type without foo
}
```

An error that depends on a generic parameter is reported at the place where the struct or function is used, because the type comes from there. The message also gives the place in the generic code. If a type is used more than once, the error is only reported at the first place. Every other type with the same problem gets an error of its own.

```shade
list<point> a;
list<line> b;
a.sort();               // error: point has no <
a.sort();               // no second error
b.sort();               // error: line has no <
```

If generic code uses other generic code, the error is reported at the place outside generic code where it started.

Of a generic struct, only the methods and constructors that are used are checked for a type. Its fields and its destructor are always checked.

```shade
struct list<T> {
    owned T[] items;

    func count() -> u64 { return lengthof(items); }
    func sort() { }     // compares elements with <
}

list<point> a;
a.count();              // ok
a.sort();               // error: point has no <
```

## Storing a value of a generic type

`<-` transfers the complete value of [every type](../types/references.md#moving). Use it in generic code that must work for every `T`. `=` and `:=` mean the same as outside generics, so they do not fit every type.

```shade
struct box<T> {
    T value;
    func set(T v) { value <- v; }
}
```

| `T` | With `value <- v;` | With `value = v;` |
|---|---|---|
| `i32` | the number is stored | the number is stored |
| `ref point` | `value` refers to the same point as `v` | the point that `value` refers to is overwritten |
| `owned ref node` | `value` now owns the node | the node that `value` owns is overwritten, if a node can be copied |

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Error that does not depend on a generic parameter | Generic code contains a syntax error, an unknown name or a type error, whatever the type is. Reported at the declaration, also if the code is never used. | compile |
| Operation is not supported | Generic code uses an operator, conversion or constructor that the actual type does not have, as in `max(p, q)` for structs | compile |
| Unknown member | Generic code uses a field or method that the actual type does not have, as in `x.foo()` | compile |
| Private member | Generic code uses a private field or method of the actual type | compile |
| No match where the code is defined | A call in generic code has no version for the actual type in the module where that code is defined, as in `lib::run(p)` | compile |
| Invalid size | The size of a fixed array depends on a generic parameter, and is less than 1 or cannot be calculated for the actual type | compile |
| No zero value | `T a;`, `T()` or `T[n]` is used, and the actual type has no [zero value](../variables.md#zero-value) | compile |
| `=` in the declaration of a reference | Generic code declares a variable, field or parameter with `=`, as in `T a = b;`, and the actual type is a `ref`, `ptr` or `owned ref` | compile |

Except for the first one, these errors are reported at the place of use, once for each type. See [When errors are found](#when-errors-are-found).
