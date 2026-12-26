# Attributes

An attribute adds information to a declaration.

```shade
@name
@name(first = 1, second = "text")
```

```ebnf
attribute          = "@" identifier [ "(" [ attribute_argument { "," attribute_argument } ] ")" ] ;
attribute_argument = identifier "=" expression ;
```

- The name is an ordinary [identifier](lexical-structure.md#identifiers).
- The argument list is optional.
- Arguments are separated by a comma.
- Every argument has a name, which is always written. The arguments can be in any order, and each name can be used once.
- The value of an argument is a constant expression: anything that the compiler can calculate, such as a literal, the name of an enum value or `4 * 1024`.
- Attributes are placed directly before a declaration, also before `private`. A declaration can have several, but each one only once. Only `@external_c` can be repeated, for different platforms.
- Functions, methods, constructors, structs, enums, fields and variables of a module can have attributes. A local variable cannot. Each attribute determines for which declarations it can be used; anywhere else it is a compile error.

These attributes exist:

| Attribute | Meaning |
|---|---|
| `@external_host` | the function is implemented by the host, see [External functions](functions.md#external-functions) |
| `@external_c` | the function is implemented in a C library, see [External functions](functions.md#external-functions) |
| `@macro` | in a release build, the code of the function is put at the place of its calls, see [Macros](#macros) |

`@external_host` and `@macro` have no arguments. `@external_c` has these:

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
- It holds for each call with the name of the function, or for a constructor with the name of the struct. A constructor that runs for a [zero value](variables.md#zero-value) is called as if `()` was written, so it holds there too. A macro can also be used [as a value](functions.md#functions-as-values), and the [host](../runtime/host-interface.md#calling-shade) can call it. Those calls stay calls.
- A macro cannot call itself, directly or through other functions, because its code would never end. This is a compile error in every build, also if the macro is never used. Only calls as in the previous rule count. If a macro can only reach itself in another way, such as through a function value or a lambda, it is not an error, but its calls can stay calls, with the same warning as below.
- A macro cannot be an [external function](functions.md#external-functions), because its code is not in Shade.
- [`main`](modules.md#program-start) in the global module cannot be a macro. The language calls it, so the source has no call that could be replaced.
- Each call adds the code of the macro to the program. A large macro with many calls makes the program larger, and compiling slower.
- The variables of a macro can take room on the stack in each function that calls it, also when the call is not reached. A function that calls itself can therefore get the error for [calls that are too deep](functions.md#calling-a-function) earlier than in a debug build.
- A call stays a call if the function around it, or the program, would become too large, or if that function would need too much of the stack. The program still works, and the compiler gives a warning with the place of the call and the reason. The limits are in [Optimizer](../compiler/optimizer.md#macros).

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Unknown attribute | The name after `@` is not in the table above | compile |
| Attribute is given twice | A declaration has the same attribute more than once. For `@external_c`: more than once for the same platform, or more than once without a platform. | compile |
| Unknown platform | The `platform` of `@external_c` is not one of the platforms that exist | compile |
| Attribute in the wrong place | An attribute is not directly before a declaration | compile |
| Attributes do not fit together | A function has more than one of `@external_host`, `@external_c` and `@macro` | compile |
| Attribute does not fit the declaration | The attribute cannot be used for this kind of declaration, such as `@external_c` before a struct, or `@macro` before a destructor | compile |
| Argument without a name | An argument is written as a value only, as in `@external_c("libc")` | compile |
| Argument is given twice | An attribute has the same argument more than once | compile |
| Argument is not constant | The value of an argument is not a constant expression | compile |
| Wrong arguments | An argument is unknown, has the wrong type, or is required and missing, such as `@external_c` without a library | compile |
| Empty argument | The `library`, `name` or `platform` of `@external_c` is an empty text or null | compile |
| Macro `main` | `main` in the global module has `@macro` | compile |
| Macro calls itself | A function with `@macro` calls itself, directly or through other functions | compile |

For the declaration that belongs to `@external_host` and `@external_c`, see [Functions](functions.md#errors).
