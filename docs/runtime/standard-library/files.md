# Files

The module `std::files` reads and writes the contents of files. It is in `file.shade`. Everything that does not need the contents, such as removing a file, is in [`std::filesystem`](filesystem.md).

Bytes are a `u8[]`, and text is a `string`. A `string` is always valid UTF-8, so reading bytes into one can change them: every sequence that is not valid becomes �. Nothing else is ever converted, also no new lines.

## Complete files

| Function | |
|---|---|
| `read_text(string path) -> result<string>` | |
| `read_bytes(string path) -> result<owned u8[]>` | |
| `write_text(string path, string text) -> result` | makes the file, or replaces its contents |
| `write_bytes(string path, const u8[] bytes) -> result` | the same |
| `append_text(string path, string text) -> result` | makes the file, or adds the text at its end |

```shade
import "$lib/std/console.shade";
import "$lib/std/file.shade";

std::result<string> text = std::files::read_text("notes.txt");

if (text.is_ok()) {
    std::console::print_line(text.value);
} else {
    std::console::print_error_line(text.error_text);
}
```

If writing fails halfway, the file contains a part of the new contents.

## The struct `file`

`open(string path, open_mode mode = open_mode::read) -> result<file>` opens a file:

| `open_mode` | File does not exist | File exists |
|---|---|---|
| `read` | `not_found` | only reading, from the start |
| `write` | is made | only writing, and its contents are removed |
| `append` | is made | only writing, always at the end |
| `update` | `not_found` | reading and writing, from the start |
| `create` | is made | `already_exists` |

A file that was opened with `create` is only open for writing, as with `write`.

| Method | |
|---|---|
| `open(string path, open_mode mode = open_mode::read) -> result` | The same as the function, for a variable that exists already. If it has an open file, that one is closed first. If its last bytes cannot be written, that error is the result, and the new file is not opened. |
| `is_open() -> bool` | |
| `read(u8[] buffer) -> result<u64>` | Fills the buffer, and gives the number of bytes. That is less than the length of the buffer only at the end of the file or after a failure, and 0 if nothing is left. |
| `read_line() -> result<string>` | The next line, with the same rules as [in the console](console.md#reading). At the end of the file, `value` is null. That is not an error. |
| `write(const u8[] bytes) -> result`, `write(string text) -> result` | |
| `seek(i64 offset, seek_origin origin = seek_origin::start) -> result` | `seek_origin` has `start`, `current` and `end`. A place before the start is the error `invalid_position`. |
| `position() -> result<u64>`, `size() -> result<u64>` | In bytes. The size includes what has been written but not flushed. |
| `flush() -> result` | Passes everything that is waiting to the operating system |
| `close() -> result` | Also reports whether the last bytes could be written. Closing a closed file does nothing. |

- A `file` can be moved, but not copied. Its destructor closes it, and cannot report a failure. Use `close` if that matters.
- The zero value is a closed file.
- Every method except `open`, `is_open` and `close` is a runtime error for a closed file. Reading a file that is only open for writing, or the other way around, is one too. The error has the line in `file.shade`, because that is where the host function is called.
- After `exit` or a runtime error, no destructor runs in Shade. The [data of the host](../host-interface.md#data-of-the-host) then closes the files that are still open, so the bytes that were waiting are still written.

## Errors

The constants in `std::files::errors` are the [reasons of the operating system](results.md#reasons-of-the-operating-system), and:

| Code | Name | Meaning |
|---|---|---|
| 2000 | `invalid_position` | `seek` to a place before the start of the file |

## In C++

| Class in `lib/std/native` | Responsibility |
|---|---|
| `file_functions` | The host functions |
| `open_file_list` | The open files of one runtime, in the data of the host |
| `open_file` | One `std::fstream` with its mode |
| `line_reader` | Reads a line, for `std::console` and `std::files` |

- The struct `file` only has a private `u64`: the number of the file in the list. Each file gets a new number, which is never used again. A closed file is 0.
- Files are opened with `std::ios::binary`. `create` uses `std::ios::noreplace`.
- C++ requires a `seek` between reading and writing. `open_file` does this itself.
- A `std::fstream` does not tell why it failed. Both C++ libraries leave the reason in `errno`, but the C++ standard does not promise that. `open_file` sets it to 0 first, and gives `other` if it is still 0 afterwards. The tests check the reasons on each platform.
- macOS can open a folder as a file, and only fails while reading. `open_file` therefore checks first, and gives `is_a_folder`.

## Tests

`tests/standard_library` tests each mode with a file that exists and one that does not, each method, each runtime error, reading and writing in turns, every byte from 0 to 255, `\r\n`, text that is not valid, a path with other characters than ASCII, and a file that is still open at the end, at `exit` and at a runtime error.
