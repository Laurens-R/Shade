# Generic declarations

## What can be generic

Structs, functions and methods can have generic parameters. Nothing else can:

- Constructors, destructors, fields and lambdas can use the generic parameters of the struct or function around them, but cannot add their own.
- Enums, modules and [external functions](../functions.md#external-functions) cannot be generic.

```shade
struct box<T> {
    T value;

    constructor(T v) { value <- v; }                    // uses the T of box
    func map<U>(ref func(T) -> U f) -> U { return f(value); }
}

enum color<T> { red }       // error
module m<T> { }             // error
```

There can be any number of generic parameters, separated by commas. An empty list is an error, in a declaration, in a call and in a type: leave out the brackets instead.

```shade
struct map<K, V> { }        // ok
func f<>() { }              // error
max<>(1, 2);                // error: write max(1, 2)
point<> p;                  // error: write point p
```

The name of a generic parameter must be new. It is an error if that name is already visible as a type: a struct, an enum, or another generic parameter, including one of the surrounding struct.

```shade
struct item { }

struct box<T> {
    func map<T>() { }       // error: T is a parameter of box
    func map<U>() { }       // ok
}

func f<A, A>() { }          // error: A is used twice
func g<item>(item x) { }    // error: item is a struct
```

## Generic functions

Generic parameters follow the name of the function, between `<` and `>`.

```shade
func test<Ta, Tb>(i32 a, i32 b) -> i32 {
    i32 c = a + b;
    return c;
}
```

Methods can be generic as well.

A generic parameter can be used as a type in the parameters, the return type and the body.

## Generic structs

The generic parameters of a struct follow its name, as they do for functions.

```shade
struct box<T> {
    T value;
}
```

## Limits

- Generic types and functions can need each other up to 64 levels deep. Beyond that, it is a compile error that names the types involved. This stops a type that keeps growing, such as `struct chain<T> { owned ref chain<box<T>> next; }`. A struct that refers to itself with the same arguments, such as `node<T>` in `node<T>`, does not count as a new level.
- The full name of a type or function with its arguments filled in, such as `m::box<i32>`, can have at most 65536 characters. A longer one is a compile error.
- A generic parameter is always a type, never a value. `buffer<u8, 16>` is an error; use a dynamic array if the size differs.
- A declaration has a fixed number of generic parameters. One parameter cannot stand for several types, as `typename... T` does in C++.
- A generic parameter cannot have a default value.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Generic parameters in the wrong place | A constructor, destructor, field, lambda, enum, module or external function has generic parameters of its own | compile |
| Empty list | A declaration or a type contains `<>` | compile |
| Name is already a type | The name of a generic parameter is already visible as a struct, an enum, a primitive type or another generic parameter, including one of the surrounding struct | compile |
| Generic parameter that is not a type | A value is used as a generic argument, as in `buffer<u8, 16>` | compile |
| Default value | A generic parameter has a default value | compile |
| Variable number of parameters | One generic parameter is declared to stand for several types | compile |
| Too many levels | Generic types and functions need each other more than 64 levels deep. The error names the types involved. | compile |
| Name is too long | The full name of a type or function with its arguments filled in has more than 65536 characters | compile |
