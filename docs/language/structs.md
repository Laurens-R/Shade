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
- Two structs cannot have the same path, unless they have a [different number of generic parameters](generics/creating-structs.md#structs-with-the-same-name).
- Statements other than field declarations are not allowed in a struct; they belong in a method.
- A struct cannot contain itself as a value, directly, in a fixed array or through another struct: its size would be infinite. It can refer to itself with `ref`, `ptr` or a dynamic array, as in `owned ref node next;`.
- Modules, structs and enums cannot be defined inside a struct. Define them in the module, with [`private`](modules.md#visibility) if they are only meant for internal use.

Structs can have generic parameters. See [Generics](generics.md).

A struct can also give names to the elements of a SIMD type or fixed array. See [Aliases](types/aliases.md).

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

The type is always written out: [`var`](types/type-expressions.md#inferred-types) is not allowed. Two fields of a struct cannot have the same name.

A default value is a constant expression, the same as for a [parameter](functions.md#default-values). Use a [constructor](#constructors-and-destructors) for anything else. A default value cannot contain a `ref`, `ptr` or `T[]` that refers to something new, because nothing would own that for as long as the struct exists. This holds for a new struct value, a new array and a literal, also deeper in a list, as in `const ref file f := { id = 1 };`, `const ref i32 x := 5;` and `viewer v = { f := { id = 1 } };`. A [raw address](types/references.md#raw-addresses) for a `ptr` is possible, and so is a new array for an `owned T[]`. The default value of an `owned ref` can only be `null`, because `new` is not a constant expression.

```shade
struct grid {
    i32[2] size = { 10, 20 };
    point start = { x = 1 };
}
```

A default value cannot need itself again, because it would be infinite. This happens if a list in it creates a struct and leaves out the same field, or if a new array in it creates elements with that field, directly or through other fields:

```shade
struct node {
    i32 value = 0;
    owned node[] next := { { } };               // error: the node in the list needs the default value of next
    owned node[] other := { { other := { } } }; // ok
    owned node[] more := node[1];               // error: the new node needs the default value of more
    owned node[] rows := node[0];               // ok: no node is created
}
```

## Methods

A function defined inside a struct is a method. It has the same syntax as any other [function](functions.md).

- A method always works on a value. There are no static methods; a function that does not need a value belongs in the module.
- The path of a method is the path of the struct, followed by the name of the method: `m::c::f2`.
- A method can use the fields of its struct by name, without a prefix. A parameter or local variable with the same name takes precedence.
- `this` is a `ref` to the current value. It is available in methods, constructors and destructors. Use it to reach a field that is hidden by a parameter (`this.x = x;`), or to pass on the whole value. It is optional otherwise. In a lambda, it is the object of the surrounding method, see [`this` in a lambda](functions.md#this-in-a-lambda).
- A method can call other methods of its struct by name. These take precedence over functions in the module.
- A method cannot have the same name as a field of the same struct.

### Methods on a `const` value

A method that *changes its struct* cannot be called on a value that is `const`, or through a `const ref` or `const ptr`. The declaration of a method does not tell whether it does: the compiler finds that out from its body.

```shade
struct point {
    i32 x;

    func get() -> i32 { return x; }
    func move_by(i32 n) { x += n; }
    func step() { move_by(1); }
}

func show(const ref point p) {
    p.get();            // ok
    p.move_by(1);       // error: move_by changes p
    p.step();           // error: step changes p through move_by
}
```

A method changes its struct if it does something with `this`, or with a part of it, that would be an error if `this` were a `const ref`. A part is a field, or an element of a fixed array, that is [stored in the struct itself](types/type-expressions.md#modifiers).

| In the method | Changes its struct |
|---|---|
| A part gets a new value or address, as in `x = 1;`, `x += 1;`, `x++;`, `next := null;` and `this = other;` | yes |
| A part is moved, as in `owned ref node n <- next;` | yes |
| A `ref`, `ptr` or `T[]` that is not `const` refers to `this` or to a part: a variable, an argument, a field, or the result of the method. Also if nothing is changed through it. | yes |
| A method that changes its struct is called on `this` or on a part | yes |
| A lambda does one of these with `this`, also if it is never called | yes |
| A lambda captures a field with `ref`, as in `[ref total]` | yes |
| Only a copy is changed, such as a local variable or a field that a lambda captured as a copy | no |
| Something changes that a `ref`, `ptr` or dynamic array in the struct refers to, as in `next.value = 1;` | no |

- It does not matter whether the code is ever reached.
- `var r := x;`, and `foreach (var a in sizes)` for a fixed array, give a `ref` that is not `const`. Use a copy or a `const ref` in a method that only reads.
- A constructor or destructor can always change its struct, also that of a `const` variable. The rule does hold for a `const` field in it.

A method that gives access to a part therefore returns a `const ref` if it must also work for a `const` value:

```shade
struct line {
    point start;
    point end;

    func get_start() -> ref point { return start; }         // changes its struct
    func get_end() -> const ref point { return end; }       // does not
}

func draw(const ref line l) {
    l.get_start();      // error: l could be changed through the result
    l.get_end().get();  // ok
}
```

For a generic struct, this is determined for each type separately. `get` below changes a `box<i32>`, because the number is a part of it. It does not change a `box<owned ref node>`, because the node is stored somewhere else:

```shade
struct box<T> {
    T value;

    func get() -> ref T { return value; }
}
```

## Creating a struct value

A value of a struct without a [constructor](#constructors-and-destructors) is created with an initializer list that names the fields.

```shade
point p = { x = 1, y = 2 };
point q = { x = 1 };            // y gets its default value
draw(point { x = 1, y = 2 });
```

- A field uses the same operator as in a declaration: `=` for values, `:=` for the address of a `ref` or `ptr`, also if it is `null`, and `<-` to move something into the field. See [Assigning to references](types/references.md#assigning-to-references).
- The order of the fields in the list does not matter.
- Each field can be in the list only once.
- A field with a default value can be left out. Every other field is required.
- The name of the struct comes before the list when the context does not determine the type. It is optional otherwise.
- The list can give a value to a `const` field, also instead of its default value. The field cannot change afterwards.
- A private field can only be in the list inside its struct, see [Visibility](modules.md#visibility).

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
- A struct has at most one destructor.

- If a struct has a constructor, every value is created through it. Using an initializer list for that struct is a compile error.

- A struct can have several constructors if their parameter types differ. See [Overloading](functions.md#overloading).
- A struct with a destructor can be moved, but not [copied](#copying-and-moving).

### Fields in a constructor

When the body of a constructor starts, every field has its default value, or otherwise the [zero value](variables.md#zero-value) of its type. A field without a zero value must be assigned in the constructor before it is used.

```shade
struct logger {
    i32 count;
    i32 level = 2;
    file target;                // file has no zero value

    constructor(string path) {
        //count is 0 and level is 2
        target = file(path);    // required
    }
}
```

Using `this` as a whole counts as using every field: calling a method on it, also without writing `this`, passing it on, or capturing it in a lambda. That code could use any field, so it is only allowed after all fields without a zero value have been assigned.

```shade
constructor(string path) {
    prepare();              // error: target has no value yet
    target = file(path);
    prepare();              // ok
}
```

A constructor can also give a value to a `const` field of the value that it creates, at most once. This replaces the default value if there is one. It is done with the operator that the declaration of the field would need: `=` or `<-` for a plain value, and `:=` or `<-` for a `const ref` or `const ptr`. After the constructor, the field cannot change anymore.

```shade
struct circle {
    const f64 radius;
    const ref point center;

    constructor(f64 r, const ref point p) {
        radius = r;         // ok
        this.center := p;   // ok
        radius += 1;        // error: this changes a value that it already has
        center.x = 5;       // error: the point cannot be changed through a const ref
    }

    func grow() {
        radius = 10;        // error: not in a constructor
    }
}
```

This only holds for the field itself, not for a part of it, and not for a field of another value with the same type.

### Order of release

- At the end of a block, its variables are released in the reverse order of their declaration.
- When a struct value is released, the body of its destructor runs first. Then its fields are released, the last one first. The destructor can therefore still use every field.
- The elements of an array are released in the same way, the last one first.
- The variables of modules are released when the program ends, in the reverse order in which they got their value. This is after `main`, or later if the [host](modules.md#program-start) keeps the program to call its functions. They are not released after [`exit`](statements.md#ending-the-program) or a runtime error. A destructor that runs then can still use a variable that has already been released: one that owns an object or array is null, and a struct has its zero value. If the struct has a destructor, directly or in a field or element, or if its zero value needs a constructor, using it is a runtime error. This already holds while the destructor of the variable itself runs: it can use `this`, but not the name of the variable.

## Objects with their own memory

`new` before a struct value creates the value in its own memory and gives an `owned ref`. It works with a constructor, with an initializer list, and with `()` for the [zero value](variables.md#zero-value) of a struct without a constructor.

```shade
owned ref node a := new node(5);
owned ref point p := new point { x = 1, y = 2 };
owned ref point q := new { x = 1, y = 2 };  // the variable determines the type
owned ref point z := new point();           // the zero value

ref node b := a;            // refers to the object that a owns
ref node c := node(6);      // a local value, until the end of the block
ref node d := new node(7);  // error: nobody would release it
```

- An object that is created with `new` needs an owner. It cannot be assigned to a regular `ref` or a `ptr`.
- If the `owned ref` already owns an object, that one is destroyed, and the new one takes its place. The values between the parentheses or braces are calculated first, so they can still use the old object: `a := new node(a.value);`. While the old object is destroyed and the new one is made, `a` is null. This also holds for `a := null;`. If the destructor of the old object stores a new object in `a` during that statement, `a` owns that one afterwards, and is not null. A destructor can use its own object through `this`, as always.
- An `owned ref` that a call returns needs an owner as well, so the same holds for it: `ref node e := make();` is an error, and so is `node[] f := make();` if the call returns an `owned node[]`. It can be used directly, as in `make().value`.
- The exception is a `ref` parameter: a new object can be passed to it directly, and is released at the end of the statement. The same holds for a [new array](types/arrays.md#ownership). It does not hold for a `ptr` parameter, for a default value, or for a `? :` in which only one branch is a new object.

```shade
func look(ref node n) { }

look(new node(5));          // ok: released after the call
look(make());               // ok: the same
look(c ? make() : a);       // error: a already has an owner
```

If there is also an [overload](functions.md#overloading) with an `owned ref` parameter, that one is used.

- `<-` accepts every value, so it can be used with `new` too. `:=` is the normal way to write it, because nothing is moved.
- A regular `ref` owns nothing. It can refer to an owned object, to a variable, or directly to a new value without `new`. Such a value exists until the end of the block. It exists as a whole, also if the reference only refers to a part of it, as in `const ref i32 x := make().id;`. The same holds for a new value that a `ref` in a list refers to, also if the list is an argument.
- Nothing has to be released by hand. An object is released when its [owner](types/type-expressions.md#modifiers) is, and there is no statement that does it separately.
- If there is no memory left, `new` gives null, and the constructor does not run. Its arguments have already been calculated then. A program can check for this.

```shade
owned ref node a := new node(5);
if (a :== null) { }         // there was no memory left
```

### Using a released object

It is an error to use a `ref` after the object that it refers to has been released.

- If the compiler can see it for certain, it is a compile error, as when a function returns a `ref` to one of its local variables.
- Every other case is not checked, in debug and release builds, and the result is unpredictable. The program must make sure that the owner still exists.

The same holds for a `ref` to a variable that has been moved, until that variable gets a new value.

The compiler sees it for certain if one of these comes directly after `return`:

- a local variable or an ordinary parameter, or a part of one, in a function that returns a `ref`, a `ptr` or a `T[]`
- an object or array that a local variable or a parameter owns, or a part of one, in a function that returns a `ref`, `ptr` or `T[]` without `owned`. A part that is reached through a reference that owns nothing does not count.
- a lambda itself, in a function that returns a `ref func` without `owned`
- a lambda that has captured a local variable or an ordinary parameter by reference
- a lambda that refers to an object or array that a local variable or a parameter owns, because it has [captured](functions.md#capturing-a-reference) that variable

An ordinary parameter is one that is not a reference itself.

A `ref` that is left over but not used is not an error.

```shade
owned ref node a := new node(5);
ref node b := a;
a := null;                  // the object is released
b.value;                    // error, but not checked: the result is unpredictable

func f() -> ref i32 {
    i32 x = 1;
    return x;               // compile error
}

func g(owned ref node n) -> ref node {
    return n;               // compile error: n owns the object, and releases it
}

func h() -> i32[] {
    i32[2] a;
    return a;               // compile error
}
```

## Copying and moving

- `=` copies a struct value with all its fields. The source stays usable.
- A struct that has a destructor, or a field that is an `owned ref` or an `owned T[]`, directly or in a nested struct, cannot be copied. Using `=` with an existing variable or field of such a struct is a compile error.
- A new value, from a constructor, an initializer list or a function call, goes directly into the variable. Nothing is copied, so `=` is always allowed for it.
- If the variable has a value already, as in `p = point(1);`, the new value is made in another place first, because it can still use the old value of `p`. It then goes to `p`, and after that the old value is destroyed. A destructor that uses `p` itself therefore sees the new value. During the constructor, `this` therefore does not refer to `p` yet. Only for a declaration and for `new` does it already refer to the final place, so do not store it in the constructor otherwise. For `new`, this only holds for the constructor of the new object itself. In `new whole { part = part(5) }`, the values of the list are calculated before there is memory, so `this` in the constructor of `part` is not the final place.
- An `owned ref` that a call returns is not a new value in this sense: it is an object with its own memory. `=` copies the value out of it, so that is a compile error if the struct cannot be copied. Use an `owned ref` for the variable instead.
- `<-` moves a struct value. A variable cannot be used until it gets a new value, and a field or array element gets its zero value. See [Moving](types/references.md#moving).

```shade
point b = a;                // copy: a stays usable

file f = file("a.txt");     // new value: nothing is copied
file g = f;                 // error: file has a destructor
file g <- f;                // move: f cannot be used afterwards

file h = make();            // error if make returns an owned ref file
owned ref file i <- make(); // ok
```

With a reference, `=` copies the struct value that it refers to, so the same rules apply. Ownership of an object is transferred with `<-`. See [Assigning to references](types/references.md#assigning-to-references).

## Accessing members

Fields and methods are accessed with `.`. The notation is the same for a value, a `ref` and a `ptr`.

```shade
p.x = 10;
i32 total = p.sum();
```

A method can only be called. Without parentheses, as in `p.sum`, it is a compile error. Use a [lambda](functions.md#functions-as-values) to pass a method on: `() -> i32 { return p.sum(); }`.

`::` is only used in [paths](modules.md#paths), and `->` only for return types.

## Comparing

Struct values cannot be compared with `==` or `!=`. This is a compile error; use a method instead.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Struct already exists | Two structs have the same path and the same number of generic parameters | compile |
| Statement in a struct | A struct contains a statement that is not a field declaration | compile |
| Type in a struct | A module, struct or enum is defined inside a struct | compile |
| Infinite size | A struct contains itself as a value, directly, in a fixed array or through another struct | compile |
| Field already exists | Two fields of a struct have the same name | compile |
| Method with the name of a field | A method and a field of the same struct have the same name | compile |
| Field without a type | The type of a field is `var` | compile |
| Default value without an owner | The default value of a field contains a `ref`, `ptr` or `T[]` that refers to a new struct value, a new array or a literal | compile |
| Infinite default value | The default value of a field needs itself again, directly or through other fields | compile |
| Default value is not constant | The default value of a field is not a [constant expression](functions.md#default-values) | compile |
| Method without a value | A method is called by its path, as in `m::c::f2()`, where there is no value that it works on | compile |
| `this` in the wrong place | `this` is used outside a method, constructor or destructor | compile |
| Initializer list for a struct with a constructor | A value is created with an initializer list, and the struct has a constructor | compile |
| Constructor call without a constructor | A value is created with arguments in parentheses, and the struct has no constructor | compile |
| Unknown field | An initializer list names a field that the struct does not have | compile |
| Missing field | An initializer list leaves out a field without a default value | compile |
| Field is given twice | An initializer list contains the same field more than once | compile |
| Wrong operator for a field | A field in an initializer list does not use the operator that its declaration would need, such as `=` for a `ref` | compile |
| Struct is not known | An initializer list has no name before it, and the context does not determine the type | compile |
| List for another type | An initializer list is used for a type that is not a struct, such as a number | compile |
| Constructor already exists | Two constructors of a struct have the same parameter types | compile |
| Destructor already exists | A struct has more than one destructor | compile |
| Invalid constructor or destructor | It is written with `func`, a name or a return type, or a destructor has parameters | compile |
| Destructor called by name | A destructor is called in the source | compile |
| `const` field is given twice | A constructor gives a value to a `const` field that may already have got one in that constructor, on any path | compile |
| Field without a value | A constructor uses a field that has no zero value, or `this` as a whole, before that field has been assigned, or ends without assigning it | compile |
| New object without an owner | The result of `new`, or an `owned ref` that a call returns, does not go to an `owned ref`, but for example to a regular `ref` or a `ptr`, and is not passed directly to a `ref` parameter | compile |
| `new` without a struct value | `new` is not followed by a constructor call, an initializer list or the zero value of a struct, as in `new i32(5)` | compile |
| Use of a released object | A `ref` is used after the object that it refers to has been released. A compile error only if the compiler can see it for certain. See [Using a released object](#using-a-released-object). | compile, not checked |
| Target is released | `:=` or `<-` gives an `owned ref` or `owned T[]` a new value, and the object or array that contains this owner is released during the assignment, by the destructor of the old object, by the constructor of the new one, or because objects own each other in a circle | runtime |
| Struct cannot be copied | `=` is used with an existing variable or field, or an `owned ref` that a call returns, of a struct that has a destructor or an `owned ref` field, directly or in a nested struct | compile |
| Unknown member | The type of the value has no field or method with this name. Types other than structs have no members. | compile |
| Method changes a `const` | A method that changes its struct is called on a value that is `const`, or a part of one, or through a `const ref` or `const ptr`. See [Methods on a `const` value](#methods-on-a-const-value). | compile |
| Method without parentheses | A method is used as a value, as in `p.sum` | compile |
| Comparison of structs | `==` or `!=` is used with struct values | compile |

Not checked: the use of a `ptr` to a released object.

Not an error: `new` when there is no memory left. It gives null. Only a list for `new` with more than 4 KiB can give the runtime error for a [temporary copy](variables.md#where-a-variable-is-stored).

For private members, see [Modules](modules.md#errors). For the arguments of methods and constructors, see [Functions](functions.md#errors). For the use of a value that has been moved, see [Null and references](types/references.md#errors).
