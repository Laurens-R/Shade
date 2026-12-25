# Statements

## Simple statements

Variable declarations, assignments, expressions and `return` are simple statements. They end with `;`.

```shade
i32 total = 0;
total = total + 1;
report(total);
```

## Blocks

A block is a list of statements between `{` and `}`. It can be empty.

The bodies of functions, `if`, `else`, `for` and `while` are always blocks. The braces are required, even for a single statement.

A block can also be a statement of its own. Its variables only exist inside that block, and an object that is owned there is released at its end.

```shade
{
    owned ref file f := new file("a.txt");
}                       // f is released here
```

A `;` without a statement is allowed and does nothing. This also holds for a `;` after a closing brace, as in `func f() { };`.

## if

```shade
if (a) {
    first();
} else if (b) {
    second();
} else {
    third();
}
```

- The condition is an expression in parentheses. The parentheses are required.
- `else if` and `else` are optional.
- `else` comes last.
- Any number of `else if` branches is allowed.
- The first branch with a true condition is executed. If there is none, the `else` branch is executed.

A condition is [converted](types/conversions.md#automatic-conversions) to `bool` automatically, as in C: `if (count)` is the same as `if (count != 0)`. This holds for every statement with a condition.

## while

```shade
while (some_condition) {
    step();
}
```

The condition is evaluated before each pass. The body is repeated as long as the condition is true.

## for

```shade
for (i32 i = 0; i < 10; ++i) {
    step(i);
}
```

The header has three parts, separated by `;`:

1. the initializer, executed once before the loop
2. the condition, evaluated before each pass
3. the update, executed after each pass

- All three parts are required; none can be left empty. Write any other loop with `while`.
- The initializer can declare the loop variable. That variable is only visible in the `for` statement, see [Variables](variables.md).
- The update cannot make a `ref` or `ptr` refer to a [new struct value](structs.md#objects-with-their-own-memory) or a new `string`, as in `r := file(2)`. Such a value exists until the end of the block, so each pass would leave one behind. Use an `owned ref` with `new` instead. The same holds for the condition of a `for` and a [`while`](#while), as in `while (see({ f := file(1) }))`. A new value can be passed directly to a `ref` parameter there, as in `while (look(file(1)))`, because it is released after the condition. The same rules hold for a [lambda](functions.md#lifetime-of-a-lambda): `f := () { };` is an error in an update, and `while (any(items, (i32 x) -> bool { return x > 0; }))` is allowed.

## foreach

`foreach` executes its body once for each element.

```shade
owned i32[] items := { 1, 2, 3 };

foreach (i32 x in items) {
    x = 0;          // changes only the copy
}

foreach (ref i32 x in items) {
    x = 0;          // changes the element
}
```

The type of the variable decides what it gets: a plain type gets a copy of the element, as with `=`, and a `ref` or `ptr` refers to the element, as with `:=`. `var` also gives a `ref`: `var x` is the same as `ref i32 x` here. If the elements are arrays, it gives a `T[]`. If they are a `ptr`, it is an error, as in every other declaration with [`var`](types/type-expressions.md#inferred-types).

The variable is only visible in the body.

`foreach` works on arrays, both `T[]` and `T[n]`. It also works on [strings](#characters-of-a-string), but not on structs.

The expression after `in` is calculated once, before the first pass. If it gives a temporary array, such as the result of a call, that array exists until the loop ends, so a reference can refer to its elements. A [list](types/arrays.md#arrays) becomes a dynamic array with the type of the variable, without its modifiers. With `var`, a list is an error, because nothing determines its type.

```shade
foreach (var x in make()) { }           // ok: x refers to an element of the result
foreach (i32 x in { 1, 2, 3 }) { }      // ok: a new array of i32
foreach (var x in { 1, 2, 3 }) { }      // error: the type is not known
```

The length of the array is read again before each pass. If the body replaces the array, the loop continues at the next position in the new one, and ends when that has no more elements. A reference to an element of the old array follows the rules for a [released object](structs.md#using-a-released-object).

```shade
owned i32[] items := { 1, 2, 3, 4 };

foreach (i32 x in items) {
    items := i32[2];                    // passes: 1 and 0
}
```

`foreach` does not give the index of an element. Use a `for` if you need it.

### Characters of a string

With a string, `foreach` gives each whole [character](types/primitive-types.md#characters) as a `char`:

```shade
foreach (char c in "h€") { }        // 'h' and '€'
```

- The variable gets a copy, with the rules for `=`. `var c` is a `char`. A `ref` or `ptr` is an error, because the string stores bytes, and not a `char`.
- The loop goes through the text that the string had at the start. If the body gives the variable another string, that has no effect on the loop.
- A string that is null is a runtime error. An empty string has no passes.

## return

```shade
return a + b;
```

`return` ends the function and gives the value of the expression to the caller.

In a function without a return type, `return;` ends the function. `return` with a value is a compile error there, and `return;` is a compile error in a function with a return type.

A local variable that is returned is moved to the caller automatically, without `<-`. This also holds for an ordinary or `owned` parameter, and for either of these in a branch of a `? :`, because nothing can use them afterwards. The text of a `string` is therefore not copied, and an `owned ref` can be returned. Other values, such as a field, are copied as with `=`.

```shade
func make() -> owned ref node {
    owned ref node n := new node(5);
    return n;           // moved
}
```

## break and continue

`break` stops a loop. `continue` goes to the next pass; in a `for`, the update is still executed first.

```shade
for (i32 i = 0; i < 10; ++i) {
    if (i == 2) { continue; }   // skips 2
    if (i == 5) { break; }      // stops
    print(i);                   // 0 1 3 4
}
```

Both apply to the innermost loop, and are a compile error outside a loop. They cannot name an outer loop.

## Ending the program

`exit` ends the program immediately. It can be followed by an exit code; without one, the code is 0. The code is an `i32`, and is [converted](types/conversions.md#automatic-conversions) with the normal rules. How much of it the operating system keeps is not defined by Shade. `exit` can be used in every function, and in a [module-level statement](modules.md#module-level-statements), but not as the update of a `for`.

```shade
func f(i32 x) -> i32 {
    if (x > 0) { return x; }
    exit 1;         // no return needed after this
}
```

Nothing after `exit` is executed, so a path that ends with `exit` does not need a `return`.

If another program runs Shade as its [host](functions.md#exchanging-values-with-the-host), only the Shade program ends. The host receives the code.

The variables of modules are released when the program ends. If a destructor that runs then uses `exit`, its code is that of the program, and the other variables are not released.

Destructors no longer run after `exit`. Release an object first if it must still be cleaned up, for example with `f := null;` for an `owned ref`.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Missing `;` | A simple statement does not end with `;` | compile |
| Missing braces | The body of a function, `if`, `else`, `for`, `foreach` or `while` is not a block | compile |
| Missing parentheses | The condition of an `if` or `while`, or the header of a `for` or `foreach`, is not in parentheses | compile |
| Invalid condition | A condition cannot be [converted](types/conversions.md#automatic-conversions) to `bool` | compile |
| `else` without an `if` | An `else` or `else if` does not directly follow the block of an `if` or `else if`. This includes every branch after an `else`. | compile |
| Invalid header of a `for` | The header does not have exactly three parts, or one of them is empty | compile |
| New value in a loop | The update of a `for`, or the condition of a `for` or `while`, makes a `ref` or `ptr` that is stored refer to a new struct value, a new `string` or a lambda | compile |
| `foreach` over something else | The value after `in` is not an array or a string | compile |
| Invalid variable of a `foreach` | The type of the variable does not fit the elements, with the rules for `=`, or for a `ref` or `ptr` those for `:=`. Also a `ref` or `ptr` for the characters of a string | compile |
| `return` outside a function | A `return` is a module-level statement | compile |
| `return` with a value | A function without a return type, a constructor or a destructor returns a value | compile |
| `return` without a value | `return;` is used in a function with a return type | compile |
| Returned value has another type | The value after `return` cannot be converted automatically to the return type | compile |
| Returned value cannot be copied | The value after `return` exists already and is not a local variable or parameter, and its type can only be moved | compile |
| `break` or `continue` outside a loop | The statement is not in the body of a `for`, `foreach` or `while` | compile |
| Invalid exit code | The value after `exit` cannot be converted automatically to an `i32` | compile |

For a path without a `return`, see [Functions](functions.md#errors). For a returned `ref` to a local variable, see [Structs](structs.md#errors). For declarations and assignments, see [Variables](variables.md#errors).
