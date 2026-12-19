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
    owned ref file f <- new file("a.txt");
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

A condition is [converted](types.md#automatic-conversions) to `bool` automatically, as in C: `if (count)` is the same as `if (count != 0)`. This holds for every statement with a condition.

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

## foreach

`foreach` executes its body once for each element.

```shade
i32[] items = { 1, 2, 3 };

foreach (i32 x in items) {
    x = 0;          // changes only the copy
}

foreach (ref i32 x in items) {
    x = 0;          // changes the element
}
```

The type of the variable decides what it gets: a plain type gets a copy of the element, as with `=`, and a `ref` refers to the element, as with `:=`. `var` also gives a `ref`: `var x` is the same as `ref i32 x` here.

The variable is only visible in the body.

`foreach` works on arrays, both `T[]` and `T[n]`. It does not work on strings, because a byte is not always a whole character in UTF-8, nor on structs.

`foreach` does not give the index of an element. Use a `for` if you need it.

## return

```shade
return a + b;
```

`return` ends the function and gives the value of the expression to the caller.

In a function without a return type, `return;` ends the function. `return` with a value is a compile error there, and `return;` is a compile error in a function with a return type.

A local variable that is returned is moved to the caller automatically, without `<-`. The text of a `string` is therefore not copied, and an `owned ref` can be returned. Other values, such as a field, are copied as with `=`.

```shade
func make() -> owned ref node {
    owned ref node n <- new node(5);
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

`exit` ends the program immediately. It can be followed by an exit code; without one, the code is 0.

```shade
func f(i32 x) -> i32 {
    if (x > 0) { return x; }
    exit 1;         // no return needed after this
}
```

Nothing after `exit` is executed, so a path that ends with `exit` does not need a `return`.

Destructors no longer run after `exit`. Release an object first if it must still be cleaned up, for example with `f = null;` for an `owned ref`.
