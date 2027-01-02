# Results and errors

This document describes how a function of the standard library reports that it failed. The structs are in `result.shade`, in the module `std`, and do not depend on any other module. A program can use them for its own functions too.

| Kind of failure | Example | What happens |
|---|---|---|
| Something that the program can handle | a file does not exist, or a text is not a date | The function returns a `result` with an error code. |
| A mistake in the program | a closed file is read, or a path is null | a runtime error |
| No memory left for a text or array | | a runtime error, as for every [value that the host creates](../host-interface.md#creating-values) |

## `std::result`

```shade
// for a function without a value
struct result {
    u32 error_code = 0;
    string error_text = null;

    constructor() { }
    constructor(u32 error) { ... }
    constructor(u32 error, string text) { ... }

    func is_ok() -> bool {
        return error_code == 0;
    }
}

const result result_ok = result();

// for a function with a value
struct result<T> {
    u32 error_code = 0;
    string error_text = null;
    T value;

    constructor() { }
    constructor(u32 error) { ... }
    constructor(u32 error, string text) { ... }
    constructor(ref T result_value) { ... }

    func is_ok() -> bool {
        return error_code == 0;
    }
}
```

- The code 0 means that the function succeeded. Every other code is an error.
- `error_text` is null if there is no error. Otherwise, the standard library always gives a text in English, meant for a person, such as ``The file `a.txt` does not exist.`` It can change in a later version, so a program should only compare the code.
- After a failure, `value` is the [zero value](../../language/variables.md#zero-value) of its type, unless the function says otherwise.
- The constructors make a failure, with or without a text, or a success with a value. `result_ok` is a success without a value. Because of the constructors, a result cannot be made with an initializer list.
- The constructor with a value needs a variable, because its parameter is a `ref`. If `T` is a number, one argument can therefore be an error code instead: `result<i32>(5)` is the error 5, and for a `result<u32>` that is so for a variable too. Use the field `value` there.
- They are two structs [with the same name](../../language/generics/creating-structs.md#structs-with-the-same-name).

```shade
import "$lib/std/console.shade";
import "$lib/std/file.shade";

std::result<string> text = std::files::read_text("notes.txt");

if (text.is_ok()) {
    std::console::print_line(text.value);
} else if (text.error_code == std::files::errors::not_found) {
    std::console::print_line("There are no notes yet.");
} else {
    std::console::print_error_line(text.error_text);
}
```

A value that cannot be copied is moved out of the result:

```shade
std::result<std::files::file> opened = std::files::open("a.txt");

if (opened.is_ok()) {
    std::files::file notes <- opened.value;
}
```

## Error codes

Each module that reports errors has a module `errors` in it, with a constant for every code that its functions can return:

```shade
module std {
    module time {
        module errors {
            const u32 invalid_date = 4000;
            const u32 invalid_text = 4001;
        }
    }
}
```

A code has one meaning in the whole standard library. A program can therefore pass on a result without losing where the error came from. Each module has its own range for that:

| Codes | For |
|---|---|
| 0 | no error |
| 1 to 999 | reasons of the operating system, which several modules share |
| 1000 to 1999 | `std::console` |
| 2000 to 2999 | `std::files` |
| 3000 to 3999 | `std::filesystem` |
| 4000 to 4999 | `std::time` |
| 5000 to 5999 | `std::collections` |
| 6000 to 6999 | `std::crypto` |
| 7000 to 99,999 | other modules of the standard library: each gets the next 1000 |
| from 100,000 | free for programs and other libraries |

A code never changes its meaning, and is not used again if it is removed.

### Reasons of the operating system

Each module only has the constants for the reasons that its functions can give. The same reason has the same name and code in each of them, so `std::files::errors::not_found` is equal to `std::filesystem::errors::not_found`.

| Code | Name | Meaning | `console` | `files` | `filesystem` |
|---|---|---|---|---|---|
| 1 | `other` | every reason that is not in this table. The text is that of the operating system. | yes | yes | yes |
| 2 | `not_found` | The file or folder, or a folder in its path, does not exist. | | yes | yes |
| 3 | `access_denied` | The user or the disk does not allow it. | | yes | yes |
| 4 | `already_exists` | There is already something with that path. | | yes | yes |
| 5 | `not_a_folder` | A folder is needed, but the path leads to something else. | | yes | yes |
| 6 | `is_a_folder` | The path leads to a folder, which is not possible here. | | yes | yes |
| 7 | `folder_not_empty` | The folder still contains something. | | | yes |
| 8 | `different_device` | It cannot be moved to another disk. | | | yes |
| 9 | `no_space` | The disk is full. | yes | yes | yes |
| 10 | `too_many_open_files` | The operating system does not allow another one. | | yes | yes |
| 11 | `in_use` | Another program uses it. | | yes | yes |
| 12 | `invalid_path` | The operating system does not accept the path, for example because it is too long or contains `\0`. | | yes | yes |

The operating systems do not always give the same reason. Windows can report a file that another program uses as `access_denied`.

The other codes are in the document of their module.

## In C++

Generic external functions [do not exist](../../language/generics/declarations.md), and the host would need a registered struct for each `result<T>`. The host therefore never sees a `result`:

- A host function that can fail has a `ref u32 error_code` and a `ref string error_text` as its last parameters. It only changes them if it fails.
- These functions are `private`. A public function in Shade makes the `result`:

```shade
@external_host
private func read_text_file(string path, ref u32 error_code, ref string error_text) -> string;

func read_text(string path) -> result<string> {
    result<string> text;
    text.value = read_text_file(path, text.error_code, text.error_text);

    return text;
}
```

The text is only made after a failure, so a function that succeeds does not need memory for it.

| In `lib/std/native` | Responsibility |
|---|---|
| `error_codes.hpp` | Only data: the same codes as in Shade, as constants in a namespace for each module |
| `system_errors` | Makes the code out of a `std::error_code`, by comparing it with the values of `std::errc`. It is the only place that does this. |
| `error_report` | Gives the code and the text to the last two parameters of a host function |

## Tests

`tests/standard_library` tests that each constant in Shade has the same value as in C++, that no code has two meanings, and that each code is in the range of its module. It also tests both structs, passing on a result, and the code and text of each reason that can be made on purpose.
