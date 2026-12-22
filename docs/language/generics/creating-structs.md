# Creating a generic struct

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
owned ref box<i64> d := new box(5);
```

The type of a variable, parameter or field is always complete:

```shade
cell<i32> e = { value = 5 };    // ok
box<i32> f = box(5);            // error: the value is a box<i64>
box g = box(5);                 // error: the argument is missing
```

## Structs with the same name

Structs can share a name if they have a different number of generic parameters. The number of arguments shows which struct is meant. If the arguments are derived, all structs with that name are considered, with the rules for [overloading](calls.md#overloading). These are the structs in the nearest module that has the name.

For `result(5)`, the constructors of all these structs take part together. For a list, as in `result { value = 5 }`, a struct fits if:

- it has no constructor
- it has every field that is named in the list
- every field that is left out has a default value
- its generic arguments follow from the values

If several structs fit, each value counts as an argument for the field with its name, and the best struct is chosen with the same rules as for a call. A struct of which no field is left out therefore comes before one that needs a default value.

```shade
struct result { }
struct result<T> { }
struct result<T, E> { }

result<i32> a;              // the second
result<i32, string> b;      // the third
```

If the arguments are written, or the struct has none, the search for the name [continues in the enclosing modules](../modules.md#name-lookup) until a struct with that number of generic parameters is found:

```shade
struct result<T> { T value; }

module m {
    struct result { }

    result<i32> a;                      // the global result<T>
    var b = result { value = 5 };       // error: only m::result is considered
    var c = result<i32> { value = 5 };  // ok: the global result<T>
}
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

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Arguments cannot be derived | A generic argument does not follow from the values in the constructor call or initializer list, and the arguments are not written | compile |
| Not all arguments are written | Only some of the generic arguments are written | compile |
| Incomplete type | The type of a variable, parameter or field has no generic arguments, and there is no struct with that name without generic parameters, as in `box g = box(5);` | compile |
| Value has other arguments | The derived type differs from the declared type, as in `box<i32> f = box(5);` | compile |
| Struct already exists | Two structs have the same path and the same number of generic parameters | compile |
| Version for one type | A struct is declared for a specific type, as in `struct list<bool> { }` next to `struct list<T> { }` | compile |
| No struct chosen | The arguments are derived, and no struct with that name fits, or none is better than all others. See [Overloading](calls.md#overloading). For a list, the error is about the structs with that name, and not about functions. | compile |
