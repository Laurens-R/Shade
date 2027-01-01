# Vectors

The structs for vectors are in `vec2f.shade`, in the module `std::math`. Everything is written in Shade. The functions of [`math.shade`](math.md) are used where needed, and that file is imported.

## `vec2f`

```shade
struct vec2f {
    f32 x;
    f32 y;
}
```

- Structs have no operators, so calculating and comparing are methods and functions. None of them changes a vector: each returns a new value. The methods therefore also work on a `const` vector.
- It is a method if it is about one vector, as in `velocity.limit_length(5.0)`. It is a function in the module if the vectors are equal partners, as in `distance(a, b)`, if it makes a vector, or if it has the same name as a [function for numbers](math.md).
- A vector can be written as a list: `add(position, { x = 1.0, y = 0.0 })`.
- Angles are in radians. They go from the x-axis to the y-axis, which is counterclockwise if y points up, and clockwise if it points down, as on a screen.

In the tables, `v` is the vector that a method is called on.

### Making

| Function | |
|---|---|
| `vec2f_zero()` | (0, 0) |
| `vec2f_identity()` | (1, 1), which changes nothing in a `mul` |
| `vec2f_from_angle(f32 angle)` | the vector with this angle and length 1 |

### Calculating

| Function or method | |
|---|---|
| `add(a, b)`, `sub(a, b)`, `mul(a, b)`, `div(a, b)` | for x and y separately |
| `mul(v, f32 factor)`, `div(v, f32 divisor)` | both x and y with the same number |
| `dot(a, b)` | `a.x * b.x + a.y * b.y`: 0 if they are at a right angle |
| `cross(a, b)` | `a.x * b.y - a.y * b.x`: positive if the angle from `a` to `b` is |
| `v.negate()` | the opposite direction |
| `v.perpendicular()` | `v` turned by a quarter: (-y, x) |

### Length and distance

| Function or method | |
|---|---|
| `v.length()` | the length of `v` |
| `v.length_squared()` | without the square root, so faster. Enough for comparing two lengths. |
| `distance(a, b)`, `distance_squared(a, b)` | the same for the line from `a` to `b` |
| `v.normalize()` | the same direction with length 1 |
| `v.with_length(f32 new_length)` | the same direction with another length |
| `v.limit_length(f32 largest)` | `v`, or the same direction with the length `largest` if it is longer |

- A vector of (0, 0) has no direction. `normalize`, `with_length` and `limit_length` give (0, 0) for it, and not NaN.
- The length is calculated as an `f64`, so that the squares of a large or small `f32` always fit. This does not hold for the ones with `_squared`.

### Angles

| Function or method | |
|---|---|
| `v.angle()` | the angle of `v`, from -π to π. 0 for (0, 0). |
| `angle_between(a, b)` | the angle to turn from `a` to `b`, from -π to π |
| `v.rotate(f32 angle)` | `v` turned around (0, 0) |
| `v.rotate_around(center, f32 angle)` | `v` turned around another point |

### Moving and mirroring

| Function or method | |
|---|---|
| `lerp(a, b, f32 t)` | the point between `a` and `b`: exactly `a` for 0 and `b` for 1. Other values of `t` go further on the same line. |
| `v.move_towards(target, f32 distance)` | `v`, moved at most this distance to `target`, and never past it |
| `v.project(onto)` | the part of `v` in the direction of `onto`. (0, 0) if `onto` is (0, 0). |
| `v.reject(onto)` | the rest of `v`, at a right angle to `onto` |
| `v.reflect(normal)` | `v` after it bounces off a wall. `normal` is at a right angle to the wall, and must have length 1. |

### For x and y separately

The functions `min(a, b)`, `max(a, b)`, `clamp(v, lower, upper)`, `abs(v)`, `floor(v)`, `ceil(v)`, `trunc(v)` and `round(v)` use the [function for numbers](math.md) with the same name.

### Comparing

| Method | |
|---|---|
| `v.equals(other)` | whether x and y are exactly equal |
| `v.is_near(other, f32 distance)` | whether the distance is at most this much. Better after a calculation, because that can round. |

## Tests

`tests/standard_library` tests each function and method, with a `const` vector, (0, 0), very large and very small vectors, all four quarters of the circle, and both ends of `lerp` and `move_towards`.
