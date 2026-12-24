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
- Functions, methods, structs, enums, fields and variables of a module can have attributes. A local variable cannot. Each attribute determines for which declarations it can be used; anywhere else it is a compile error.

These attributes exist:

| Attribute | Meaning |
|---|---|
| `@external_host` | the function is implemented by the host, see [External functions](functions.md#external-functions) |
| `@external_c` | the function is implemented in a C library, see [External functions](functions.md#external-functions) |

`@external_host` has no arguments. `@external_c` has these:

| Argument | Type | Required | Meaning |
|---|---|---|---|
| `library` | `string` | yes | the C library |
| `name` | `string` | no | the name of the function in that library, if it is not the same as in Shade |
| `platform` | `string` | no | the platform for which this attribute holds: `"macos"` or `"windows"` |

None of these can be empty or null. `@external_c` can be repeated for one function, see [Libraries for each platform](functions.md#libraries-for-each-platform).

Both attributes can only be used for a function in a module, and not together for the same function.

There are no other attributes. An unknown name is a compile error, and a program cannot define its own attributes.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Unknown attribute | The name after `@` is not in the table above | compile |
| Attribute is given twice | A declaration has the same attribute more than once. For `@external_c`: more than once for the same platform, or more than once without a platform. | compile |
| Unknown platform | The `platform` of `@external_c` is not one of the platforms that exist | compile |
| Attribute in the wrong place | An attribute is not directly before a declaration | compile |
| Attributes do not fit together | A function has both `@external_host` and `@external_c` | compile |
| Attribute does not fit the declaration | The attribute cannot be used for this kind of declaration, such as `@external_c` before a struct | compile |
| Argument without a name | An argument is written as a value only, as in `@external_c("libc")` | compile |
| Argument is given twice | An attribute has the same argument more than once | compile |
| Argument is not constant | The value of an argument is not a constant expression | compile |
| Wrong arguments | An argument is unknown, has the wrong type, or is required and missing, such as `@external_c` without a library | compile |
| Empty argument | The `library`, `name` or `platform` of `@external_c` is an empty text or null | compile |

For the declaration that belongs to `@external_host` and `@external_c`, see [Functions](functions.md#errors).
