# Aliases

A struct that is an *alias* gives names to the elements of a built-in type, such as `x` and `y` for those of a `simd128<f32>`. It can be used through these names, and it is as fast to calculate with as the built-in type.

## Defining an alias

The [attribute](../attributes.md) `@alias` before a struct contains the built-in type, which is called the *original type*.

```shade
@alias(simd128<f32>)
struct vec4 {
    f32 x;
    f32 y;
    f32 z;
    f32 w;

    func dot(const ref vec4 other) -> f32 { return simd_sum(this * other); }
}

@alias(u32[4])
struct version {
    u32 major;
    u32 minor;
    u32 patch;
    u32 build;
}
```

- The original type is a `simd128<T>`, a `simd256<T>`, or a fixed array of which the elements are a number, `bool` or `char`. It is always written completely, so `@alias(simd128)` is an error.
- The struct has exactly one field for each element, in the same order and with the same type. A field is the element in its place: `v.x` is `v[0]`, and `v.w` is `v[3]`.
- The struct can have methods, constructors, and default values for its fields. It cannot have a destructor.
- A field cannot be `private` or `const`, because `v[0]` and a [conversion](#conversions) would still reach the element.
- An alias is stored exactly as its original type, with the same size and [alignment](layout.md). A `vec4` is therefore aligned to 16, and not to 4 as a struct with four `f32` is.
- An alias can be generic: `@alias(simd128<T>) struct vector<T> { T x; T y; T z; T w; }`. The fields are checked for each type that is used. `vector<f64>` is an error, because a `simd128<f64>` has two elements.
- An alias cannot be the original type of another alias.

## Using an alias

An alias can do everything that its original type can, and has the names as well.

```shade
vec4 a = { x = 1.0, y = 2.0, z = 3.0, w = 4.0 };
vec4 b = { 1.0, 2.0, 3.0, 4.0 };    // as for a simd128<f32>

a.x = 9.0;
a[1] += 1.0;                        // the same as a.y += 1.0
a = a * b + 1.0;
f32 largest = simd_max(a, b).x;

owned vec4[] points := vec4[1024];
points[7].y = 2.0;
points *= b;                        // a calculation with arrays
```

- As for every struct, an alias with a [constructor](../structs.md#constructors-and-destructors) cannot be made with a list. `vec4(2.0)` then calls a constructor. Without one, it gives every element the value 2, as `simd128<f32>(2.0)` does.
- Operators and built-in functions follow the rules of the original type. Two `version`s can therefore not be added, because two `u32[4]` cannot.
- If an operand of an operator or function is an alias, and the result has its original type, the result is that alias. `a * 2.0` and `simd_sqrt(a)` are a `vec4`. In an array calculation, the same holds for the elements.
- Every other result does not change: `a < b` is a `simd128<u32>`, and `simd_sum(a)` an `f32`.
- Two different aliases in one calculation are an error, also if they have the same original type.
- `==` and `!=` are those of the original type, and not the error that they are for other structs: for a SIMD type, they give a mask.
- A field of an alias of a SIMD type has no [address](simd.md#elements), so a `ref` or `ptr` cannot refer to it. A field of an alias of an array has one.

## Conversions

| From | To | |
|---|---|---|
| an alias | its original type, and the other way around | automatic |
| an array of an alias | an array of the original type, and the other way around | automatic; the elements are not copied |
| a `ref` or `ptr` to an alias | the same to the original type, and the other way around | automatic; it refers to the same value |
| an alias | another alias with the same original type | only explicit: `color(a)` |
| an array of an alias, or a `ref` or `ptr` to one | the same for another alias | never |

```shade
func total(const simd128<f32>[] items) -> f32 { }
func paint(color c) { }

simd128<f32> v = a;         // ok
vec4 c = v * 2.0;           // ok
total(points);              // ok, without a copy
paint(a);                   // error: a vec4 is not a color
paint(color(a));            // ok
```

- A conversion only changes the type, never the data: both types are the same bytes. It takes no time, and a `ref`, `ptr` or array refers to the same memory as before. As everywhere else, `=` copies the value from one variable to another.
- No constructor runs for a conversion. `vec4(v)` with the original type or another alias is always a conversion, so a constructor with one such parameter, and no others that are required, is an error.
- For C and the host, an alias counts as its original type: a SIMD type [cannot be exchanged](simd.md#errors), and a `u32[4]` follows the rules for a [fixed array](../functions.md#external-functions).
- For [overloading](../functions.md#overloading), the same type is better than a conversion between an alias and its original type, and that is better than every other conversion.
- In a generic function, `T` in a parameter `simd128<T>` can be derived from an alias. For a parameter `T`, the type is the alias itself.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Invalid original type | The argument of `@alias` is not one of the types above, or has a modifier | compile |
| Wrong number of fields | The struct has more or fewer fields than the original type has elements | compile |
| Wrong type of a field | A field does not have the type of the elements | compile |
| Protected field | A field of an alias is `private` or `const` | compile |
| Constructor that is a conversion | A constructor has one required parameter at most, and the type of its first parameter is the original type or another alias of it | compile |
| Destructor in an alias | A struct with `@alias` has a destructor | compile |
| Different aliases | Two different aliases are used in one calculation, or one is used where another is required | compile |

The errors of the original type hold as well, such as a `ref` to an element of a SIMD value.
