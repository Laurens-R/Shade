# Vectors

The structs for vectors are in `linear.shade`, in the module `std::math`. Everything is written in Shade. The functions of [`math.shade`](math.md) are used where needed, and that file is imported.

## `vec2f`

```shade
struct vec2f {
    f32 x;
    f32 y;
}
```

- Structs have no operators, so calculating and comparing are functions. None of them changes its arguments.
- A vector can be written as a list: `add(position, { x = 1.0, y = 0.0 })`.
- Angles are in radians. They go from the x-axis to the y-axis, which is counterclockwise if y points up, and clockwise if it points down, as on a screen.

### Making

| Function | |
|---|---|
| `vec2f_zero()` | (0, 0) |
| `vec2f_identity()` | (1, 1), which changes nothing in a `mul` |
| `vec2f_from_angle(f32 angle)` | the vector with this angle and length 1 |

### Calculating

| Function | |
|---|---|
| `add(a, b)`, `sub(a, b)`, `mul(a, b)`, `div(a, b)` | for x and y separately |
| `mul(v, f32 factor)`, `div(v, f32 divisor)` | both x and y with the same number |
| `negate(v)` | the opposite direction |
| `dot(a, b)` | `a.x * b.x + a.y * b.y`: 0 if they are at a right angle |
| `cross(a, b)` | `a.x * b.y - a.y * b.x`: positive if the angle from `a` to `b` is |
| `perpendicular(v)` | `v` turned by a quarter: (-y, x) |

### Length and distance

`length` is built into the language, so no function can have that name. It is therefore `length_of`.

| Function | |
|---|---|
| `length_of(v)` | the length of `v` |
| `length_squared(v)` | without the square root, so faster. Enough for comparing two lengths. |
| `distance(a, b)`, `distance_squared(a, b)` | the same for the line from `a` to `b` |
| `normalize(v)` | the same direction with length 1 |
| `with_length(v, f32 new_length)` | the same direction with another length |
| `limit_length(v, f32 largest)` | `v`, or the same direction with the length `largest` if it is longer |

- A vector of (0, 0) has no direction. `normalize`, `with_length` and `limit_length` give (0, 0) for it, and not NaN.
- The length is calculated as an `f64`, so that the squares of a large or small `f32` always fit. This does not hold for the functions with `_squared`.

### Angles

| Function | |
|---|---|
| `angle(v)` | the angle of `v`, from -π to π. 0 for (0, 0). |
| `angle_between(a, b)` | the angle to turn from `a` to `b`, from -π to π |
| `rotate(v, f32 angle)` | `v` turned around (0, 0) |
| `rotate_around(v, center, f32 angle)` | `v` turned around another point |

### Moving and mirroring

| Function | |
|---|---|
| `lerp(a, b, f32 t)` | the point between `a` and `b`: exactly `a` for 0 and `b` for 1. Other values of `t` go further on the same line. |
| `move_towards(from, to, f32 distance)` | `from`, moved at most this distance to `to`, and never past it |
| `project(v, onto)` | the part of `v` in the direction of `onto`. (0, 0) if `onto` is (0, 0). |
| `reject(v, onto)` | the rest of `v`, at a right angle to `onto` |
| `reflect(v, normal)` | `v` after it bounces off a wall. `normal` is at a right angle to the wall, and must have length 1. |

### For x and y separately

`min(a, b)`, `max(a, b)`, `clamp(v, lower, upper)`, `abs(v)`, `floor(v)`, `ceil(v)`, `trunc(v)` and `round(v)` use the [function for numbers](math.md) with the same name.

### Comparing

| Function | |
|---|---|
| `equals(a, b)` | whether x and y are exactly equal |
| `is_near(a, b, f32 distance)` | whether the distance is at most this much. Better after a calculation, because that can round. |

## Tests

`tests/standard_library` tests each function, with (0, 0), very large and very small vectors, all four quarters of the circle, and both ends of `lerp` and `move_towards`.
