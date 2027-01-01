# Console

The module `std::console` reads from the standard input, and writes to the standard output and the error output. It is in `console.shade`.

```shade
import "$lib/std/console.shade";

std::console::print("Name: ");
string name = std::console::read_line();
std::console::print_line(name);
```

## Writing

| Function | Output | New line after it |
|---|---|---|
| `print(value)` | standard output | no |
| `print_line(value)` | standard output | yes |
| `print_error(value)` | error output | no |
| `print_error_line(value)` | error output | yes |
| `flush() -> result` | | |

- Each `print` function has an overload for every number type, `bool`, `char` and `string`.
- A number is written as in a [conversion to text](../../language/types/primitive-types.md#strings). `bool` gives `true` or `false`. Infinity is `inf` or `-inf`, and not a number is `nan`.
- A `char` is written as UTF-8. One that is not valid, because it comes from [inside something else](../strings.md#host), is written as �.
- A `string` is written [as it is](../strings.md#the-command). A null string is a runtime error.
- A new line is always `\n`, on every platform and for both outputs.
- The standard output is buffered. It is written before something is read, before something is written to the error output, before a runtime error is shown, and when the program ends.
- The `print` functions do not report a failure, because a buffered text has not been written yet. `flush` writes everything that is waiting, and reports whether the standard output has failed since the start of the program.

`print_line` does what the old `print` of the command did. That function was declared by each program itself, in the global module. It no longer exists: `shade` and `shade-run` only supply the functions in `console.shade`.

## Reading

| Function | Result |
|---|---|
| `read_line() -> string` | the next line, without its new line. Null at the end of the input. |
| `read_character() -> result<char>` | the next character, also if it is a new line. The error `end_of_input` at the end. |

- A line ends with `\n`. A `\r` directly before it is left out too. Text after the last new line is a line as well.
- An empty line is an empty string, so it is not the same as the end of the input.
- If reading fails, that counts as the end of the input.
- The input is UTF-8. Bytes that are not valid become �, see [Valid UTF-8](../strings.md#valid-utf-8).
- `read_character` waits until the user has finished a line, because the operating system only passes on complete lines.

Not in the first version: colours, the cursor, the size of the window, and single keys.

## Errors

The constants in `std::console::errors` are the [reasons of the operating system](results.md#reasons-of-the-operating-system), and:

| Code | Name | Meaning |
|---|---|---|
| 1000 | `end_of_input` | There is nothing left to read. |

## In C++

| Class in `lib/std/native` | Responsibility |
|---|---|
| `console_output` | The `print` functions and `flush`. Replaces `print_functions`. |
| `console_input` | `read_line` and `read_character` |
| `console_reader` | The next bytes of the standard input, with a `.cpp` file for each operating system in `lib/std/native/platform` |

- The `print` functions in `console.shade` are external functions without anything around them. In C++, they are one template for each kind of value, with the output and the new line as its arguments.
- On macOS, `console_reader` uses `std::cin`. On Windows, `std::cin` loses characters outside ASCII that the user types. If the input is a console there, it uses `ReadConsoleW` and converts the text to UTF-8. If the input is a file or another program, it uses `std::cin`.
- `standard_output::write_bytes_unchanged` also holds for the error output from now on, because Windows otherwise writes `\r\n` there.

## Tests

`tests/standard_library` tests every type with each of the four functions, null, reading lines and characters of 1 to 4 bytes, `\r\n`, an empty line, a last line without a new line, the end of the input, and bytes that are not valid. `tests/command` tests that both outputs have the correct order and bytes.
