# Graphics

The module `std::graphics` has structs for colors, rectangles and images. Everything is written in Shade.

| File | Contents | Imports |
|---|---|---|
| `color.shade` | [`color_rgba` and `color_rgba_f32`](#colors) | |
| `rect.shade` | [`rect` and `rectf`](#rectangles) | `math.shade` |
| `image.shade` | [`image_rgba`](#images) | `color.shade` and `rect.shade` |

```shade
import "$lib/std/image.shade";

func draw_square(ref std::graphics::image_rgba image, std::graphics::rect square) {
    // only the part of the square that is in the image
    std::graphics::rect area = image.get_rect().overlapping_area(square);

    for (i32 y = area.top(); y < area.bottom(); ++y) {
        for (i32 x = area.left(); x < area.right(); ++x) {
            image.set_pixel(u32(x), u32(y), std::graphics::color_white);
        }
    }
}
```

The x-axis points to the right and the y-axis points down, as on a screen. (0, 0) is the top left.

## Colors

A color has four parts: red, green, blue and alpha. Alpha is how opaque the color is: 0 is completely transparent.

```shade
struct color_rgba {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
}

@alias(simd128<f32>)
struct color_rgba_f32 {
    f32 r;
    f32 g;
    f32 b;
    f32 a;
}
```

| | `color_rgba` | `color_rgba_f32` |
|---|---|---|
| Use | storing colors, such as the pixels of an [image](#images) | calculating with colors |
| Each part | from 0 to 255 | 0.0 is nothing and 1.0 is the most. A value outside of this is allowed, such as halfway a calculation. |
| Size | 4 bytes, in the order r, g, b, a | 16 bytes |

- `color_rgba()` and `color_rgba_f32()` have 0 for every part, so they are transparent black. The other constructor has all four parts: `color_rgba(255, 128, 0, 255)`.
- A `color_rgba_f32` is an [alias](../../language/types/aliases.md) of a `simd128<f32>`, so the [operators and functions](../../language/types/simd.md#operators) of that type calculate with all four parts at the same time. `color * 0.5` also halves the alpha.
- The module has no functions that blend colors, and never multiplies the other parts by the alpha.

### Converting

| Method | |
|---|---|
| `color_rgba.to_color_rgba_f32()` | divides each part by 255, so 255 becomes 1.0 |
| `color_rgba_f32.to_color_rgba()` | multiplies each part by 255, and [rounds](../../language/types/conversions.md#automatic-conversions) it to the nearest integer |

- Converting a `color_rgba` to a `color_rgba_f32` and back gives exactly the same color.
- `to_color_rgba` gives 0 for a part below 0.0, 255 for a part above 1.0, and 0 for NaN. This follows from the [conversion](../../language/types/conversions.md#conversions) to a `u8`.

### Constants

| Constant | Value |
|---|---|
| `color_black` | (0, 0, 0, 255) |
| `color_white` | (255, 255, 255, 255) |
| `color_black_transparant` | (0, 0, 0, 0) |

Each of them is a `color_rgba`.

## Rectangles

```shade
@alias(simd128<i32>)
struct rect {
    i32 x;
    i32 y;
    i32 width;
    i32 height;
}
```

`rectf` is the same with an `f32` for each field, as an alias of a `simd128<f32>`. Both have the same constructors and methods.

- `rect()` has 0 for every field. The other constructor has all four: `rect(x, y, width, height)`.
- No method changes the rectangle.
- As for every [alias](../../language/types/aliases.md#using-an-alias), `a == b` is a mask, and not a `bool`. Use `simd_all(a == b)` to compare two rectangles.

In the tables, `r` is the rectangle that a method is called on.

### Sides

| Method | |
|---|---|
| `r.left()` | `x` |
| `r.top()` | `y` |
| `r.right()` | `x + width` |
| `r.bottom()` | `y + height` |
| `r.is_valid()` | whether both the width and the height are at least 1 |

- `right()` and `bottom()` are the first position after the rectangle. `rect(0, 0, 10, 10)` has the pixels 0 to 9, and its `right()` is 10. Two rectangles are therefore next to each other, without a gap, if the `left()` of one is the `right()` of the other.
- `is_valid()` also needs at least 1 for a `rectf`. A `rectf` of 0.5 by 0.5 is not valid, although it has an area.
- The right and bottom side of a `rect` must fit in an `i32`. Otherwise they [wrap around](../../language/expressions.md#overflow), and the methods below give a wrong result.

### Two rectangles

| Method | |
|---|---|
| `r.inside_of(other)` | whether no side of `r` is outside of `other`. Sides at the same place are allowed, so a rectangle is inside of itself. |
| `r.overlaps(other)` | whether the two have a part in common |
| `r.overlapping_area(other)` | the part that they have in common, or a rectangle with 0 for every field if they do not overlap |

- Rectangles of which only the sides or corners touch do not overlap.
- A rectangle with a width or height of 0 or less overlaps nothing, also not itself.
- The order does not matter for `overlaps` and `overlapping_area`.
- Use `overlaps` to find out whether there is an overlap, and not `is_valid()` of the overlapping area: for a `rectf`, that area can be smaller than 1.
- For a `rectf`, the width and height of the overlapping area are calculated from its sides, so the last digits can be rounded.

```shade
rect a = rect(0, 0, 10, 10);

a.overlapping_area(rect(5, 5, 10, 10));     // (5, 5, 5, 5)
a.overlaps(rect(10, 0, 10, 10));            // false: they only touch
rect(2, 2, 3, 3).inside_of(a);              // true
```

## Images

An `image_rgba` is an image in memory, with a `color_rgba` for each pixel. It cannot read or write files.

`image_rgba(u32 width, u32 height)` makes an image of which every pixel is `color_black_transparant`. Its size cannot change: `width` and `height` are `const` fields.

| Method | |
|---|---|
| `image.get_pixel(u32 x, u32 y)` | the color of one pixel |
| `image.set_pixel(u32 x, u32 y, color)` | changes one pixel |
| `image.clear(color)` | gives every pixel this color |
| `image.clone()` | a new image with the same pixels, as an `owned ref image_rgba`. Changing one of the two does not change the other. |
| `image.get_rect()` | a [`rect`](#rectangles) at (0, 0) with the size of the image |
| `image.get_length()` | the number of pixels, as a `u64` |
| `image.get_size()` | the number of bytes of all pixels, as a `u64`: 4 for each pixel |
| `image.is_valid()` | whether the image has pixels: false if the width or height is 0 |

- **The place of a pixel is not checked.** `get_pixel` and `set_pixel` use a [`ptr`](../../language/types/references.md#index-on-a-pointer), so that they are fast enough to call for every pixel. `x` must be less than `width`, and `y` less than `height`. Otherwise another pixel or other memory is read or changed, and the result is not defined. Use `overlapping_area` with `get_rect()` to keep an area within the image, as in the example at the top.
- **The largest image has 1,073,741,823 pixels** (2^30 - 1), because the number of bytes is calculated as a `u32`. This is not checked either. `get_size()` is wrong for a larger image. From 2^32 pixels, the image also has fewer pixels than its width and height say, and `is_valid()` can still be true.
- The pixels are stored row by row, from the top left.
- An image is the owner of its pixels, so it can be [moved but not copied](../../language/structs.md#copying-and-moving): `=` with an existing image is a compile error. Use `<-`, or `clone()` for a copy.

```shade
image_rgba image = image_rgba(640, 480);
image.clear(color_white);
image.set_pixel(10, 20, color_rgba(255, 0, 0, 255));

owned ref image_rgba copy <- image.clone();
image_rgba moved <- image;
```

## Tests

`color_tests.shade`, `rect_tests.shade` and `image_tests.shade` in `lib/std/shade/tests` are [tests in Shade](../testing.md). They test each constructor, method and constant, every byte of a color in both directions, rectangles that overlap, touch or have no area, and that a clone has its own pixels. The limits of an image, and parts of a color outside of 0.0 to 1.0, are not tested.
