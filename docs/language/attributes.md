# Attributes

An attribute adds information to a declaration.

```shade
@name
@name(first = 1, second = "text")
@name(type)
```

```ebnf
attribute          = "@" identifier [ "(" ( type_expression | [ attribute_argument { "," attribute_argument } ] ) ")" ] ;
attribute_argument = identifier "=" expression ;
```

- The name is an ordinary [identifier](lexical-structure.md#identifiers).
- The argument list is optional.
- Arguments are separated by a comma.
- Every argument has a name, which is always written. The arguments can be in any order, and each name can be used once.
- The value of an argument is a constant expression: anything that the compiler can calculate, such as a literal, the name of an enum value or `4 * 1024`.
- One attribute, `@alias`, has a type between the parentheses instead of arguments. That type has no name.
- Attributes are placed directly before a declaration, also before `private`. A declaration can have several, but each one only once. Only `@external_c` can be repeated, for different platforms.
- Functions, methods, constructors, structs, enums, fields and variables of a module can have attributes. A local variable cannot. Each attribute determines for which declarations it can be used; anywhere else it is a compile error.

These attributes exist:

| Attribute | Meaning |
|---|---|
| `@external_host` | the function is implemented by the host, see [External functions](functions.md#external-functions) |
| `@external_c` | the function is implemented in a C library, see [External functions](functions.md#external-functions) |
| `@macro` | in a release build, the code of the function is put at the place of its calls, see [Macros](#macros) |
| `@preserve` | a release build keeps the function, or everything of the struct, also if nothing uses it, see [Functions that stay](#functions-that-stay) |
| `@test` | the function is a test, which the command can run, see [Tests](#tests) |
| `@alias(type)` | the struct gives names to the elements of a built-in type, see [Aliases](types/aliases.md) |

`@external_host`, `@macro`, `@preserve` and `@test` have no arguments. `@external_c` has these:

| Argument | Type | Required | Meaning |
|---|---|---|---|
| `library` | `string` | yes | the C library |
| `name` | `string` | no | the name of the function in that library, if it is not the same as in Shade |
| `platform` | `string` | no | the platform for which this attribute holds: `"macos"` or `"windows"` |

None of these can be empty or null. `@external_c` can be repeated for one function, see [Libraries for each platform](functions.md#libraries-for-each-platform).

`@external_host` and `@external_c` can only be used for a function in a module, and not together for the same function.

There are no other attributes. An unknown name is a compile error, and a program cannot define its own attributes.

## Macros

A function with `@macro` is a *macro*: in a release build, its code is put at the place of each call, so that the call itself takes no time. Use it for small pieces of code that are used in many places, such as calculations.

```shade
@macro
func square(f64 x) -> f64 {
    return x * x;
}

struct vector {
    f64 x;
    f64 y;

    @macro
    func length_squared() -> f64 {
        return square(x) + square(y);
    }
}

vector v = { x = 3.0, y = 4.0 };
f64 a = v.length_squared();     // no call is left in a release build
```

The compiler also does this with other small functions, if that seems faster. With a macro, it does so for every call, except in the cases below.

- Functions, methods and constructors can be a macro. A destructor cannot, because it is never called in the source.
- In every other way, a macro is an ordinary function. Its arguments are calculated once and in order, its variables are its own, and it can be `private`, generic or [overloaded](functions.md#overloading). An error at runtime has the line in the macro.
- A debug build keeps the calls. The results are the same.
- It holds for each call with the name of the function, or for a constructor with the name of the struct. A constructor that runs for a [zero value](variables.md#zero-value) is called as if `()` was written, so it holds there too. A macro can also be used [as a value](functions.md#functions-as-values), and the [host](../runtime/host-interface.md#calling-shade) can call it if it is [still there](../runtime/host-interface.md#what-a-release-build-removes). Those calls stay calls.
- A macro cannot call itself, directly or through other functions, because its code would never end. This is a compile error in every build, also if the macro is never used. Only calls as in the previous rule count. If a macro can only reach itself in another way, such as through a function value or a lambda, it is not an error, but its calls can stay calls, with the same warning as below.
- A macro cannot be an [external function](functions.md#external-functions), because its code is not in Shade.
- [`main`](modules.md#program-start) in the global module cannot be a macro. The language calls it, so the source has no call that could be replaced.
- Each call adds the code of the macro to the program. A large macro with many calls makes the program larger, and compiling slower.
- The variables of a macro can take room on the stack in each function that calls it, also when the call is not reached. A function that calls itself can therefore get the error for [calls that are too deep](functions.md#calling-a-function) earlier than in a debug build.
- A call stays a call if the function around it, or the program, would become too large, or if that function would need too much of the stack. The program still works, and the compiler gives a warning with the place of the call and the reason. The limits are in [Optimizer](../compiler/optimizer.md#macros).

## Functions that stay

A release build removes every function, method and constructor that the program does not use. With `@preserve`, a function or a complete struct stays:

```shade
@preserve
func update(f64 seconds) {
    // only called by the host
}

func helper() {
    // not used, so it is not in a release build
}
```

- Everything that the function uses is preserved with it, without an attribute of its own, see [What is preserved with it](#what-is-preserved-with-it).
- Use it for a function that the [host](../runtime/host-interface.md#calling-shade) finds by its path. The host cannot find a `private` function, also not with `@preserve`.
- It can be used for functions in a module and for [structs](#structs-that-stay). It cannot be used for a single method, constructor or destructor: either everything of a struct is preserved, or nothing.
- It can be combined with [`@macro`](#macros). The code of the function is then still put at the place of its calls, and the function itself stays too. The same holds for a small function without `@macro`.
- A [generic](generics/declarations.md) function only exists for the types with which the source uses it. `@preserve` keeps each of these, but makes no new ones.
- It cannot be used for an [external function](functions.md#external-functions), because its code is not in Shade.
- It changes nothing in a debug build, which keeps every function.

### Structs that stay

With `@preserve` before a struct, all its constructors and methods stay, also those that are `private`. Its destructor and the code for its [zero value](variables.md#zero-value) stay as well:

```shade
@preserve
struct enemy {
    string name;
    i32 health;

    constructor(string name) {
        this.name = name;
        health = 100;
    }

    func hit(i32 damage) {
        health -= damage;
    }
}
```

- Use it for a struct that the [host](../runtime/host-interface.md#creating-values) creates itself. Every way to create a value then works as in a debug build.
- Everything that the struct uses is preserved with it, see [What is preserved with it](#what-is-preserved-with-it).
- The host cannot find a method by its path, also not in a preserved struct.
- For a generic struct, it holds for each type with which the source uses the struct. A method or constructor that is [never used for a type](generics/using-parameters.md) is not made for it, in any build.
- It can be combined with [`@alias`](types/aliases.md).

### What is preserved with it

`@preserve` also holds for everything that the function or struct uses. Only the first one needs the attribute:

```shade
struct weapon {
    i32 damage;

    func repair() { }               // preserved, because `soldier` has a `weapon`
}

@preserve
struct soldier {
    owned ref weapon first;
}

func apply_damage(i32 damage) { }   // preserved, because `attack` calls it

@preserve
func attack(const ref soldier target) {
    apply_damage(5);
}
```

| Preserved | What is preserved with it |
|---|---|
| a struct | every struct in the type of one of its fields, also a `private` one, and what its constructors, methods and destructor use |
| a function | every struct in the type of a parameter or of its result |
| a function | every struct of which it has an instance, such as a variable or a temporary value |
| a function | every function that it calls, and every function of which it uses the name as a value, also in a lambda in it |
| a function | the struct of every method and constructor that it calls |

- These are preserved as if they had `@preserve` themselves. All constructors and methods of such a struct therefore stay, and not only those that are used.
- This holds at any depth: what is preserved in this way passes it on as well. It also holds for functions and structs of a library.
- A type contains a struct as a value, as the elements of an array, and behind a `ref`, `ptr` or `owned`. The parameters and result of a function type do not count, because such a value contains no value of them.
- For a generic struct such as `list<weapon>`, both `list<weapon>` and `weapon` are preserved, because `list<weapon>` has a field that contains a `weapon`. Other types of `list` are not.
- It does not work the other way around: what uses a preserved function or struct is not preserved by that.
- The more a preserved function or struct uses, the more stays in the program. With `@preserve` before `main`, that is almost everything that the program uses.

## Tests

A function with `@test` is a *test*. [`shade --test`](../runtime/testing.md) runs the tests of a file or a folder, and shows which ones fail.

```shade
module geometry {
    @test
    func area_of_a_rectangle() {
        std::testing::expect_equal(area(3, 4), 12);
    }
}
```

- The function is in a module or in the global module. It has no parameters, no generic parameters and no return type. `main` in the global module cannot be a test.
- It can be `private`, and it can be in a `private` module.
- It cannot be combined with `@external_host`, `@external_c`, `@macro` or `@preserve`.
- The source cannot call it, or use it as a value. Put code that several tests need in an ordinary function.
- A test can be next to the code that it tests, or in another file that imports that code. A module can be [opened again](modules.md#defining-a-module) there, so that the test can use the `private` declarations of the module. The `private` members of a struct can only be used in that struct, also by a test.
- Every build checks the code of a test, and reports the errors in it. Only the program that the command makes for running tests contains it.

The module [`std::testing`](../runtime/standard-library/testing.md) has the functions that check a value.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Unknown attribute | The name after `@` is not in the table above | compile |
| Attribute is given twice | A declaration has the same attribute more than once. For `@external_c`: more than once for the same platform, or more than once without a platform. | compile |
| Unknown platform | The `platform` of `@external_c` is not one of the platforms that exist | compile |
| Attribute in the wrong place | An attribute is not directly before a declaration | compile |
| Attributes do not fit together | A function has more than one of `@external_host`, `@external_c` and `@macro`, or `@preserve` together with `@external_host` or `@external_c`, or `@test` together with any of these four | compile |
| Attribute does not fit the declaration | The attribute cannot be used for this kind of declaration, such as `@external_c` before a struct, `@macro` before a destructor, or `@preserve` before a method or a constructor | compile |
| Argument without a name | An argument is written as a value only, as in `@external_c("libc")` | compile |
| Argument is given twice | An attribute has the same argument more than once | compile |
| Argument is not constant | The value of an argument is not a constant expression | compile |
| Wrong arguments | An argument is unknown, has the wrong type, or is required and missing, such as `@external_c` without a library | compile |
| Empty argument | The `library`, `name` or `platform` of `@external_c` is an empty text or null | compile |
| Missing type | An attribute that needs a type has none, as in `@alias` and `@alias()` | compile |
| Macro `main` | `main` in the global module has `@macro` | compile |
| Macro calls itself | A function with `@macro` calls itself, directly or through other functions | compile |
| Invalid test | A function with `@test` has parameters, generic parameters or a return type, or is `main` in the global module | compile |
| Test is used | The source calls a function with `@test`, or uses it as a value | compile |

For the declaration that belongs to `@external_host` and `@external_c`, see [Functions](functions.md#errors). For the struct that belongs to `@alias`, see [Aliases](types/aliases.md#errors).
