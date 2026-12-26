# Loading the sources

This document describes how the compiler performs an [`import`](../language/modules.md#importing-files). That happens while the lexer converts the files to tokens, before the parser starts.

## Overview

`source_loader` reads the main file and every imported file, and has the lexer convert them to tokens. All files write to **one shared list**. At an import, the lexer pauses, and the tokens of the imported file are added first.

```text
                ┌── lexer of main.shade ──┐
source_loader ──┤                         ├──> one list of tokens ──> parser
                └── lexer of a.shade ─────┘
```

- The loader knows nothing about the language, except the form of an `import`. It does not know what a module, function or bracket is, and inserts a file [wherever the import is](../language/modules.md#place-of-an-import).
- The parser knows nothing about imports. It receives one list of tokens, as for a program of one file, and decides whether the result is correct.
- The lexer only knows the keyword `import`. Finding and opening files, and recognising those that are already loaded, belong to the loader.
- Each token is made once, at its final place in the list. No token is moved, changed or read again to perform the imports. A program without imports only pays for one comparison for each word.
- Every file has a lexer of its own, so a comment or string that is not closed never continues in another file, and each token has the line and column of its own file.
- The list is complete before the parser starts, because the AST has pointers to the tokens in it.

## Files and parts

An import divides the file that contains it: a piece before it and a piece after it. A continuous piece of one file is a **part**. The parts are numbered in the order of the big source:

```shade
// main.shade
i32 x = 1;              // part 0
import "a.shade";       // part 1: all of a.shade
i32 y = 2;              // part 2
```

Two tables in `compile_context` describe them:

| Table | Contents of an entry |
|---|---|
| files | The [name](#names-of-files) of the file, and its real path. The main file is number 0. |
| parts | The number of the file, and the line and column in that file where the part starts |

An import of a file that was already loaded adds nothing, and does not start a new part.

### Positions

A `source_position` consists of the number of the part, the line and the column, in that order. `language_token` has the same three fields. All are 32 bits, so a token does not become larger.

- **A position is unique.** Without the part, two files would both have a 12:5.
- **The order of positions is the order of the big source.** The number of the file would not give that, because part 2 above belongs to the same file as part 0. The [order of module-level statements](parser/definitions.md#module-level-statements), the [marks for errors](parser/ast.md#definitions-with-an-error) and the order of the errors of the [code analysis](code-analysis.md#errors) all depend on it.
- Two symbols at the end of one file and the start of another are not adjacent, so a `<` in both never becomes a `<<`. `are_adjacent_symbols` compares the part too.
- Only text for the user, and the positions in the bytecode, need the file. They find it through the table of parts.
- `find_position` of `source_table` goes the other way, for the [language server](../integrations/lsp.md#the-definition-around-the-cursor). It receives a real path, a line and a column, and gives the `source_position`: the last part of that file that starts at or before that place. It gives nothing for a file that is not in the table. The first part of a file starts at 1:1, and every next one at the keyword `import` before it.

## Steps

The loader has a list of files that are not finished yet, each with its lexer. The last one is the current file. It is a loop, and the loader does not call itself. A long chain of imports therefore only needs memory, and cannot use up the stack of the thread on which a host runs the compiler. There is no limit to its length.

1. Register the main file as loaded, start a part, and add its lexer to the list of files.
2. Let the lexer of the last file continue, until it has read the keyword `import` or its file ends.
3. If the file has ended, remove it from the list of files. If none is left, loading is complete. Otherwise, start a new part for the file that is now the last one, and repeat step 2.
4. At an `import`, let the lexer read the string and the `;`. These and the keyword are not added to the tokens.
5. [Find the file](#finding-a-file). If it was not [loaded before](#each-file-once), register it, start a part, and add its lexer to the list of files.
6. Repeat step 2.

The lexer receives the number of the part before it continues. Its tokens and errors therefore have the right number from the start.

### The lexer

| Method | Effect |
|---|---|
| `read_until_import` | Adds tokens to the shared list, up to the next keyword `import`. Returns the position of that keyword, or nothing at the end of the file. |
| `read_text` | If a string literal comes next, moves past it and returns its value. Otherwise, it does nothing. |
| `read_end_of_statement` | If a `;` comes next, moves past it. Returns whether it was there. |
| `set_part` | Gives the number of the part for everything that follows |

- `read_text` and `read_end_of_statement` never add a token. A mistake in the string itself, such as one that is not closed, is an ordinary error of the lexer.
- The lexer does not look at the tokens around an `import`. It is a keyword, so it can never be a name. In a string or comment, it is not a word of its own.
- The lexer keeps its place in the source between the calls.

## Each file once

Files can import each other. A file must therefore be recognised, also if it is imported through another path. The loader keeps the **real path** of each file: absolute, without `..`, and with all symbolic links followed (`std::filesystem::canonical`). On macOS and Windows, this also gives upper and lower case as they are on the disk.

- The text in the import is never compared, because it says nothing without the folder. The [file is found](#finding-a-file) first, and then its real path is used.
- The loader looks up the real path in the set of registered files. If it is there, the import has no effect. It makes no difference whether that file is finished or still in the list of files.
- A file is registered **before** its imports are performed, and is never removed. Each file is therefore added to the list of files at most once, so the loop always ends, whatever the files import.
- The main file is registered in the same way. A file that imports itself, or that imports the main file, has no effect.

| Files | List of tokens |
|---|---|
| `main` imports `a`, `a` imports `b`, `b` imports `a` | `main` with `a` at its import, and `b` in `a` at its import. The import in `b` adds nothing. |
| `main` imports `a`, `a` imports `main` | `main` with `a` at its import. The import in `a` adds nothing. |
| `a` imports itself | `a`, once |
| `main` imports `a` and `b`, which both import `c` | `c` is at the import in `a`. The import in `b` adds nothing. |
| `ui/a` and `game/b` both import `"circle.shade"`, and both folders have that file | Both `ui/circle.shade` and `game/circle.shade`, each at its own import. They are different files. |
| `ui/a` imports `"circle.shade"`, and `game/b` imports `"../ui/circle.shade"` | `ui/circle.shade`, once. It is the same file. |

A cycle is not an error and gives no warning. It can have an effect on the order of module-level statements: in the first row, the statements of `b` run before those of `a` that come after its import. If `b` then uses a variable of `a` that has no value yet, that is the [ordinary error](../language/modules.md#program-start) for it.

## Finding a file

`source_finder` replaces each `\` in the path by a `/`. It then tries the folder of the file that contains the import, and after that the *import folder*, in the [order of the language](../language/modules.md#finding-a-file). It uses the first path that leads to a file. A folder with that name is skipped. If the file exists but cannot be read, that is an error, and the search does not continue.

- The folder of a file is that of the path by which it was found, and not of its real path.
- An absolute path replaces the folder, which `std::filesystem::path` already does when the two are joined.
- `import_folder` of `compile_options` is the lib folder. The compiler does not know where it comes from. The command fills in the folder `lib` next to itself. `command_folder` takes the folder of `executable_path`, which finds the path of the command with `_NSGetExecutablePath` on macOS and `GetModuleFileNameW` on Windows.
- This is not the folder for [libraries of C](../runtime/external-functions.md), which the host gives to the runtime with `add_library_folder`.
- The unused `lookup_paths` of `compile_context` are removed.

### Fixed folders

A path that starts with a `$` begins with the name of a [fixed folder](../language/modules.md#fixed-folders). After `\` has been replaced, `source_finder` compares the text up to the first `/` with the names in `spelling.hpp`:

| Name | Replaced by |
|---|---|
| `$project` | `project_folder` of `compile_options`. If that is empty, the folder of the path that was given to `compile_from_path`. |
| `$lib` | `import_folder` of `compile_options` |

- The result is the only path that is tried.
- `project_folder` is only used for `$project`. An import without it is still looked for in the folder of its own file first, also in the main file.
- The command does not fill in `project_folder`.
- After that, it is a path as every other one. The [real path](#each-file-once) therefore recognises a file that is imported both as `"$project/ui/circle.shade"` and as `"circle.shade"`.
- The [name of the file](#names-of-files) contains the folder and not the `$`, so that it can be opened: `scripts/ui/circle.shade` for `"$project/ui/circle.shade"` after `shade scripts/main.shade`.
- Only an import has these names. In every other string, `$lib` is ordinary text.

### Texts of the host

A host can have a newer text of a file than the disk, such as an editor with changes that are not saved. It gives these texts in `open_files` of `compile_options`, by the real path of the file.

- `source_finder::read` first looks in `open_files`, and then on the disk. It receives the real path, which the loader already has to recognise a file that was [loaded before](#each-file-once).
- Only the text is replaced. Finding a file still uses the disk, so an import of a file that has never been saved is an error.
- The main file is registered before it is read, just as an imported file. If it does not exist on the disk, it can still be in `open_files`.

### Names of files

The name of a file is used in every message:

| File | Name |
|---|---|
| main file | the path that was given to `compile_from_path` |
| main text | `source_name` of `compile_options`, which can be empty |
| imported file | the folder in which it was found, followed by the path in the import, without unnecessary `.` and `..` (`lexically_normal`) |

With `shade scripts/main.shade`, an import of `"../shapes/circle.shade"` therefore has the name `shapes/circle.shade`. It is relative to the same folder as the path that the user has written, so an editor can open it. A file from the lib folder of the command has a complete path.

`source_table` also has the real path of each file, and `get_path` gives that of a position. It is for a program that must find the file itself, and is never used in a message. It is empty for a main text.

## Errors

| Error | Text | Place |
|---|---|---|
| File not found | The file \`a.shade\` cannot be found. | the string |
| File cannot be read | The file \`a.shade\` cannot be read. | the string |
| Unknown folder name | \`$library\` is not a known folder. Use \`$project\` or \`$lib\`. | the string |
| Folder does not exist | \`$project\` cannot be used, because there is no project folder. | the string |
| Folder does not exist | \`$lib\` cannot be used, because there is no lib folder. | the string |
| Import without a string | Expected the path of a file between quotes after \`import\`. | `import` |
| Missing `;` | Expected a \`;\` after the path of the file. | the string |

- The loader goes on with the rest of the file after each error, so that all of them are reported together, with those of the lexer.
- The text of a file is that of the import, also with a `$`.
- After every error in the table except the missing `;`, the parser does not run. The declarations of the file are missing, and every use of them would give another error.
- After a missing `;`, the file is still loaded, and the parser runs.
- An import that gives an invalid result, such as a struct inside a function, is an ordinary error of the parser at the place in the imported file.

A `diagnostic` contains the name of the file, next to the line and the column. `compile_context` fills it in. An error in an [instance](parser/struct-instances.md#errors-in-an-instance) has a second position in its text. That one starts with the name of the file if it is another file than that of the error: `(shapes/list.shade:12:20)`.

## Bytecode

The bytecode has the names of all files, with the same numbers as in the table of files. `function_context` finds the file of a position through its part. The [position of a runtime error](code-generation/bytecode.md#positions) and the [lines that created a block](../runtime/memory.md#showing-and-limiting-memory) then have the right file, without a change in the runtime.

A warning about the bytecode, such as for a [macro of which a call stays](optimizer.md#macros), goes the other way. `get_position` of `source_table` makes a `source_position` of a `bytecode_position`: the first part of that file, the line, and column 0, because the column is not known. The part is only used to find the name of the file. A file can have several parts, so this position cannot be compared with others.

## Source files

| File in `compiler/frontend/source` | Responsibility |
|---|---|
| `source_loader` | The steps above |
| `source_finder` | Finds the path of an imported file, and reads a file. The only class that uses the file system. |
| `source_table` | The files and parts, finding the file of a position, and making a position of one in the bytecode or of a place in a file. `compile_context` owns it. |

`command_folder` is in the folder `cli`. `executable_path` is in [`shared/runtime`](../runtime/standalone-programs.md#classes), with a `.cpp` file for each operating system, as for [`thread_stack`](../runtime/loading-and-running.md#classes).

```cpp
class source_loader {
    public:
        source_loader(compile_context &context, const compile_options &options);

        /// Empty if a file is missing, so that the parser cannot run.
        std::optional<std::vector<language_token>> load_file(const cstring &path);
        std::optional<std::vector<language_token>> load_text(const cstring &source);
};
```

`compile_from_path` uses `load_file`, and `compile_from_source` uses `load_text`. Everything after that is the same for both.

## Order of building

1. `source_position` and `language_token` get the number of the part, which is always 0. Errors are logged with a position instead of a line and a column. Nothing changes for the user, and all existing tests must pass.
2. `source_table`, the name of the file in `diagnostic`, and the file in the bytecode.
3. The lexer writes to a list that it receives, and pauses at an `import`. The method `tokenize` is no longer needed.
4. `source_finder` and `source_loader`, and `import_folder` and `project_folder` in `compile_options`.
5. `command_folder`, and the lib folder in the command.
6. The error that `import` is not supported yet is removed from `expression_parser`.

## Tests

| Folder | Tests |
|---|---|
| `tests/lexer` | Pausing at an `import` and continuing after it, with the right part. An `import` in a string and in a comment. |
| `tests/source` | The loader: the list of tokens and the parts, each error with its place, and finding a file in both folders, with an absolute path, `/` and `\`, and with `$project` and `$lib` from files in other folders, including their errors. `$project` with a folder of the host, for a main file and for a text. Cycles of one, two and three files, a cycle through a symbolic link or `..`, a long chain of files, and two different files that are imported with the same text. |
| `tests/parser` | The same position in two files: the order of statements, the marks for errors, and two lambdas. Symbols that are not adjacent because they are in two files. |
| `tests/programs` | Complete programs of several files: the order of module-level statements, an import inside a module, struct and function, a module in several files, and runtime errors in an imported file |
| `tests/command` | The name of the file in each kind of error, and the lib folder |

The tests write their files to a temporary folder. `lexer_benchmarks` also measures the loader for the complete source as one file, and divided over 100 files. For one file, the time must be the same as that of the lexer before this design, apart from the differences between measurements.
