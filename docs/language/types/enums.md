# User-defined types

A program can define two kinds of types: [structs](../structs.md) and enums.

## Enums

An enum is a fixed list of names, each with an integer value.

```shade
enum color {
    red,            // 0
    green,          // 1
    blue = 10
}

color c = color::red;
i32 n = i32(c);     // 0
i32 m = c;          // error: convert explicitly
```

- The first name has the value 0, and every other name the value of the previous one plus 1, unless a value is given.
- A given value is a constant expression with an integer value: literals, [`sizeof`](../expressions.md#size-of-a-type), integer [constants](../variables.md#constants), and calculations with these. The other names of the enum cannot be used in it, because an enum value is not a number.
- The value is stored as an `i32` by default. Another integer type can be given before the name: `enum u8 color { red, green }`. A value that does not fit in that type is a compile error.
- There is no comma after the last name.
- Two names in an enum cannot be the same. Two names can have the same value.
- An enum is a type of its own. It only mixes with numbers through an explicit [conversion](conversions.md#conversions).
- Two values of the same enum can be compared with `==` `!=` `<` `>` `<=` `>=`. They are compared by their integer values, so the order follows the values, not the order of the names.
- An enum value is a constant. It can be the default value of a field or parameter, and through an explicit conversion, such as `i32(color::blue)`, the size of a fixed array.

```shade
enum level { low = 1, high = 5, medium = 3 }

level::medium < level::high;    // true
level::low == 1;                // error: convert explicitly
u8[i32(level::high)] buffer;    // a u8[5]

enum u8 flags { read = 1, write = read << 1 }   // error: read is not a number
```

A number is converted to an enum with the name of the enum: `color(1)` is `color::green`. If no name has that value, it is a compile error if the compiler can see it, and otherwise a runtime error. An enum variable therefore always has one of its named values.

If a function of C or of the host returns an enum, its value is checked in the same way. An enum inside a struct or array, or behind an address, is not checked: C and the host must give it a valid value.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Empty enum | There is no name between the braces | compile |
| Comma after the last name | The list ends with a `,` | compile |
| Invalid type | The type before the name of the enum is not an integer type, as in `enum f32 color { red }` | compile |
| Value does not fit | A value, given or counted from the previous one, does not fit in the integer type of the enum | compile |
| Name already exists | Two names in an enum are the same | compile |
| Unknown name | `color::purple` is used, but `purple` is not in the list | compile |
| Value is not constant | A given value is not a constant expression with an integer value, or uses another name of the enum | compile |
| Missing explicit conversion | An enum is used where a number or another enum is required, or a number where an enum is required | compile |
| No name with this value | A number is converted to an enum, or a function of C or of the host returns one, and no name has that value | compile, runtime |
