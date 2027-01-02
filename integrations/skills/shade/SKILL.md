---
name: shade
description: Write, read, review and debug code in the Shade programming language (`.shade` files). Use whenever a task involves Shade source code, the `shade` or `shade-run` command, or Shade compile and runtime errors. Shade looks like C++, C# or Rust but has its own rules for assignment, references, ownership and conversions, so read this before writing any Shade code.
---

# The Shade language

Shade is a small, statically typed, compiled language with value semantics, unique ownership without a garbage collector, generics, lambdas and direct calls to C. You were probably not trained on it. **Do not guess from similar languages:** if something is not described here, assume that it does not exist.

Snippets below assume these declarations. A line marked `// error` does not compile; everything else does.

```shade
import "$lib/std/console.shade";

func print(string text) { std::console::print_line(text); }     // only for the snippets, see "Running"

struct point { i32 x; i32 y = 0; }

struct node {
    i32 value;
    owned ref node next;

    constructor(i32 v) { value = v; }
}
```

## The rules that go wrong most often

1. **Three assignment operators.** `=` works on the value, `:=` on the address, `<-` moves. References, pointers and dynamic arrays are *never* declared with `=`. See [References](#references-and-ownership).
2. **The standard library is small.** No lists, maps, or parsing of numbers yet. Built in are only `lengthof`, `byte_length`, `substring` and `sizeof`. There is no built-in `print`: import `std::console`, see [Running](#running). Write the rest yourself or call C.
3. **`lengthof(x)` is a function and gives a `u64`.** An `i32` and a `u64` do not mix: `i < lengthof(a)` with an `i32 i` is an error. Use `u64` for indexes.
4. **Integers only widen automatically.** `i64` to `i32`, or signed to unsigned, needs `i32(x)` or `u64(x)`. A float converts to an integer automatically, and is **rounded** (half to even), not truncated.
5. **Braces are always required**, also for one statement. All three parts of a `for` are required.
6. **No trailing commas**, in any list.
7. **No shadowing** of a local variable or parameter in an inner block or lambda.
8. **An integer literal without a required type is an `i64`**: `var n = 5;` is an `i64`, and `max(1, 2)` uses `i64`.
9. **Dynamic arrays cannot grow.** Write a list, see [Patterns](#patterns).
10. **`x<-1` is a move.** Write `x < -1`.

Shade does **not** have: classes, inheritance, interfaces or traits, operator overloading, static methods, `switch`/`match`, `do`, `goto`, exceptions, `void`, tuples, nullable value types, string interpolation, properties, named arguments, nested functions, `let`/`auto`, `delete`, a unary `+`, a preprocessor, threads or `async`, user-defined attributes, or generic constraints.

## Running

```
shade main.shade                      compile and run
shade --debug main.shade              without optimizations
shade --compile my_program main.shade make a standalone executable
shade --out program.sbc main.shade    make bytecode, run it with: shade-run program.sbc
```

`import "$lib/std/console.shade";` gives `std::console`, for text:

| Function | |
|---|---|
| `print(value)`, `print_line(value)` | to the standard output, without and with a newline. For each number type, `bool`, `char` and `string`. |
| `print_error(value)`, `print_error_line(value)` | the same, to the error output |
| `read_line() -> string` | the next line, or null at the end of the input |
| `read_character() -> std::result<char>` | the next character |
| `flush() -> std::result` | writes what is waiting |

A function that can fail returns a `std::result<T>`, or a `std::result` if it has no value. Both have `is_ok()`, `error_code` (a `u32`, 0 is no error) and `error_text` (null without an error), and the first one also has `value`. Compare the code with a constant of the module, such as `std::console::errors::end_of_input`. Your own functions can return them too, with codes from 100000.

`import "$lib/std/time.shade";` gives `std::time`:

```shade
std::time::instant start = std::time::get_instant();
f64 passed = std::time::elapsed(start).in_milliseconds();
std::time::date_time now = std::time::to_local(std::time::get_timestamp());
std::result<std::time::date_time> date = std::time::parse("2027-01-01T09:30:00Z");

if (date.is_ok()) { std::console::print_line(std::time::to_text(date.value)); }
```

- `duration`, `instant` (for measuring) and `timestamp` (since 1970 in UTC) each have one field, `i64 nanoseconds`. Structs have no operators: use `add`, `subtract` and `compare`. `milliseconds(5)`, `seconds(5)` and so on make a `duration`.
- `date_time` has the `i32` fields `year`, `month`, `day`, `hour`, `minute`, `second`, `nanosecond` and `offset` (seconds ahead of UTC). Use `to_utc` and `to_local` to make one, and `to_timestamp`, `with_local_offset`, `get_weekday` and `to_text` with one.

`import "$lib/std/file.shade";` gives `std::files`:

```shade
std::result<string> text = std::files::read_text("notes.txt");

if (text.is_ok()) {
    std::console::print_line(text.value);
} else if (text.error_code == std::files::errors::not_found) {
    std::files::write_text("notes.txt", "first line\n");
}

std::files::file file;
std::result opened = file.open("notes.txt", std::files::open_mode::append);

if (opened.is_ok()) {
    file.write("one more line\n");
    file.close();
}
```

- Complete files: `read_text`, `read_bytes` (gives an `owned u8[]`, so take it with `<-`), `write_text`, `write_bytes` and `append_text`.
- A `file` has `open`, `is_open`, `read(u8[])`, `read_line` (null at the end), `write`, `seek`, `position`, `size`, `flush` and `close`. It can only be moved, and its destructor closes it.
- The modes are `read`, `write`, `append`, `update` (reading and writing) and `create` (the file must not exist). Using a closed file, or reading in a mode for writing, is a runtime error.

`import "$lib/std/filesystem.shade";` gives `std::filesystem`:

```shade
string folder = std::filesystem::join("output", "logs");
std::result made = std::filesystem::create_folder(folder);
std::files::write_text(std::filesystem::join(folder, "a.txt"), "hello");
std::filesystem::copy("output/logs/a.txt", "output/b.txt", true);      // true: replace a file that exists
std::result<owned string[]> found = std::filesystem::list("output", true);

foreach (string path in found.value) { std::console::print_line(path); }

std::filesystem::remove_all("output");
```

- Only text: `join`, `parent`, `file_name` and `extension`. With a result: `absolute`, `get_current_folder` and `get_temporary_folder`.
- `exists` gives a `bool`. `get_info` gives `kind` (`file_kind::file`, `folder` or `other`), `size` and `changed` (a `std::time::timestamp`).
- `create_folder`, `copy`, `move`, `remove` (a file or empty folder) and `remove_all` (everything in it, cannot be undone) give a `std::result`. The target of `copy` and `move` is the new path itself, not the folder to put it in.

`import "$lib/std/math.shade";` gives `std::math`, for `f32` and `f64`:

- `min`, `max` and `clamp` (also for integers), `abs`, `pow2(x)`, and `pow(x, 3)` for a whole `u32` power. Use `pow_real(x, 0.5)` for any other power.
- `sqrt`, `cbrt`, `hypot`, `exp`, `exp2`, `log` (base e), `log2`, `log10`, `floor`, `ceil`, `trunc`, `round`.
- `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2(y, x)`, `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh`, in radians.
- `pi`, `pi2` (2π), `pi_half` and `pi_quarter` are an `f32`, and with `_64` at the end an `f64`.
- With an `f32` variable and a literal, write `max(x, f32(1.0))`: `max(x, 1.0)` matches two functions equally well.

`import "$lib/std/vec2f.shade";` adds the vector `std::math::vec2f`, with the fields `x` and `y` (`f32`):

```shade
std::math::vec2f position = { x = 1.0, y = 2.0 };
std::math::vec2f target = { x = 4.0, y = 6.0 };
f32 distance = std::math::distance(position, target);                   // 5.0
position = position.move_towards(target, 2.5);
position = std::math::add(position, { x = 0.0, y = 1.0 });
```

- Methods, which return a new value and never change the vector: `length()` (`lengthof` is for arrays and strings), `length_squared()`, `normalize()`, `with_length(l)`, `limit_length(l)`, `negate()`, `perpendicular()`, `angle()`, `rotate(angle)`, `rotate_around(center, angle)`, `move_towards(target, distance)`, `project(onto)`, `reject(onto)`, `reflect(normal)`, `equals(other)`, `is_near(other, distance)`.
- Functions: `add`, `sub`, `mul` and `div` (`mul` and `div` also with a number), `dot`, `cross`, `distance`, `distance_squared`, `angle_between`, `lerp`, `vec2f_zero`, `vec2f_identity`, `vec2f_from_angle`.
- Functions for x and y separately: `min`, `max`, `clamp`, `abs`, `floor`, `ceil`, `trunc` and `round`.

`import "$lib/std/vec4f.shade";` adds `std::math::vec4f`, with the fields `x`, `y`, `z` and `w` (`f32`). It is an `@alias` of a `simd128<f32>`, so operators work too: `a * 2.0 + b`. `a == b` is not a `bool`: use `a.equals(b)`.

- The same methods and functions as `vec2f`, except those that turn a vector or give its angle: no `perpendicular`, `angle`, `rotate`, `rotate_around` and `vec2f_from_angle`.
- `vec4f_zero` and `vec4f_identity` make one. `cross(a, b)` is a `vec4f`: the cross product of x, y and z, with w = 0. `angle_between(a, b)` is from 0 to π.
- Lengths are calculated as an `f32`: above about 1.8e19 they become infinity.

A program can only use the functions of its host. Another host program than `shade` can supply other functions, which are declared with `@external_host`.

A program runs its top-level statements from top to bottom, and then `main` if there is one. `func main() { }` is the only form: no parameters and no return type. There are no command line arguments. `exit 3;` ends the program with that exit code, without running destructors.

```shade
func greet(string name) -> string {
    return "hello " + name;
}

func main() {
    print(greet("world"));
    print("total: " + 3 * 4);
}
```

Compile errors have the form `main.shade:12:5: error: ...`, and runtime errors `main.shade:12: ...`. Runtime errors cannot be caught, and give exit code 1. The compiler checks in stages: after the syntax and type errors are fixed, errors about ownership and moves can still appear.

## Style

By convention, names are `lower_case_with_underscores`, also for structs and enums. Indent with 4 spaces. Opening braces are on the same line.

## Types and literals

| Type | Notes |
|---|---|
| `i8` `i16` `i32` `i64` `u8` `u16` `u32` `u64` | integers |
| `f32` `f64` | floating point |
| `bool` | `true`, `false` |
| `char` | one Unicode character, not a number |
| `string` | immutable UTF-8 text, can be `null` |
| `T[n]` | fixed array, a value; `n` is a constant of at least 1 |
| `T[]` | dynamic array, always a reference |
| `ref func(i32) -> bool` | function value, always written with `ref` |

- Literals: `1_000`, `0xFF`, `0b1010`, `1.5`, `2e-3`, `'a'`, `"text"`. `.5` and `5.` are invalid.
- Escapes: `\n \t \r \0 \\ \" \' \x41 \u{20AC}`. A newline inside a string literal is allowed, but is not part of the value: use `\n`.
- Comments: `//` and `/* */`, which can be nested.
- A literal takes the type that is required: `u8 a = 10;`. One that does not fit is an error, and so is a float literal for an integer (`i32 a = 2.0;`).
- Keywords that cannot be names include `in`, `new`, `lengthof`, `substring`, `exit`, `ref`, `ptr`, `owned`, `this`, `module`.

### Conversions

Automatic: to a wider integer that holds every value; integer to float; float to integer (rounded); `f32` and `f64` both ways; number to and from `bool`; number, `bool` or `char` to `string`. Conditions accept numbers (not 0), and strings, pointers and references (not null, so `""` is true: test `lengthof(s) == 0`).

Everything else is explicit, with the type as a function: `i32(x)`, `u8(x)`, `char(n)`, `u32(c)`, `color(1)`, `i32(color::red)`. An explicit integer conversion keeps the lowest bits. **Text never converts to a number.**

```shade
i32 a = 7;
i32 b = 2;
i64 wide = a;               // ok
i32 narrow = i32(wide);     // must be explicit
f64 c = a / b;              // 3.0: the integers are divided first
f64 d = f64(a) / b;         // 3.5
i32 e = 0.5 * a;            // 4: 3.5 is rounded
u8 digit = '7' - '0';       // a character literal can be used as a number
char f = char(u32('a') + 1);    // a char variable cannot
```

## Variables

```shade
i32 count;                  // zero value: 0, false, null, or a struct with its defaults
i32 total = 10;
const i32 limit = 4 * 25;   // a constant: can be the size of a fixed array
var name = "shade";         // inferred, needs an initial value
var r := total;             // ref i32
i32 x, y;                   // error: one variable for each declaration
```

- An assignment is a statement, not a value. `a = b = 1` and `if (a = 5)` are errors.
- `var` cannot be combined with a modifier, and cannot be the type of a field or parameter.
- `i32()`, `string()` and `point()` give the zero value of a type.
- A constant expression, needed for array sizes, enum values and defaults, cannot call functions.

## References and ownership

| Type | Meaning |
|---|---|
| `ref T` | borrowed reference, null-checked; used like the value itself |
| `const ref T` | the same, read-only; can also refer to a temporary value |
| `owned ref T` | the only owner of an object on the heap, which is released automatically |
| `T[]` / `owned T[]` | borrowed / owned dynamic array |
| `ptr T` | raw address, unchecked, for C |

There is no `*`, `&` or `->` for access: `r.x` works for a value, a `ref` and a `ptr`.

| Operator | Works on | Example with `ref i32 r` |
|---|---|---|
| `=` `==` `!=` | the **value** | `r = 5;` changes the variable that `r` refers to |
| `:=` `:==` `!==` | the **address** | `r := other;` lets `r` refer to something else |
| `<-` | moves the complete value | the source cannot be used afterwards |

**Which operator to use in a declaration, field, default value or list:**

| Target | Write |
|---|---|
| number, `string`, struct, `T[n]` | `=` to copy, `<-` to move |
| `ref T`, `ptr T`, `T[]` | `:=`, also for `null` |
| `owned ref T` | `:= new t(...)`, `:= null`, and `<-` for everything else, including the result of a call |
| `owned T[]` | `:= T[n]`, `:= { ... }`, `:= null`, and `<-` for everything else |

```shade
func make(i32 v) -> owned ref node {
    owned ref node n := new node(v);
    return n;                       // a local variable is moved automatically
}

i32 x = 1;
ref i32 r := x;
r = 5;                              // x is now 5

owned ref node a := new node(1);
owned ref node b <- make(2);        // the result of a call: <-
owned ref node c <- a;              // a cannot be used until it gets a new value
ref node view := c;                 // borrows, c stays the owner
c.next := new node(3);
c.next <- b;                        // releases node 3, takes over node 2
c := null;                          // releases the object; view is now invalid
```

```shade
owned ref node a := new node(1);
ref node b = a;                     // error: use :=
owned ref node c := a;              // error: use <-
ref node d := new node(2);          // error: a new object needs an owner
if (a == null) { }                  // error: use :== for a reference to a struct
if (a :== null) { }                 // ok, and so is: if (!a)
```

- `string` is a value, so use `s == null`. References and dynamic arrays use `a :== null`. Numbers and structs cannot be null.
- A moved field or array element becomes its zero value (`null` for an owner), and can still be used. So does a module variable that a function moves.
- Using a null `ref`, `string` or array is a runtime error. A `ref` that outlives its owner is **not** checked: keep the owner alive.
- `new` only works for structs. Nothing is freed by hand: set an owner to `null` to release early.
- A struct with a destructor, or with an `owned` field, cannot be copied. Pass it as a `ref`, or move it.
- `const` before a variable, `ref`, `ptr` or array makes it read-only. A `const` value can be copied, but only borrowed as `const`, and never moved. Methods are not marked as `const`: the compiler finds out which ones change their struct, and calling such a method on a `const` value is an error. Giving out a non-`const` reference to a field also counts, even if it is only read: `return field;` as a `ref`, `var r := field;`, or `foreach (var x in fixed_array_field)`. Use `const ref` there. Changing what a `ref`, `ptr` or `T[]` field refers to does not count.

## Arrays

```shade
i32[3] fixed = { 1, 2, 3 };
owned i32[] list := { 1, 2, 3 };
owned i32[] zeros := i32[lengthof(list)];   // any integer size
i32[] view := list;                         // borrows; also possible for `fixed`
i32[2][3] grid;                             // 2 rows of 3
owned i32[][] rows := i32[4][5];            // error: this is an i32[][5]
owned ref node[] nodes := { new node(1), new node(2) };
owned ref node[] empty := owned ref node[8];    // 8 times null

for (u64 i = 0; i < lengthof(list); ++i) { list[i] *= 2; }
foreach (i32 v in list) { print(v); }       // v is a copy
foreach (ref i32 v in list) { v = 0; }      // changes the elements
foreach (var n in nodes) { print(n.value); }    // var gives a ref
```

- Indexes are always checked. `[]` is one token, without a space inside.
- `=` copies elements between arrays of the same length. `:=` and `<-` replace the array.
- `owned ref node[]` owns the array and the nodes. `owned (ref node)[]` owns only the array.
- An array with owned elements can only be lent as `const ref node[]`.
- Count down with `for (u64 i = lengthof(a); i > 0; --i) { a[i - 1]; }`, because a `u64` is never negative.
- A `foreach` over elements that cannot be copied needs `var` or `ref`.

## Strings

`+` joins, and converts numbers, `bool` and `char`: `"a" + 1 + 2` is `"a12"`, and `1 + 2 + "a"` is `"3a"`. Enums and structs do not convert. `==` and `<` compare the text. Copying is cheap, because the text is shared.

```shade
string s = "héllo";
lengthof(s);                // 5 characters, a u64
byte_length(s);             // 6 bytes
char c = s[1];              // 'é'
substring(s, 1, 3);         // "éll": start and count, not start and end
s += "!";                   // makes a new text
s[0] = 'j';                 // error: a text never changes
foreach (char k in s) { print(k); }
```

`s[i]` is slow in a long text that is not ASCII, so prefer `foreach`.

## Expressions

- As in C, with two differences: `&`, `^` and `|` bind more tightly than comparisons, so `a & 1 == 0` means `(a & 1) == 0`. Comparisons cannot be chained.
- Integers wrap around on overflow. Division rounds towards zero, and `%` has the sign of the left side. Dividing an integer by 0 is a runtime error.
- `&&` and `||` skip the right side if possible. Evaluation is from left to right.
- `c ? a : b` exists. `+=` and similar operators exist, as statements only. `++` and `--` can be used in an expression.
- Structs, arrays and functions cannot be compared with `==`.
- `sizeof(type_or_value)` gives a `u64` constant.

## Statements

```shade
i32 n = 0;

if (n > 10) {
    print("large");
} else if (n) {
    print("not zero");
} else {
    print("zero");
}

while (true) {
    n++;
    if (n == 2) { continue; }
    if (n > 5) { break; }       // only the innermost loop
}

for (i32 i = 0; i < 3; ++i) { print(i); }
```

There is no `switch`: use `else if`. A function with a return type must end with `return` or `exit` on every path.

## Structs

```shade
struct account {
    private i64 balance = 0;
    const string owner;
    owned ref node history := null;

    constructor(string name, i64 start = 0) {
        owner = name;               // a const field can be set once, here
        balance = start;
    }

    destructor() { print(owner + " is closed"); }

    func deposit(i64 amount) -> ref account {
        balance += amount;          // `this.` is optional
        return this;                // `this` is a ref
    }

    func get_balance() -> i64 { return balance; }
}

account a = account("ann", 10);     // on the stack: no `new`
a.deposit(5).deposit(1);
owned ref account b := new account("bob");
print(b.get_balance());

point p = { x = 1, y = 2 };         // a struct without a constructor uses a list
point q = { x = 1 };                // y has a default value; x is required
point copy = p;                     // structs are values
owned ref point h := new point { x = 3 };
print(point { x = 4 }.x);
```

- With a constructor: `name(...)`. Without: `{ field = value }`. Never both.
- A list uses the operator of the field: `{ value = 1, parent := root, next <- rest }`.
- Members are public unless `private`, and are private to the struct. Defaults are constant expressions; an `owned ref` can only have `null`.
- Fields are released after the destructor, the last one first, and local variables in the reverse order of declaration.
- There are no nested types. Methods and fields cannot share a name.

## Functions

```shade
func area(i32 width, i32 height = 1) -> i32 { return width * height; }
func reset(ref point p) { p.x = 0; }            // can change the argument
func sum(const ref point p) -> i32 { return p.x + p.y; }
func store(owned ref node n) { }                // takes ownership

point p = { x = 1 };
area(3);
reset(p);                           // nothing is written at the call for a ref
sum({ x = 1, y = 2 });
owned ref node n := new node(1);
store(<- n);                        // a move is always visible
store(new node(2));
```

- Plain parameters are copies. Use `const ref` for large structs; for a `string` it is not needed.
- A `ref` parameter needs a variable of exactly the same type, not a literal or an `i32` for a `ref i64`.
- Overloading works on parameter types. Order of declaration does not matter, so there are no forward declarations.
- To return several values, return a struct, or use `ref` parameters.
- Do not return a `ref` to a local variable. Return the value, or an `owned ref`.

### Lambdas and function values

```shade
func apply(ref func(i32) -> i32 f, i32 x) -> i32 { return f(x); }
func twice(i32 x) -> i32 { return x * 2; }

func adder(i32 amount) -> owned ref func(i32) -> i32 {
    return [amount](i32 x) -> i32 { return x + amount; };   // copies amount
}

func test() {
    i32 calls = 0;
    apply(twice, 5);
    apply((i32 x) -> i32 { calls += 1; return x + 1; }, 5); // captures calls by reference
    print(calls);                                           // 1

    ref func(i32) -> i32 f := twice;
    owned ref func(i32) -> i32 add_two <- adder(2);
    print(add_two(5));                                      // 7
}
```

- Without a capture list, local variables and `this` are captured by reference. `[a, ref b, ref this]` is explicit, and then every local variable that is used must be in it.
- Module variables, including those at the top level of a file, are not captured but used directly. `[ref m]` is an error for them, and `[m]` makes a copy.
- Parameter types and the return type are always written. There is no `=>` form.
- A lambda ends with its block. To return or store it, use `owned ref func(...)`, and capture copies.
- An overloaded function or a method cannot be used as a value: wrap it in a lambda.

## Enums

```shade
enum color { red, green, blue = 10 }
enum u8 level { low, high }         // stored as a u8

color c = color::red;
if (c == color::green) { }
i32 number = i32(c);
color d = color(1);                 // green; a runtime error if there is no such name
```

Enums have no text and no methods. Write a function with `else if` to get a name.

## Modules and imports

```shade
import "shapes/circle.shade";       // relative to this file, then the lib folder

module geometry {
    const f64 pi = 3.14159;
    private func helper(f64 r) -> f64 { return r * r; }
    func circle_area(f64 r) -> f64 { return pi * helper(r); }

    module solid { struct cube { f64 side; } }
}

f64 a = geometry::circle_area(2.0);
geometry::solid::cube box = { side = 1.0 };
```

- `::` is for paths of modules and enums, `.` for members, and `->` only for return types. `::name` starts at the global module.
- There is no `using`. Names are searched from the current module outwards.
- An import inserts the content of the file, once, in its place. Its top-level statements run there. `$project/` and `$lib/` at the start of a path are fixed folders.
- Modules can contain variables and statements, and can be opened again. Using a module variable before its declaration has run is an error.

## Generics

```shade
struct pair<A, B> { A first; B second; }

struct box<T> {
    T value;
    constructor(T v) { value <- v; }
    func get() -> ref T { return value; }
}

func largest<T>(T a, T b) -> T { return a > b ? a : b; }
func map<T, U>(T[] items, ref func(T) -> U change) -> owned U[] {
    owned U[] result := U[lengthof(items)];
    for (u64 i = 0; i < lengthof(items); ++i) { result[i] <- change(items[i]); }
    return result;
}

print(largest(1, 2));               // T is i64
print(largest<u8>(1, 2));
box<i32> b = box<i32>(5);           // box(5) would be a box<i64>
pair<string, i32> p = { first = "a", second = 1 };
owned i32[] numbers := { 1, 2 };
owned string[] texts <- map(numbers, (i32 x) -> string { return "n" + x; });
```

- As in C++ templates, each use is checked for its actual type, and there are no constraints.
- Arguments are derived from the call, all or none, and never from the target. Variables and fields always need the complete type: `box<i32>`.
- **Store a `T` with `<-`**, not `=`, so that the code also works for owned types and references.
- Only structs, functions and methods can have generic parameters, and these are always types.

## External functions

```shade
@external_c(library = "libc", platform = "macos")
@external_c(library = "ucrtbase", platform = "windows")
ref func getenv(string name) -> ptr u8;

@external_c(library = "libm", name = "sqrt", platform = "macos")
@external_c(library = "ucrtbase", name = "sqrt", platform = "windows")
ref func square_root(f64 x) -> f64;

string home = string(getenv("HOME"));       // copies the text of C; null stays null
print(square_root(2.0));
```

- C functions are declared with `ref func`, host functions with `@external_host func`, both without a body. The platforms are `"macos"` and `"windows"`; the library name has no extension.
- For C, `ptr T` is `T *`, and `ptr ptr T` is `T **`. As an argument, a `string` passes its text, and an array the address of its first element. A `char *` result is a `ptr u8`, and a `char` of C is a `u8`. C `int` is `i32`, and `size_t` is `u64`.
- C cannot return a `string` or array, and cannot receive a function, `owned` value or `char`. Structs have the layout of C.
- Memory that C must fill is an array: `u8[256] buffer;`. Read it with `string(p)` after `ptr u8 p := buffer[0];`.
- Variable arguments: `ref func printf(string format, ...) -> i32;`. A literal such as `5` is an `i64` there, so write `i32(5)` for `%d`.
- `ptr i32 p := x;` is the address of `x`, and `p[i]` indexes without a check. `ptr(n)` is the raw address `n`.

`@macro` before a function, method or constructor places its code at each call in a release build. It cannot be recursive. `@alias(simd128<f32>)` or `@alias(u32[4])` before a struct makes its fields names for the elements of that type, in the same order: `v.x` is `v[0]`. The struct can then do everything that the type can.

A release build removes every function, method and constructor that the program itself does not use, also if it is public. `@preserve` before a function in a module or before a struct keeps it for the host, with everything that it uses. It cannot be before a single method or constructor: a struct is preserved with all of them. A program that only runs with `shade` does not need it.

`@test` before a function in a module, without parameters and without a result, makes it a test. `shade --test file.shade` runs the tests of a file, and `shade --test folder` those of every file in a folder; `--filter <text>` only runs those with the text in their path. The source cannot call a test. Checks are in `std::testing` (`import "$lib/std/testing.shade";`): `expect(condition, text)`, `expect_equal(value, expected)`, `expect_not_equal(value, other)`, `expect_near(value, expected, tolerance)` and `add_failure(text)`. Each gives a `bool`, and the test continues after a failure.

These six attributes are the only ones.

## Patterns

**A list that grows.** Complete, and works for every `T`:

```shade
struct list<T> {
    private owned T[] items := null;
    private u64 count = 0;

    func size() -> u64 { return count; }
    func get(u64 index) -> ref T { return items[index]; }

    func add(T value) {
        u64 room = items :== null ? 0 : lengthof(items);

        if (count == room) {
            owned T[] larger := T[room == 0 ? 4 : room * 2];
            for (u64 i = 0; i < count; ++i) { larger[i] <- items[i]; }
            items <- larger;
        }

        items[count] <- value;
        count++;
    }

    func pop() -> T {
        count--;
        T last <- items[count];
        return last;
    }
}

list<i32> numbers;                  // no constructor needed
numbers.add(5);
numbers.get(0) = 6;                 // get returns a ref
list<owned ref node> nodes;
nodes.add(new node(1));
print(nodes.get(0).value);
```

**Failure without exceptions.** Return a `bool` and give the result through a `ref`:

```shade
func parse(string text, ref i64 result) -> bool {
    if (text == null || lengthof(text) == 0) { return false; }

    i64 value = 0;

    foreach (char c in text) {
        if (c < '0' || c > '9') { return false; }
        value = value * 10 + (u32(c) - '0');
    }

    result = value;
    return true;
}

i64 number;
if (parse("42", number)) { print(number); }
```

**Walking through a linked list**, with a `ref` that gets another address:

```shade
owned ref node first := new node(1);
first.next := new node(2);
ref node current := first;

while (current !== null) {
    print(current.value);
    current := current.next;        // := and not =, which would copy the node
}
```

## Errors and their causes

| Message or symptom | Likely cause |
|---|---|
| `Could not parse expression. Unknown token found.` | missing braces around a body, or syntax of another language |
| `Expected an expression.` | a trailing comma |
| `Expected a declaration or statement...` | a missing `;` or bracket, or a keyword that does not exist |
| `` `i32` and `u64` cannot be converted to the same type `` | an `i32` next to `lengthof(...)`: make the variable a `u64` |
| `... cannot be converted to ... automatically` | a narrowing integer conversion: write `i32(x)` |
| `... needs an address. Use :=` | `=` in the declaration of a reference |
| ``needs `:=` for `null` and `new`, and `<-` for every other value`` | `:=` with an existing owner or the result of a call |
| `... needs an owner` | `new` or a new array for a type without `owned` |
| `A value that is null is used.` (runtime) | a `ref`, array or `string` without a value: its zero value is `null` |

Before you finish, check every `=` next to a `ref`, `ptr`, `owned` or `[]`, every index and `lengthof` for `u64`, and every body for braces. If the `shade` command is available, run the code.
