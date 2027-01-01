# Functions

## Defining a function

```shade
func add(i32 a, i32 b) -> i32 {
    return a + b;
}

func do_nothing() {
}
```

```ebnf
function_definition = "func" identifier [ generic_parameters ]
                      "(" [ parameter { "," parameter } ] ")"
                      [ "->" type_expression ]
                      block ;

parameter           = type_expression identifier [ ( "=" | ":=" ) expression ] ;
```

- A function can be defined in the global module, in a module, or in a struct. In a struct it is a [method](structs.md#methods).
- The name must be a valid [identifier](lexical-structure.md#identifiers).
- The body is required, except for [external functions](#external-functions). There are no forward declarations, and none are needed, because declaration order does not matter.
- Functions cannot be defined inside other functions. Use a [lambda](#functions-as-values) instead.

## Parameters

- Every parameter has a type and a name.
- Parameters are separated by a comma. An empty parameter, as in `func a(,)`, is an error.
- A comma after the last parameter is not allowed. This holds for every list in Shade, including arguments, enums, arrays and initializer lists.
- Parameters can be used in the body as variables.

### Passing arguments

An argument is passed to an ordinary parameter as with `=`: the function gets its own copy. It can change the copy without affecting the caller. Use `const ref` to avoid copying something large. A dynamic array is a reference, so a `T[]` parameter never copies the elements, and the function can change them. For a fixed array, a `T[]` parameter avoids the copy too.

```shade
func f(string text) {
    text += "!";                    // changes only this variable
}

func g(const ref scene s) { }       // no copy of a large struct
```

The compiler can leave out a copy if this makes no visible difference.

A `ref` parameter refers to the argument, without any notation in the call. A move is marked with `<-` before the argument, because the variable cannot be used afterwards.

```shade
func change(ref point p) { }
func store(owned ref node n) { }

change(a);          // can change a
store(<- b);        // b cannot be used after this
store(b);           // error: a move is required
store(make());      // ok: the result of a call is not a variable, so no <- is needed
```

An argument is [converted](types/conversions.md#automatic-conversions) to the type of an ordinary parameter if needed. This also works for `const ref`, which then refers to a temporary value. For `ref`, `owned ref` and `ptr`, the underlying type of the argument must be the same, because a change to a temporary value would be lost. For the same reason, a literal or a calculated value cannot be passed to a `ref` parameter. A `const` variable can only be passed to a reference parameter that is `const` too, see [Modifiers](types/type-expressions.md#modifiers).

```shade
func show(const ref string text) { }
func increase(ref i64 x) { }

i32 a = 1;
show(a);            // text refers to the text "1"
increase(a);        // error: a is not an i64
increase(5);        // error: a literal is a temporary value

const i64 b = 1;
increase(b);        // error: b is const
```

An integer literal for a `ptr` parameter is a raw address, as it is after [`:=`](types/references.md#assigning-to-references):

```shade
func write(ptr i64 target) { }

write(0xFFFF0000);  // a raw address
write(a + 8);       // error: write ptr(a + 8)
```

This holds for every type of `ptr`. A calculated address needs `ptr(...)`, and any other temporary value that is not a new struct value is an error, also for a `const ptr`.

`<-` also works for an ordinary parameter. The argument is then moved instead of copied.

### Default values

The last parameters of a function can have a default value. Their arguments can then be left out, from the end.

```shade
func open(string path, bool write = false) { }

open("a.txt");          // write is false
open("a.txt", true);
```

- After a parameter with a default value, every following parameter needs one too.
- A default value is a constant expression, the same as the value of an argument of an [attribute](attributes.md): anything that the compiler can calculate. It can use [constants](variables.md#constants) of a module, but not other parameters, fields or function calls. A [`sizeof`](expressions.md#size-of-a-type) can name another parameter or field, because it only uses the type, and never the value.
- A `ref` parameter can have a new value as its default value, as in `const ref part p := { }`. It is released after the call. In a list, a `ref`, `ptr` or `T[]` cannot refer to something new, as in `viewer v = { f := { id = 1 } }`, just as for the default value of a [field](structs.md#fields).
- An [initializer list](structs.md#creating-a-struct-value) and a [list with the elements of an array](types/arrays.md#arrays) are constant expressions if every value in them is one. The type of the parameter determines the type of the list.
- A [new array](types/arrays.md#arrays) such as `i32[10]` is a constant expression if every size is one, and no constructor is needed for its elements.
- A default value follows the same rules as an argument that is [passed](#passing-arguments) to that parameter, also for a `ref` or `ptr`.
- The operator is the same as in every other [declaration](types/references.md#in-a-declaration): `=` for a value, and `:=` for a `ref`, `ptr` or dynamic array.
- If a call matches an overload without missing arguments and also one with default values, the overload without missing arguments is chosen.

```shade
func show(const ref string text := "x") { } // ok: refers to a temporary value
func change(ref point p := null) { }        // ok
func increase(ref i64 x := 5) { }           // error: a literal is a temporary value
func write(ptr i64 target := 0xFFFF0000) { } // ok: a raw address
func clear(ref point p = null) { }          // error: use :=
func sum(i32[] values := { 1, 2 }) { }      // ok
func draw(point p = { x = 1, y = 2 }) { }   // ok
func read(u8[] buffer := u8[1024]) { }      // ok
func pad(i32 x, u64 width = sizeof(x)) { }  // ok: only the type of x is used
func fill(i32[] values := { next() }) { }   // error: the result of a call is not constant
```

## Return type

- The return type follows the parameters, after `->`.
- Without `->`, the function returns no value.
- A value is returned with the [`return`](statements.md#return) statement.
- After `->`, a type is required. `func a() -> { }` is a compile error.

A function with a return type must end with `return` or [`exit`](statements.md#ending-the-program) on every path. Otherwise it is a compile error. A loop does not count as a path that always returns, except `while (true)` without a `break`.

```shade
func a(i32 x) -> i32 {
    if (x > 0) {
        return 1;
    }
}                       // error: no return if x <= 0
```

## Calling a function

```shade
i32 total = add(1, 2 * 3);
geometry::area(10, 20);
```

- Each argument is an [expression](expressions.md). Arguments are separated by a comma.
- An argument cannot contain an assignment or a declaration.
- The function can be named by a [path](modules.md#paths).
- In a release build, the code of a function with [`@macro`](attributes.md#macros) is put at the place of its calls. A function that the program does not use is removed, unless it has [`@preserve`](attributes.md#functions-that-stay).
- If functions call each other so deeply that there is no room left for another call, it is a runtime error. All calls together can use 768 KiB of memory, on every platform.

## Overloading

Functions, methods and constructors can share a name if their parameter types differ.

```shade
func print(i32 value) { }
func print(string value) { }
```

The overload for a call is chosen as follows:

1. Only overloads to which every argument can be [converted automatically](types/conversions.md#automatic-conversions) are considered.
2. The overload with the best conversions is used, in this order:
   1. exactly the same type; a number literal counts as its [default type](types/conversions.md#types-of-literals), and [`ptr(...)`](types/references.md#raw-addresses) as every type of `ptr`
   2. an [alias](types/aliases.md#conversions) to its original type, or the other way around
   3. a number to a number type in which it always fits; for a literal, a type in which its value fits
   4. any other conversion between numbers and `bool`, and conversions to `bool`
   5. a conversion to `string`, also of a `char`
   6. an integer literal as a raw address, for a `ptr` parameter
   7. a [new object](structs.md#objects-with-their-own-memory) for a `ref` parameter, which only borrows it. An `owned ref` parameter is therefore better.
3. With several arguments, an overload is better if it is at least as good for every argument, and better for at least one.
4. If no overload matches, or if none is better than all others, it is a compile error.

An [initializer list](structs.md#creating-a-struct-value) without a name fits a parameter of which the type is a struct without a constructor, if that struct has all fields in the list, and the list leaves out no field without a default value. It then counts as exactly the same type. The types of the values in the list play no part. If several overloads remain, the name of the struct must be written.

A [list with the elements of an array](types/arrays.md#arrays) fits a parameter of the type `T[]`, or `T[n]` if it has exactly `n` elements, if every element can be converted to `T`. It counts as the worst of the conversions of its elements, and an empty list counts as exactly the same type. If several overloads remain, store the list in a variable with a type first.

A character literal counts as a `char`. Only if no overload can be used in that way, it counts as an integer literal, but never as a raw address. `print('b')` therefore chooses `print(char)` or `print(string)` before `print(i32)`.

For generic functions, see [Overloading](generics/calls.md#overloading) in the chapter on generics.

```shade
func show(i32 value) { }
func show(i64 value) { }

show(10);       // i64: the default type of the literal

i16 b = 1;
show(b);        // error: both overloads are equally good
show(i32(b));   // i32

struct point { i32 x; i32 y; }
struct size { i32 width; i32 height; }

func draw(point p) { }
func draw(size s) { }

draw({ x = 1, y = 2 }); // point: size has no field x

func sum(i32[] values) { }
func sum(string[] values) { }
func sum(i32[3] values) { }

sum({ 1, 2 });          // i32[]: better than string[], and i32[3] needs 3 elements
sum({ 1, 2, 3 });       // error: i32[] and i32[3] are equally good

func print(i32 value) { }
func print(string value) { }

f64 f = 1.5;
print(10);      // i32: the literal fits, which is better than string
print(f);       // i32: rounded to 2, which is better than string
print(1.5);     // string: a floating-point literal cannot become an integer
```

## Functions as values

A function can be stored in a variable and passed to another function. A lambda defines a function without a name inside an expression.

```shade
func apply(ref func(i32) -> i32 f, i32 x) -> i32 {
    return f(x);
}

func twice(i32 x) -> i32 { return x * 2; }

apply(twice, 5);                                // 10
apply((i32 x) -> i32 { return x + 1; }, 5);     // 6
```

- A function or lambda is always passed as a `ref`. Its type is therefore always written with `ref`: `ref func(i32) -> i32`.
- A parameter of a lambda cannot have a default value: a lambda is only called through its type, which does not contain default values.
- A C function with a parameter that is a `T[n]` cannot be used as a value. C [gets the address](#exchanging-values-with-c) of the array itself in an ordinary call, but a call through a value passes a copy, as every call in Shade. What C writes there would be lost. Declare the parameter as a `T[]`: that is the same for C.
- A function that shares its name with other functions cannot be used as a value. The required type is not used to choose one, so it is a compile error. Use a lambda that calls the right one instead.
- Internally, a lambda refers to a struct with a predefined interface: a method with the parameters and return type of the lambda, and a way to release the struct without knowing which lambda it belongs to. That struct also owns the captured variables. See [Layout](types/layout.md#functions).

### Captured variables

A lambda can use the variables and parameters of the surrounding function. In a block of a module-level statement, it can use the variables of that block in the same way. A variable of a module can be used directly, so it is only captured if a capture list asks for a [copy](#fields-and-module-variables-in-a-capture-list).

- Without a capture list, every variable that the lambda uses is captured by reference. The only exception is a `ptr`, which is captured as a copy of its address, see [Capturing a reference](#capturing-a-reference).
- A capture list between `[` and `]`, before the parameters, states exactly what is captured: `ref a` captures by reference, and `a` captures a copy.
- With a capture list, nothing is captured automatically. Every variable that the lambda uses must be in the list. `[]` captures nothing.
- A variable can be in the list only once.
- A local [constant](variables.md#constants) does not have to be captured, because its value is known during compilation. It cannot be in a capture list. A `sizeof` [only uses the type](expressions.md#size-of-a-type) of a variable, a field or `this`, so these do not have to be captured for it either. All of this can also be used with a capture list that does not contain it.
- A parameter or local variable of a lambda cannot have the name of a variable or parameter around it that is still visible, the same as in a [nested block](variables.md#scope).
- A lambda can change its own copy. The change remains for the next call of that lambda, and the original variable does not change.
- `this` can only be captured by reference, as `ref this`. See [`this` in a lambda](#this-in-a-lambda).

```shade
i32 a = 1;
i32 b = 2;

(i32 x) -> i32 { return a + b + x; }                // a and b by reference
[a, ref b](i32 x) -> i32 { return a + b + x; }      // a copy of a, b by reference
[a](i32 x) -> i32 { return a + b + x; }             // error: b is not in the list
```

A variable cannot be moved into a lambda: `[<- a]` is an error. Pass something that is owned as an argument instead.

```shade
i32 n = 0;
ref func() -> i32 next := [n]() -> i32 { n += 1; return n; };

next();     // 1
next();     // 2
n;          // 0
```

### Fields and module variables in a capture list

A capture list can also contain a field of the struct that the lambda is in, or a variable of a module. Both are written with their name only, without a path or `this`.

| In the list | Meaning |
|---|---|
| `total`, a field | a copy of the current value of the field |
| `ref total`, a field | a reference to that field, without access to the rest of `this` |
| `m`, a variable of a module | a copy of its current value, so the lambda does not see later changes |
| `ref m`, a variable of a module | an error: the variable can be used directly |

In the lambda, the name means what was captured. `this.total` is always the field of the object itself, and needs `ref this`.

```shade
i32 level = 1;

struct counter {
    i32 total = 0;

    func start() {
        ref func() -> i32 f := [total, level]() -> i32 { return total + level; };
        total = 5;
        level = 2;
        f();        // 1: both are copies from before the changes
    }
}
```

### Capturing a reference

A variable that is a reference itself is captured as follows:

| Variable | Without a capture list, or with `ref a` | With `a` |
|---|---|---|
| `ref T`, `owned ref T` | a `ref` to the same value | the normal rules for a [copy](structs.md#copying-and-moving) |
| `const ref T` | a `const ref` to the same value | the normal rules for a copy |
| `T[]`, `owned T[]` | a `T[]` that refers to the same array. It is `const` if the array can only be [lent](types/arrays.md#ownership) as `const`. | for a `T[]`, the same. For an `owned T[]`, an error. |
| `ptr T`, `const ptr T` | without a list: a copy of the address. `ref a` is an error, because `ref ptr` [does not exist](types/type-expressions.md#modifiers). | a copy of the address |

An `owned ref func` cannot be captured as a copy, because a lambda cannot be copied, and an `owned T[]` cannot, because the copy would need an owner too. Use `ref a`.

The lambda refers to the value, and not to the variable. If the variable gets another address with `:=` afterwards, the lambda still uses the old one. A `:=` inside the lambda does not change the variable either.

A variable that is not a reference itself does not become one in the lambda. For an `i32 a` that is captured by reference, `a = 5` changes the variable, and `a := b` is an error, the same as outside the lambda. The same holds for `<-`, and for a field that is captured with `ref`.

```shade
i32 a = 1;
i32 b = 2;
ref i32 r := a;

ref func() -> i32 f := () -> i32 { return r; };
r := b;
f();        // 1: the lambda still refers to a
```

### `this` in a lambda

In a method, constructor or destructor, `this` in a lambda is the object of that method, and not the lambda itself. It is captured by reference. The same happens if the lambda uses a field or method of the struct by its name, without `this`.

With a capture list, `ref this` must be in the list. Without it, the lambda cannot use `this`, or a field or method by its name. Only a field that is [in the list itself](#fields-and-module-variables-in-a-capture-list) can then be used.

```shade
struct counter {
    i32 total = 0;

    func add_all(i32[] items) {
        each(items, (i32 x) { total += x; });               // this by reference
        each(items, [ref this](i32 x) { total += x; });     // the same
        each(items, [](i32 x) { total += x; });             // error: this is not in the list
        each(items, [this](i32 x) { total += x; });         // error: this cannot be copied
    }
}
```

A lambda can use the private members of the struct around it, just as the method can.

### Lifetime of a lambda

A lambda exists until the end of the block that creates it. To keep it longer, for example to return it or to store it in a field, an `owned ref func` must own it. The normal rules for [`owned`](types/type-expressions.md#modifiers) then apply. A lambda is a new object, so it can be used in the same places as [`new`](structs.md#objects-with-their-own-memory): after `:=` or `<-`, as a field or argument, and after `return`. As for `new`, `:=` is the normal way to write it.

- An `owned ref func` keeps the lambda on the heap. If there is no memory left for it, that is a runtime error.
- A lambda that is passed directly in the condition or update of a loop only exists until that condition or update is done, see [`for`](statements.md#for).
- A function that returns a `ref func` without `owned` cannot return a lambda that it creates, because that no longer exists after the function.

If a function has an overload with a `ref func` parameter and one with an `owned ref func` parameter, both fit a lambda equally well, so the call is ambiguous.

A lambda can also be called immediately: `(i32 x) -> i32 { return x * 2; }(5)` is 10.

```shade
func adder(i32 n) -> owned ref func(i32) -> i32 {
    return [n](i32 x) -> i32 { return x + n; };
}

owned ref func(i32) -> i32 f <- adder(5);
f(1);               // 6

owned ref func() g := () { };   // ok: g owns the lambda
var h := () { };                // ref func(): exists until the end of the block
owned ref func(i32) -> i32 t := twice;  // error: there is nothing to own
```

A variable that is captured by reference must still exist when the lambda is called. Capture copies in a lambda that outlives its function.

## External functions

A function that is implemented outside Shade is declared without a body, with an [attribute](attributes.md) that tells where it comes from.

| Attribute | Implemented by | Declared with |
|---|---|---|
| `@external_host` | the program that runs Shade (the host) | `func` |
| `@external_c` | a C library | `ref func` |

```shade
@external_host
func print(const ref string text);

@external_c(library = "libc")
ref func abs(i32 value) -> i32;

@external_c(library = "libm", name = "cos")
ref func cosine(f64 x) -> f64;

print("hello");
i32 a = abs(-5);
```

- A C function is declared as a `ref func`, because it is stored in a function pointer internally.
- The argument `library` of `@external_c` is the library, without the file extension of the platform. The argument `name` is the name of the function in that library. It can be left out if the name is the same as in Shade.
- An external function is called like any other function. Its parameters can have [default values](#default-values), and it can share its name with other functions.
- A function cannot have both attributes, and [`main`](modules.md#program-start) cannot be external.
- If the library or the function in it does not exist, it is a runtime error when the function is first called. A function that is never called is not reported.
- The host must supply every function with `@external_host`, with the same types. This is checked before the first statement of the program runs, also for a function that is never called.

### Libraries for each platform

The name of a library is used exactly as it is written. Only the file extension is added: `.dylib` on macOS and `.dll` on Windows. Many libraries have another name on each platform. The attribute can then be repeated, with the argument `platform`:

```shade
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func abs(i32 value) -> i32;
```

- The platforms are `"macos"` and `"windows"`.
- An attribute without `platform` holds for every platform that has no attribute of its own. There can be only one without it, and one for each platform.
- `name` can also be different for each platform.
- If no attribute fits the platform on which the program runs, that is the same runtime error as for a library that does not exist.
- The declaration is the same for every platform. If the types of a C function are different, such as those with a `long`, each platform needs a declaration of its own with another name in Shade.

The other examples in this chapter use the names of macOS.

A library is first searched in the folders that the [host](../runtime/host-interface.md#c-libraries) adds, and then where the operating system looks. The `shade` command adds the folder of the source file.

### Exchanging values with C

One rule decides how every value is passed: C receives exactly what is stored in memory, and nothing is converted or copied invisibly. A `ptr` is the type for an address in C. A `ref`, `string` and `T[]` belong to Shade, because they also have a length. As an argument of their own, only their address is passed, so that they can be used for a pointer in C.

| Shade | C | As a parameter | As a return type |
|---|---|---|---|
| numbers, `bool`, enums | the same value | yes | yes |
| struct | a copy of the struct | yes, if it can be [copied](structs.md#copying-and-moving) | yes, if it can be copied |
| `ptr T` | `T *` | yes | yes |
| `ptr ptr T` | `T **` | yes | yes |
| `ref T` | `T *` | yes, the address of the value | yes |
| `char` | | no: use `u8` for a `char` of C, and `u32` for a code point | no |
| `string` | `const char *` | yes, the address of the text itself | no, use `ptr u8` |
| `T[]`, `T[n]` | `T *` | yes, the address of the first element | no, use `ptr T` |
| `owned ref`, `owned T[]` | | no: C does not know ownership | no |
| [function types](#functions-as-values) | | no: a function value consists of two addresses | no |
| [SIMD types](types/simd.md), and every type with one in it | | no: platforms pass them in different ways. Use an array of numbers. | no |

Passing a function to C may be added later.

**Structs** have the same [layout](types/layout.md#layout) as in C. The struct in Shade must be the counterpart of the one in C. The compiler does not check this. A field that is a `ref`, `string`, `T[]` or function takes 16 bytes, so use a `ptr` field for a pointer in C. The choice between a copy and a pointer must match the C function as well. A struct with a destructor or an owned field cannot be passed or returned by value, because C does not know ownership. Use a `ref` or `ptr` for it.

**Arrays** can only be passed if their elements have the layout of C. The elements of a `string[]`, `ref node[]`, `i32[][]` and `ref func()[]` consist of two parts, so such a parameter is a compile error. Use an array of `ptr` instead, see [Lists of addresses](#lists-of-addresses). The length is not passed. Use a separate parameter if C needs it.

**Strings** can be passed directly, because a [null character is always stored after the text](types/primitive-types.md#strings). If the text itself contains `\0`, the string ends there for C. Its size in bytes is `byte_length(s)`, because C does not count characters. C may only read the text, because other strings can use the same one. This is not checked. If C must write to memory, pass an array of `u8`.

#### Texts from C

A text that C returns is a `ptr u8`. [`string(...)`](types/conversions.md#texts-of-c) copies it. The original can then still be released, if the C function requires that. Shade never does this.

```shade
@external_c(library = "libc")
ref func getenv(string name) -> ptr u8;

string home = string(getenv("HOME"));
```

#### Results through a parameter

Many C functions store an address in a variable of the caller, through a `T **`. The parameter is a `ptr ptr T`, and the argument a variable with the type `ptr T`:

```shade
@external_c(library = "libsqlite3")
ref func sqlite3_open(string path, ptr ptr sqlite3 result) -> i32;

@external_c(library = "libsqlite3")
ref func sqlite3_exec(ptr sqlite3 db, string sql, ptr ptr u8 message) -> i32;

@external_c(library = "libsqlite3")
ref func sqlite3_free(ptr u8 text);

ptr sqlite3 db;
sqlite3_open("a.db", db);           // C stores an address in db

ptr u8 raw;
sqlite3_exec(db, sql, raw);         // C stores an address in raw
string message = string(raw);       // a copy
sqlite3_free(raw);                  // the original
```

#### Lists of addresses

An array of `ptr` has the layout of a list of addresses in C. [`ptr(...)`](types/references.md#the-bare-address-of-a-string-or-array) gives the address of a text:

```shade
@external_c(library = "libc")
ref func execv(string path, const ptr u8[] arguments) -> i32;

const ptr u8[3] arguments = {ptr("ls"), ptr(option), null};
execv("/bin/ls", arguments);        // a char ** in C
```

- The program decides whether the list ends with a null.
- C can keep the address of the list, as long as the array and the texts exist.
- The parameter can be a `ptr T[]` or a `ptr ptr T`, which are both a `T **`. An array can only be passed to the first one. `ptr(arguments)` gives the address for the second one.

#### Variable arguments

Some C functions accept any number of arguments, such as `printf`. The declaration then has `...` as its last parameter:

```shade
@external_c(library = "libc", platform = "macos")
@external_c(library = "msvcrt", platform = "windows")
ref func printf(string format, ...) -> i32;

i32 count = 5;
printf("%d and %f\n", count, 1.5);
```

- `...` is only allowed with `@external_c`, and after at least one other parameter.
- The arguments for `...` have no type to convert to. Each one has its own type, and a number literal its [default type](types/conversions.md#types-of-literals). A character literal is a number here. The literal `5` is therefore an `i64`. Write `i32(5)` if C expects an `int`.
- C itself converts such arguments, so Shade does the same: an `f32` becomes an `f64`, and a `bool` and an integer smaller than 32 bits become an `i32`. This is the only exception to the rule that nothing is converted.
- Every type that can be a parameter for C is allowed. A `string` or array passes its address, and a `ref` the value that it refers to. `null` is an address of 0. For the address of any other value, such as a number or a struct, use a `ptr` variable:

  ```shade
  ptr i32 address := count;
  scanf("%d", address);
  ```

- [`ptr(...)`](types/references.md#raw-addresses) means the same as everywhere else. `ptr(count)` is therefore not the address of `count`, but uses the number in it as a raw address.
- A variable with an owner, such as an `owned ref` or `owned T[]`, passes its value or address in the same way, and stays the owner. A temporary value with an owner, such as the result of `new`, and a move are errors, because nothing would release the object after the call.
- The compiler cannot check whether the arguments are what C expects.
- For [overloading](#overloading), `...` does not count as a difference between two declarations. A function that needs its `...` for a call is only chosen if no other function matches. If several functions remain that need their `...`, only the parameters that all of them have are compared. The call is ambiguous if none is better:

  ```shade
  @external_c(library = "a")
  ref func log(i64 a, ...);
  @external_c(library = "a")
  ref func log(i64 a, i64 b, ...);

  log(1, 2);          // log(i64, i64, ...): it does not need its `...`
  log(1, 2, 3);       // error: ambiguous
  ```

- Such a function cannot be used [as a value](#functions-as-values), because its type would not contain the `...`.

### Exchanging values with the host

The host knows how Shade stores its values, which a C library does not. A function with `@external_host` therefore follows the rules of a function in Shade. Only its body is written elsewhere.

- Every type can be used, for the parameters and for the return type, except for a type with a [SIMD value](types/simd.md) in it: also `string`, `T[]`, `string[]`, `owned ref` and [function types](#functions-as-values).
- Every value is passed as to a function in Shade. A `string`, `T[]` or `ref` therefore includes its length. The host never receives only the address, as C does.
- The rules for ownership are the same. A returned `string` is a new one that belongs to the caller. An `owned ref` parameter belongs to the host after the call, and a returned `owned ref` to the caller.

```shade
@external_host
func read_line() -> string;

@external_host
func read_lines(const ref string path) -> owned string[];

@external_host
func on_click(owned ref func(i32, i32) handler);

string line = read_line();
owned string[] lines <- read_lines("a.txt");
on_click((i32 x, i32 y) { print(line); });
```

The table and the limits of [Exchanging values with C](#exchanging-values-with-c) do not hold for the host.

If a host function fails, it can stop the program with a runtime error. How the host is written is described in [Host interface](../runtime/host-interface.md).

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Missing body | A function without an attribute for external functions has no body | compile |
| Function in a function | A function is defined inside another function | compile |
| Invalid parameter | A parameter has no type or no name, or is empty, as in `func a(,)` | compile |
| Comma after the last item | A list of parameters or arguments ends with a `,` | compile |
| Parameter without a default value | A parameter follows one that has a default value, but has none itself | compile |
| Default value is not constant | A default value uses another parameter, a field, a function call or anything else that the compiler cannot calculate | compile |
| Default value without an owner | A list in the default value of a parameter contains a `ref`, `ptr` or `T[]` that refers to something new | compile |
| Default value does not fit | A default value could not be passed as an argument to its parameter, as in `ref i64 x := 5` | compile |
| Missing return type | There is no type after `->` | compile |
| Missing `return` | A path of a function with a return type does not end with `return` or `exit` | compile |
| Function already exists | Two functions with the same path have the same parameter types | compile |
| Assignment in an argument | An argument contains an assignment or a declaration | compile |
| Wrong number of arguments | A call has more arguments than there are parameters, or leaves out an argument without a default value | compile |
| Function is too large | A function, or all module-level statements together, has more than the [largest size](../compiler/code-generation/limits.md) | compile |
| Program is too large | All functions together have more than the largest size | compile |
| Calls are too deep | There is no room left for another call, for example because a function keeps calling itself | runtime |
| Argument does not convert | An argument cannot be [converted automatically](types/conversions.md#automatic-conversions) to the type of an ordinary or `const ref` parameter | compile |
| Argument has another type | An argument for a `ref`, `owned ref` or `ptr` parameter has another underlying type. An integer literal for a `ptr` parameter is a raw address, and not an error. A `ptr T` for a `ptr ptr T` parameter gives the address of the variable, see [Pointers to pointers](types/references.md#pointers-to-pointers). | compile |
| Argument is a temporary value | An argument for a `ref` parameter that is not `const`, or for a `ptr` parameter, is a literal or another temporary value that is not a new struct value. An integer literal for a `ptr` is allowed. | compile |
| Argument is `const` | A `const` variable is passed to a `ref` or `ptr` parameter that is not `const` | compile |
| Argument is not moved | An argument for an `owned ref` parameter is a variable without `<-` before it | compile |
| No matching overload | Several functions have the name, and the arguments do not fit any of them | compile |
| Ambiguous call | Several overloads fit, and none is better than all others | compile |
| Function type without `ref` | The type of a function is written without `ref`, as in `func(i32) -> i32 f` | compile |
| Overloaded function as a value | A function that shares its name with other functions is used as a value | compile |
| Variable is not captured | A lambda with a capture list uses a variable of the surrounding function or block that is not in the list. For `this`, also if it uses a field or method by its name. | compile |
| `this` is captured as a copy | A capture list contains `this` without `ref` | compile |
| Unknown variable in a capture list | A capture list contains a name that is not a variable, parameter or field that can be used around the lambda, such as that of a function | compile |
| Constant in a capture list | A capture list contains a constant | compile |
| Module variable is captured by reference | A capture list contains `ref` before a variable of a module | compile |
| Name is used around the lambda | A parameter or local variable of a lambda has the name of a visible variable or parameter around it | compile |
| Default value in a lambda | A parameter of a lambda has a default value | compile |
| Variable is captured twice | A capture list contains the same variable, or `this`, more than once | compile |
| `ptr` is captured by reference | A capture list contains `ref` before a variable that is a `ptr` | compile |
| Move into a lambda | A capture list contains a move, as in `[<- a]` | compile |
| Copy in a capture list is not possible | A variable is captured as a copy, and its type cannot be [copied](structs.md#copying-and-moving), or it is an `owned ref func` or an `owned T[]` | compile |
| Lambda or captured variable no longer exists | A lambda is called after the end of its block without an `owned ref func` that owns it, or after a variable that it captured by reference has been released. See [Using a released object](structs.md#using-a-released-object). | compile, not checked |
| External function with a body | A function with `@external_host` or `@external_c` has a body | compile |
| Wrong declaration of an external function | A function with `@external_c` is not declared with `ref func`, or one with `@external_host` is not declared with `func` | compile |
| Array or string from C | A function with `@external_c` has an array or a `string` as its return type, also with `ref` | compile |
| Array without the layout of C | A parameter of a function with `@external_c` is an array with elements that are a `ref`, a `string`, a dynamic array or a function | compile |
| Type cannot be exchanged | A parameter or the return type of a function with `@external_c` is a `char`, also behind a `ref` or `ptr` or as an element, an `owned ref`, a function type, or a struct that cannot be [copied](structs.md#copying-and-moving) | compile |
| External `main` | `main` in the global module has `@external_c` or `@external_host` | compile |
| Wrong place of `...` | `...` is not the last parameter, is the only one, or belongs to a function without `@external_c` | compile |
| Argument for `...` without a type | An argument for `...` is something that has no type of its own, such as a list without a name. `null` and `ptr(...)` are allowed. | compile |
| Argument for `...` cannot be exchanged | The type of an argument for `...` cannot be a parameter for C, or the argument is a temporary value with an owner or a move of one | compile |
| Function with `...` as a value | A function with variable arguments is used as a value | compile |
| C function with a `T[n]` as a value | A function with `@external_c` that has a parameter with a fixed array is used as a value | compile |
| No memory left | There is no memory left for a lambda with an `owned ref func` that owns it | runtime |
| Too many values for C | A function with `@external_c` has more than 32 parameters, or is called with more than 32 arguments. A struct that is passed by value counts as 4 of them, and so does one that is returned. | compile |
| C function not found | A function with `@external_c` is called, and the library or the function in it does not exist, or no attribute fits the platform | runtime |
| Host does not fit the program | The host does not supply a function with `@external_host`, or a function, struct or enum of the host is different from the one in Shade | runtime, before the first statement |
| Host function fails | A function of the host reports an error | runtime |

Not checked: whether a struct has the same layout as its counterpart in C.

For the value after `return`, see [Statements](statements.md#errors). For an unknown function, see [Modules](modules.md#errors). For generic functions, see [Calls to generic functions](generics/calls.md#errors). For the arguments of an attribute, see [Attributes](attributes.md#errors).
