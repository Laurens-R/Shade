# Attributes

An attribute adds information to a declaration.

```shade
@name
@name(first, second)
```

```ebnf
attribute = "@" identifier [ "(" [ expression { "," expression } ] ")" ] ;
```

- The name is an ordinary [identifier](lexical-structure.md#identifiers).
- The argument list is optional.
- Arguments are separated by a comma.
- An argument is a constant expression: anything that the compiler can calculate, such as a literal, the name of an enum value or `4 * 1024`.
- Attributes are placed directly before a declaration, also before `private`. A declaration can have several.
- Functions, methods, structs, enums, fields and variables can have attributes. Each attribute determines for which declarations it can be used; anywhere else it is a compile error.

These attributes exist:

| Attribute | Meaning |
|---|---|
| `@external_host` | the function is implemented by the host, see [External functions](functions.md#external-functions) |
| `@external_c(library)` `@external_c(library, name)` | the function is implemented in a C library, see [External functions](functions.md#external-functions) |

There are no other attributes. An unknown name is a compile error, and a program cannot define its own attributes.
