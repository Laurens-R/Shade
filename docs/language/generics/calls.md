# Calls to generic functions

## Calling a generic function

The compiler derives the generic arguments from the arguments of the call. If that is not possible, or if another type is wanted, they are written after the name.

```shade
func max<T>(T a, T b) -> T { }

max(1, 2);              // T is i64, the default type of the literals
max<u8>(1, 2);          // T is u8

func empty<T>() -> owned T[] { }

empty<i32>();           // ok
empty();                // error: T cannot be derived
```

The place where the result goes is never used to derive an argument: `owned i32[] a <- empty();` is an error too.

A call writes all generic arguments or none. If only one of them cannot be derived, all of them are written.

```shade
func convert<To, From>(From x) -> To { }

f64 a = 1.5;
convert<i32, f64>(a);   // ok
convert<i32>(a);        // error: From is missing
convert(a);             // error: To cannot be derived
```

For a parameter of type `T`, the type is derived as it is for [`var`](../types/type-expressions.md#inferred-types): an ordinary argument gives the underlying type, without `ref`, `owned` or `const`. An argument that is moved with `<-` gives the complete type.

```shade
func show<T>(T x) { }

point p;
ref point r := p;
owned ref node n := new node(5);

show(r);                // T is point: a copy
show(<- n);             // T is owned ref node
show<ref point>(r);     // T is ref point
```

If `T` is only a part of the type of a parameter, as in `T[]`, `ref T`, `box<T>` or `ref func(T) -> U`, the types of the parameter and the argument are compared, and `T` is the part in its place. That part must match exactly: nothing is converted inside an array, a struct or a function type.

```shade
func first<T>(T[] items) -> T { }
func map<T, U>(T[] items, ref func(T) -> U f) -> owned U[] { }
func swap<T>(ref T a, ref T b) { }

owned i32[] n := { 1, 2 };
first(n);                                       // T is i32
map(n, (i32 x) -> string { return "" + x; });   // T is i32, U is string
```

If a `const` variable is passed to `ref T`, the `const` is part of `T`, so the function cannot change the variable:

```shade
const i32 c = 1;
swap(c, c);             // T is const i32: assigning to a or b in swap is an error
```

If `T` follows exactly from one argument, such as the elements of an array, that is `T`. The other arguments are then [converted](../types/conversions.md#automatic-conversions) to it. If two arguments give a different exact type, it is a compile error.

```shade
func add<T>(T[] items, T x) { }

owned i32[] n := { 1, 2 };
i64 b = 2;
f64 c = 2.6;

add(n, 5);              // T is i32
add(n, c);              // T is i32: c is rounded to 3
add(n, b);              // error: an i64 may not fit in an i32
```

If several arguments belong to the same generic parameter, have different types, and none of them gives an exact type, the common type is derived with the same rules as for [operands of different types](../expressions.md#operands-of-different-types). If there is none, it is a compile error.

```shade
i32 a = 1;
i64 b = 2;
u32 u = 3;

max(a, b);              // T is i64
max(a, u);              // error: neither type fits in the other
max<i64>(a, u);         // ok
```

`null`, an address from `ptr(...)` and a list in braces without a name have no type of their own, so they are skipped when deriving. If another argument gives `T`, they are converted to that type.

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

With its arguments written, a generic function can be used as a [value](../functions.md#functions-as-values), like an ordinary function. Without them it is an error, because the required type is not used to derive them.

```shade
func twice<T>(T x) -> T { return x + x; }
func apply(ref func(i32) -> i32 f, i32 x) -> i32 { return f(x); }

apply(twice<i32>, 5);       // ok
apply(twice, 5);            // error: the argument is missing
```

If several functions share the name, only generic functions with the same number of generic parameters are considered. If that leaves more than one, it is a compile error, as it is for [ordinary functions](../functions.md#functions-as-values).

## Overloading

A generic function can share its name with other functions. The normal rules for [overloading](../functions.md#overloading) apply, with the derived types filled in. If a generic and an ordinary function are equally good, the ordinary one is chosen. If the call writes generic arguments, only generic functions are considered.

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

Filling in the arguments of a generic struct can give two of its methods the same parameter types. They are then equally good. If only one of them is written without a generic parameter in its parameters, that one is chosen. Otherwise it is a compile error to call them.

```shade
struct box<T> {
    func set(T x) { }           // 1
    func set(i32 x) { }         // 2
}

i32 x = 1;
box<string> a;
box<i32> b;

a.set("a");                     // 1
b.set(x);                       // 2: both take an i32, and 2 is written without T
```

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Argument cannot be derived | A generic parameter does not follow from the arguments of the call, because no parameter has it in its type, or only in the [size of an array](using-parameters.md#sizes-that-depend-on-a-generic-parameter), or because its only arguments are `null` or a list in braces without a name | compile |
| Not all arguments are written | A call writes some of the generic arguments, but not all | compile |
| Empty list | A call contains `<>`, as in `max<>(1, 2)` | compile |
| Arguments for a function that is not generic | A call writes generic arguments, and no function with that name has that number of generic parameters | compile |
| Type does not match the parameter | `T` is a part of the type of a parameter, and the type of the argument does not have that form, as in `first(5)` for a parameter `T[] items` | compile |
| Different exact types | Two arguments give a different exact type for the same generic parameter | compile |
| No common type | Several arguments belong to the same generic parameter, none gives an exact type, and there is no [common type](../expressions.md#operands-of-different-types) | compile |
| Argument does not convert | An argument cannot be converted automatically to the type that was derived from another argument, as in `add(n, b)` | compile |
| Change of a `const` argument | A `const` variable is passed to `ref T`, and the function changes it | compile |
| Generic function as a value without arguments | The name of a generic function is used as a value without its generic arguments | compile |
| Several functions as a value | Several generic functions share the name and the number of generic parameters, and the name is used as a value | compile |
| Ambiguous call | Several generic functions are equally good, and none is more specific than all others | compile |
| Methods that became the same | The arguments of a struct give several methods the same parameter types, and not exactly one of them is written without a generic parameter. Reported when the method is called. | compile |

For the rules that also hold for ordinary functions, see [Functions](../functions.md#errors).
