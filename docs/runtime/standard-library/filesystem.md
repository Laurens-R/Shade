# Filesystem

The module `std::filesystem` works with files and folders, but not with their contents. It is in `filesystem.shade`. For the contents, see [Files](files.md).

## Paths

A path is a `string`.

- Both `/` and `\` can be used between folders on Windows. On macOS, only `/` can.
- Every path that a function gives has `/`, on every platform.
- A relative path starts at the current folder of the process, and not at that of the source file.
- A null path is a runtime error. An empty one is `not_found`.

| Function | Example |
|---|---|
| `join(string folder, string name) -> string` | `join("a/b", "c.txt")` is `a/b/c.txt`. If `name` is absolute, the result is `name`. |
| `parent(string path) -> string` | `parent("a/b/c.txt")` is `a/b`. Empty if there is none. |
| `file_name(string path) -> string` | `file_name("a/b/c.txt")` is `c.txt` |
| `extension(string path) -> string` | `extension("a/b/c.txt")` is `.txt`. Empty for `c` and `.c`. |
| `absolute(string path) -> result<string>` | the complete path, without `.` and `..`. It does not have to exist. |
| `get_current_folder() -> result<string>` | |
| `get_temporary_folder() -> result<string>` | |

- Except for the last three, these only work with the text. They never look at the disk.
- `parent`, `file_name` and `extension` ignore a `/` at the end: `parent("a/b/")` is `a`, and `file_name("a/b/")` is `b`. The parent of `/` is empty.

## Information

```shade
enum file_kind { file, folder, other }

struct file_info {
    file_kind kind;
    u64 size;                       // in bytes, 0 for anything but a file
    std::time::timestamp changed;   // when the contents last changed
}
```

A time that does not fit in a `timestamp` becomes its first or last moment.

| Function | |
|---|---|
| `exists(string path) -> bool` | Also false if that cannot be determined. `get_info` gives the reason. |
| `get_info(string path) -> result<file_info>` | |
| `list(string folder, bool includes_subfolders = false) -> result<owned string[]>` | The paths of everything in the folder, each starting with `folder` as it was given. In the order of their bytes, so that it is the same on each platform. |

If a folder inside the folder cannot be read, `list` fails as a whole.

## Changes

Each of these returns a `result` without a value:

| Function | |
|---|---|
| `create_folder(string path)` | Also makes the folders around it. If the folder exists already, that is not an error. |
| `copy(string from, string to, bool replaces = false)` | Copies a file, or a folder with everything in it. `to` is the new path itself, not the folder to put it in. |
| `move(string from, string to, bool replaces = false)` | Moves or renames a file or folder. To another disk, it is `different_device`, and nothing is changed. |
| `remove(string path)` | Removes a file or an empty folder. `not_found` if there is nothing. |
| `remove_all(string path)` | Removes a file, or a folder with everything in it. If there is nothing, that is not an error. **This cannot be undone.** |

- Without `replaces`, something that exists at `to` is `already_exists`. With it, `copy` and `move` replace a file, and `copy` adds to a folder and replaces the files with the same name. `move` never replaces a folder.
- A file can only replace a file, otherwise the error is `is_a_folder`. A folder can only be added to a folder, otherwise it is `not_a_folder`.
- `move` to the same file or folder is not seen as something that exists already. This makes it possible to change only the capitals of a name, on a disk that does not see the difference. It does not hold for a link, or for a file with several names on the disk. `copy` to the same file or folder is always `already_exists`.
- Copying or moving a folder into itself is the error `inside_itself`.
- If `copy` or `remove_all` fails halfway, what has been done already stays.
- For `move`, another program can make a file at `to` between the check and the move. That file is then replaced.

## Symbolic links

Making and reading links is not in the first version, but a program can come across them:

- `exists`, `get_info` and `copy` use what the link leads to.
- `move`, `remove` and `remove_all` use the link itself, and never touch what it leads to. This also holds for a path with a `/` at the end.
- If `copy` finds a link to a folder that contains that link, or that it is already copying, it would never end. It stops there with `inside_itself`.
- `list` gives the path of a link, but does not look inside a folder behind it.

Changing permissions, and changing the current folder, are not in the first version either. The current folder belongs to the whole process, so it would also change for other runtimes.

## Errors

The constants in `std::filesystem::errors` are the [reasons of the operating system](results.md#reasons-of-the-operating-system), and:

| Code | Name | Meaning |
|---|---|---|
| 3000 | `inside_itself` | A folder is copied or moved to a place inside itself. |

## In C++

| Class in `lib/std/native` | Responsibility |
|---|---|
| `filesystem_functions` | The host functions |
| `filesystem_operations` | What these functions do with the disk, with a `std::filesystem::path` |
| `path_text` | Converts between a text and a `std::filesystem::path`, always as UTF-8. `std::files` uses it too. |
| `file_time` | Converts the time of a file, with a `.cpp` file for each operating system in `lib/std/native/platform` |
| `file_error` | The code and the text of a failure with a path. `std::files` uses it too. |

All functions use `<filesystem>`, with a `std::error_code` instead of exceptions.

`filesystem.shade` imports `time.shade`. `file_time` uses what the C++ library has: `file_clock::to_sys` on macOS, and `clock_cast` on Windows.

## Tests

`tests/standard_library` tests each function in a temporary folder of its own: files, folders, links, paths with other characters than ASCII, each error that can be made on purpose, and that `remove_all` leaves alone what a link leads to.
