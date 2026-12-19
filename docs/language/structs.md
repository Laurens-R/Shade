# Structs

## Defining a struct

A struct is a user-defined type with fields and methods.

```shade
struct point {
    i32 x;
    i32 y;

    func sum() -> i32 {
        return x + y;
    }
}
```

- A struct can be defined in a module or in the global module.
- A struct can be empty.
- A struct can contain fields and methods.
- Two structs cannot have the same path, unless they have a [different number of generic parameters](generics.md#structs-with-the-same-name).
- Statements other than field declarations are not allowed in a struct; they belong in a method.
- A struct cannot contain itself as a value, directly, in a fixed array or through another struct: its size would be infinite. It can refer to itself with `ref`, `ptr` or a dynamic array, as in `owned ref node next;`.
- Modules, structs and enums cannot be defined inside a struct. Define them in the module, with [`private`](modules.md#visibility) if they are only meant for internal use.

Structs can have generic parameters. See [Generics](generics.md).

## Fields

A field is written like a variable declaration, with an optional default value.

```shade
struct point {
    i32 x;
    i32 y = 5;
}
```

```ebnf
field_declaration = type_expression identifier [ ( "=" | ":=" | "<-" ) expression ] ";" ;
```

The type is always written out: [`var`](types.md#inferred-types) is not allowed. Two fields of a struct cannot have the same name.

A default value is a constant expression, the same as for a [parameter](functions.md#default-values). Use a [constructor](#constructors-and-destructors) for anything else.

## Methods

A function defined inside a struct is a method. It has the same syntax as any other [function](functions.md).

- A method always works on a value. There are no static methods; a function that does not need a value belongs in the module.
- The path of a method is the path of the struct, followed by the name of the method: `m::c::f2`.
- A method can use the fields of its struct by name, without a prefix. A parameter or local variable with the same name takes precedence.
- `this` is a `ref` to the current value. It is available in methods, constructors and destructors. Use it to reach a field that is hidden by a parameter (`this.x = x;`), or to pass on the whole value. It is optional otherwise.
- A method can call other methods of its struct by name. These take precedence over functions in the module.
- A method cannot have the same name as a field of the same struct.

## Creating a struct value

A value of a struct without a [constructor](#constructors-and-destructors) is created with an initializer list that names the fields.

```shade
point p = { x = 1, y = 2 };
point q = { x = 1 };            // y gets its default value
draw(point { x = 1, y = 2 });
```

- A field uses the same operator as in a declaration: `=` for values and null, `:=` to make a `ref` refer to something, and `<-` to move ownership into the field. See [Assigning to references](types.md#assigning-to-references).
- The order of the fields in the list does not matter.
- A field with a default value can be left out. Every other field is required.
- The name of the struct comes before the list when the context does not determine the type. It is optional otherwise.

```shade
struct node {
    i32 value;
    ref node parent;
    owned ref node next;
}

node n = { value = 1, parent := root, next <- rest };
```

## Constructors and destructors

A struct can define a constructor, which runs when a value is created, and a destructor, which runs automatically when a value is released.

```shade
struct file {
    i32 handle;

    constructor(string path) {
        handle = open(path);
    }

    destructor() {
        close(handle);
    }
}

file f = file("a.txt");
```

- They are written with the keywords `constructor` and `destructor`, without `func`, a name or a return type.
- A constructor is called with the name of the struct.
- A destructor has no parameters and cannot be called by name.

- If a struct has a constructor, every value is created through it. Using an initializer list for that struct is a compile error.

- A struct can have several constructors if their parameter types differ. See [Overloading](functions.md#overloading).
- A struct with a destructor can be moved, but not [copied](#copying-and-moving).

## Objects with their own memory

`new` before a struct value creates the value in its own memory and gives an `owned ref`. It works with a constructor and with an initializer list.

```shade
owned ref node a <- new node(5);
owned ref point p <- new point { x = 1, y = 2 };

ref node b := a;            // refers to the object that a owns
ref node c := node(6);      // a local value, until the end of the block
ref node d := new node(7);  // error: nobody would release it
```

- An object that is created with `new` always needs an owner. It cannot be assigned to a regular `ref` or a `ptr`.
- A regular `ref` owns nothing. It can refer to an owned object, to a variable, or directly to a new value without `new`. Such a value exists until the end of the block.
- Nothing has to be released by hand. An object is released when its [owner](types.md#modifiers) is, and there is no statement that does it separately.

### Using a released object

It is an error to use a `ref` after the object that it refers to has been released.

| Build | What happens |
|---|---|
| every build | a compile error if the compiler can see it for certain, as when a function returns a `ref` to one of its local variables |
| debug build | a runtime error at the moment the `ref` is used |
| release build | not checked; the result is unpredictable |

A debug build checks that the memory at the address is still in use. A `ref` itself remains an address and a size in both builds. A `ref` that is left over but not used is not an error. A `ptr` is never checked.

```shade
owned ref node a <- new node(5);
ref node b := a;
a = null;                   // the object is released
b.value;                    // debug: runtime error, release: not checked

func f() -> ref i32 {
    i32 x = 1;
    return x;               // compile error
}
```

## Copying and moving

- `=` copies a struct value with all its fields. The source stays usable.
- A struct that has a destructor or an `owned ref` field, directly or in a nested struct, cannot be copied. Using `=` with an existing variable or field of such a struct is a compile error.
- A new value, from a constructor, an initializer list or a function call, goes directly into the variable. Nothing is copied, so `=` is always allowed for it.
- `<-` moves a struct value. A variable cannot be used until it gets a new value, and a field or array element gets its zero value. See [Assigning to references](types.md#assigning-to-references).

```shade
point b = a;                // copy: a stays usable

file f = file("a.txt");     // new value: nothing is copied
file g = f;                 // error: file has a destructor
file g <- f;                // move: f cannot be used afterwards
```

This concerns struct values. An `owned ref` is always assigned with `<-`, also with `new`. See [Assigning to references](types.md#assigning-to-references).

## Accessing members

Fields and methods are accessed with `.`. The notation is the same for a value, a `ref` and a `ptr`.

```shade
p.x = 10;
i32 total = p.sum();
```

`::` is only used in [paths](modules.md#paths), and `->` only for return types.

## Comparing

Struct values cannot be compared with `==` or `!=`. This is a compile error; use a method instead.

