# Math

The module `std::math` calculates with numbers. It is in `math.shade`. The structs for vectors in the same module are in `vec2f.shade` and `vec4f.shade`, see [Vectors](linear.md).

There are two kinds of functions:

| Kind | Functions | Why |
|---|---|---|
| written in Shade, as [macros](../../language/attributes.md#macros) | `min`, `max`, `clamp`, `abs`, `pow2`, `pow` | They are only a few instructions, so a call would take longer than the calculation. |
| [functions of the host](../host-interface.md#host-functions) | everything else | They use `<cmath>` of the C++ library that the runtime is built with. A program does not have to load a C library for them. |

Each function exists for `f32` and for `f64`, and returns the type of its arguments. An integer variable becomes an `f64`.

## Constants

`pi`, `pi2` (2π), `pi_half` and `pi_quarter` are an `f32`. The same names with `_64` at the end are an `f64`.

## Smallest, largest and distance to zero

| Function | |
|---|---|
| `min(a, b)`, `max(a, b)` | For every number type. If one of the values is NaN, the result is `b`. |
| `clamp(value, lower, upper)` | For every number type: `value`, or the nearest bound if it is outside of them |
| `abs(x)` | `x` without its sign. Only for `f32` and `f64`. |

## Powers and roots

| Function | |
|---|---|
| `pow2(x)` | `x * x` |
| `pow(x, u32 y)` | `x` to a whole power. `pow(x, 0)` is 1, for every `x`. |
| `pow_real(x, y)` | `x` to any power, also a fraction or a negative one. 1 if `y` is 0. |
| `sqrt(x)`, `cbrt(x)` | the square root and the cube root |
| `hypot(x, y)` | the length of a line from 0 to (x, y): `sqrt(x * x + y * y)`, but without an overflow in between |
| `exp(x)`, `exp2(x)` | e and 2 to the power `x` |
| `log(x)`, `log2(x)`, `log10(x)` | the logarithm with base e, 2 and 10 |

- `pow` squares `x` for each bit of `y`, so it needs at most 63 multiplications instead of `y`. Each multiplication rounds, so the last digits can be different from those of `pow_real`.
- `pow_real` has its own name, because `pow(x, 3)` would otherwise match both functions equally well, which is a compile error.
- `pow_real` uses `std::pow`, and not `exp(y * log(x))`. That is less precise, and has no result for a negative `x`, such as in `pow_real(-2.0, 3.0)`.

## Angles

All angles are in radians.

| Function | |
|---|---|
| `sin(x)`, `cos(x)`, `tan(x)` | |
| `asin(x)`, `acos(x)`, `atan(x)` | the other way around |
| `atan2(y, x)` | the angle of the point (x, y), from -π to π. First `y`, as in C. |
| `sinh(x)`, `cosh(x)`, `tanh(x)`, `asinh(x)`, `acosh(x)`, `atanh(x)` | the hyperbolic functions |

## Rounding

The result is a floating-point number, which can be larger than any integer type.

| Function | |
|---|---|
| `floor(x)`, `ceil(x)` | down and up |
| `trunc(x)` | to zero |
| `round(x)` | to the nearest whole number. Halfway, away from zero: `round(-2.5)` is -3. |

## Values without a result

These functions never give an error. Where there is no result, they give what C++ gives for floating-point numbers:

| Example | Result |
|---|---|
| `sqrt(-1.0)`, `log(-1.0)`, `asin(2.0)`, `pow_real(-2.0, 0.5)` | NaN |
| `log(0.0)` | minus infinity |
| `exp(1000.0)` | infinity |
| any function with NaN | NaN, except for a power with the exponent 0, `pow_real(1.0, y)`, and `min`, `max` and `clamp` |

The last digits of a result can differ between macOS and Windows, because each C++ library calculates them in its own way.

## In C++

`math_functions` in `lib/std/native` registers the overload of `<cmath>` for `float` and `double` of each function.

## Tests

`tests/standard_library` compares each host function with `<cmath>` in both types, and tests that an `f64` keeps all its digits, `pow` for each exponent up to 64 and for the largest `u32`, and the values without a result.

## Benchmarks

`math_benchmarks.shade` in [`lib/std/shade/benchmarks`](benchmark.md#benchmarks-of-the-standard-library) measures each host function with `f32` and `f64`, and the functions in Shade with `i32` or `f32`.
