# Generics

## What can be generic

Structs, functions and methods can have generic parameters. Nothing else can:

- Constructors, destructors, fields and lambdas can use the generic parameters of the struct or function around them, but cannot add their own.
- Enums, modules and [external functions](functions.md#external-functions) cannot be generic.

```shade
struct box<T> {
    T value;

    constructor(T v) { value <- v; }                    // uses the T of box
    func map<U>(ref func(T) -> U f) -> U { return f(value); }
}

enum color<T> { red }       // error
module m<T> { }             // error
```

There can be any number of generic parameters, separated by commas. An empty list is an error, in a declaration and in a call: leave out the brackets instead.

```shade
struct map<K, V> { }        // ok
func f<>() { }              // error
max<>(1, 2);                // error: write max(1, 2)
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

## Generic arguments

A type expression can contain generic arguments after the type name.

```shade
box<i32> numbers;
```

- The number of arguments must equal the number of generic parameters.
- Generic arguments can be nested: `box<box<i32>>`. No space is needed between the closing brackets.
- Generic types and functions are monomorphized: the compiler creates a separate version for each combination of arguments.

For the difference between generic arguments and a comparison with `<`, see [Shift operators and generics](lexical-structure.md#shift-operators-and-generics).

### Allowed types

Every type that a variable can have can be a generic argument, including its modifiers: primitive types, structs, enums, arrays, function types, and types with `ref`, `ptr`, `owned ref` or `const`. `var` is not a type, so it cannot be an argument.

```shade
box<color>                  // an enum
box<point[]>                // an array
box<owned ref node>         // a type with modifiers
box<ref func(i32) -> i32>   // a function type
box<var>                    // error
```

A [private](modules.md#visibility) type can be an argument wherever its name can be used, also for a function or struct of another module. The private fields and methods of that type remain out of reach for the generic code.

```shade
module app {
    private struct secret { }
    lib::list<secret> items;    // ok: secret is visible here
}
```

### When two types are the same

Two generic types are the same if they are the same struct and all their arguments are exactly the same, including modifiers. This holds for the whole program, also across files. Different types are unrelated, and nothing is converted between them.

```shade
box<i32> a = { value = 5 };
box<i64> b = a;                     // error
box<const i32> c = a;               // error
box<i64> d = { value = a.value };   // ok: only the number is converted
```

### Combining modifiers

If a modifier is written before `T`, and the argument already has modifiers, they are combined into one valid type:

| Written | `T` is | Result |
|---|---|---|
| `ref T` | `point` | `ref point` |
| `ref T` | `ref point` | `ref point` |
| `ref T` | `owned ref node` | `ref node`, which refers to the owned object |
| `ref T` | `const point` | `const ref point` |
| `const T` | `ref point` | `const ref point` |

A combination that has no meaning is a compile error, such as `ref T` if `T` is `ptr point`. `ptr T` is an error if `T` is a `ptr`, `ref` or `owned ref`: there is no pointer to a pointer or to a reference. See [Modifiers](types.md#modifiers) for the valid types.

```shade
struct list<T> {
    func get(u64 i) -> ref T { }
}

list<point> a;              // get gives a ref point
list<owned ref node> b;     // get gives a ref node
```

## Calling a generic function

The compiler derives the generic arguments from the arguments of the call. If that is not possible, or if another type is wanted, they are written after the name.

```shade
func max<T>(T a, T b) -> T { }

max(1, 2);              // T is i64, the default type of the literals
max<u8>(1, 2);          // T is u8

func empty<T>() -> T[] { }

empty<i32>();           // ok
empty();                // error: T cannot be derived
```

The place where the result goes is never used to derive an argument: `i32[] a = empty();` is an error too.

A call writes all generic arguments or none. If only one of them cannot be derived, all of them are written.

```shade
func convert<To, From>(From x) -> To { }

f64 a = 1.5;
convert<i32, f64>(a);   // ok
convert<i32>(a);        // error: From is missing
convert(a);             // error: To cannot be derived
```

For a parameter of type `T`, the type is derived as it is for [`var`](types.md#inferred-types): an ordinary argument gives the underlying type, without `ref`, `owned` or `const`. An argument that is moved with `<-` gives the complete type.

```shade
func show<T>(T x) { }

point p;
ref point r := p;
owned ref node n <- new node(5);

show(r);                // T is point: a copy
show(<- n);             // T is owned ref node
show<ref point>(r);     // T is ref point
```

If `T` is only a part of the type of a parameter, as in `T[]`, `ref T`, `box<T>` or `ref func(T) -> U`, the types of the parameter and the argument are compared, and `T` is the part in its place. That part must match exactly: nothing is converted inside an array, a struct or a function type.

```shade
func first<T>(T[] items) -> T { }
func map<T, U>(T[] items, ref func(T) -> U f) -> U[] { }
func swap<T>(ref T a, ref T b) { }

i32[] n = { 1, 2 };
first(n);                                       // T is i32
map(n, (i32 x) -> string { return "" + x; });   // T is i32, U is string
```

If a `const` variable is passed to `ref T`, the `const` is part of `T`, so the function cannot change the variable:

```shade
const i32 c = 1;
swap(c, c);             // T is const i32: assigning to a or b in swap is an error
```

If `T` follows exactly from one argument, such as the elements of an array, that is `T`. The other arguments are then [converted](types.md#automatic-conversions) to it. If two arguments give a different exact type, it is a compile error.

```shade
func add<T>(T[] items, T x) { }

i32[] n = { 1, 2 };
i64 b = 2;
f64 c = 2.6;

add(n, 5);              // T is i32
add(n, c);              // T is i32: c is rounded to 3
add(n, b);              // error: an i64 may not fit in an i32
```

If several arguments belong to the same generic parameter, have different types, and none of them gives an exact type, the common type is derived with the same rules as for [operands of different types](expressions.md#operands-of-different-types). If there is none, it is a compile error.

```shade
i32 a = 1;
i64 b = 2;
u32 u = 3;

max(a, b);              // T is i64
max(a, u);              // error: neither type fits in the other
max<i64>(a, u);         // ok
```

`null` and a list in braces without a name have no type of their own, so they are skipped when deriving. If another argument gives `T`, they are converted to that type.

```shade
func show<T>(T x) { }
func same<T>(T a, T b) { }

string s = "a";

show(null);                 // error: T cannot be derived
show({ 1, 2, 3 });          // error: T cannot be derived
show<i32[]>({ 1, 2, 3 });   // ok
same(s, null);              // ok: T is string
```

### Generic functions as values

With its arguments written, a generic function can be used as a [value](functions.md#functions-as-values), like an ordinary function. Without them it is an error, because the required type is not used to derive them.

```shade
func twice<T>(T x) -> T { return x + x; }
func apply(ref func(i32) -> i32 f, i32 x) -> i32 { return f(x); }

apply(twice<i32>, 5);       // ok
apply(twice, 5);            // error: the argument is missing
```

## Overloading

A generic function can share its name with other functions. The normal rules for [overloading](functions.md#overloading) apply, with the derived types filled in. If a generic and an ordinary function are equally good, the ordinary one is chosen. If the call writes generic arguments, only generic functions are considered.

```shade
func show(string s) { }     // 1
func show<T>(T x) { }       // 2

show("a");                  // 1: equally good
show(5);                    // 2: exact, which is better than a conversion to string
show<string>("a");          // 2: the argument is written
```

If two generic functions are equally good, the most specific one is chosen. A function is more specific if the other one accepts everything that it accepts, but not the other way around. If neither is more specific, it is a compile error.

```shade
func print<T>(T x) { }          // 1
func print<T>(T[] x) { }        // 2: more specific than 1
func print<T>(box<T> x) { }     // 3: more specific than 1

print(5);                       // 1
print(numbers);                 // 2, if numbers is an i32[]

func f<T>(T a, i32 b) { }
func f<T>(i32 a, T b) { }

i32 x = 1;
f(x, x);                        // error: neither is more specific
```

## Creating a generic struct

A constructor call and an initializer list follow the same rules as a function call: the generic arguments are derived from the values that are passed in, or all of them are written.

```shade
struct cell<T> {                // without a constructor
    T value;
}

struct box<T> {                 // with a constructor
    T value;
    constructor(T v) { value <- v; }
}

var a = cell { value = 5 };     // cell<i64>, the default type of the literal
var b = box(5);                 // box<i64>
var c = box<i32>(5);            // box<i32>
owned ref box<i64> d <- new box(5);
```

The type of a variable, parameter or field is always complete:

```shade
cell<i32> e = { value = 5 };    // ok
box<i32> f = box(5);            // error: the value is a box<i64>
box g = box(5);                 // error: the argument is missing
```

### Structs with the same name

Structs can share a name if they have a different number of generic parameters. The number of arguments shows which struct is meant. If the arguments are derived, all structs with that name are considered, with the rules for [overloading](#overloading).

```shade
struct result { }
struct result<T> { }
struct result<T, E> { }

result<i32> a;              // the second
result<i32, string> b;      // the third
```

A type always includes its arguments, also inside the struct itself. The name without arguments is the struct without generic parameters.

```shade
struct node { }

struct node<T> {
    T value;
    owned ref node<T> next;     // this struct
    ref node other;             // the struct without parameters
}
```

A separate version for one specific type is not possible: `struct list<bool> { }` next to `struct list<T> { }` is an error.

## What a generic parameter supports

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
    T b = T();                  // the zero value, as an expression
    T c = T(5);                 // a conversion or a constructor
    T[] d = T[n];               // an array of n zero values
    owned ref T e <- new T(5);  // only if T has such a constructor
    box<T> g;
    u64 size = sizeof(T);
}
```

`T()` gives the [zero value](variables.md#zero-value) of every type.

### Name lookup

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

### When errors are found

Every error that does not depend on a generic parameter is reported at the declaration, even if the function or struct is never used. This includes syntax errors, unknown names and type errors. Only what depends on a generic parameter is checked when a type is known.

```shade
func f<T>(T x) {
    i32 a = "text";     // error, always
    unknown();          // error, always
    x.foo();            // error when f is used with a type without foo
}
```

Of a generic struct, only the methods and constructors that are used are checked for a type. Its fields and its destructor are always checked.

```shade
struct list<T> {
    T[] items;

    func count() -> u64 { return length(items); }
    func sort() { }     // compares elements with <
}

list<point> a;
a.count();              // ok
a.sort();               // error: point has no <
```

### Storing a value of a generic type

`<-` transfers the complete value of [every type](types.md#assigning-to-references). Use it in generic code that must work for every `T`. `=` and `:=` mean the same as outside generics, so they do not fit every type.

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
| `owned ref node` | `value` now owns the node | compile error |

## Limits

- Generic types and functions can need each other up to 64 levels deep. Beyond that, it is a compile error that names the types involved. This stops a type that keeps growing, such as `struct chain<T> { owned ref chain<box<T>> next; }`. A struct that refers to itself with the same arguments, such as `node<T>` in `node<T>`, does not count as a new level.
- A generic parameter is always a type, never a value. `buffer<u8, 16>` is an error; use a dynamic array if the size differs.
- A declaration has a fixed number of generic parameters. One parameter cannot stand for several types, as `typename... T` does in C++.
- A generic parameter cannot have a default value.
