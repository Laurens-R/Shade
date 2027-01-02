# Language server

`shade-lsp` is a program that gives an editor information about Shade code: errors while typing, go to definition, hover, completion and more. It speaks the [Language Server Protocol](https://microsoft.github.io/language-server-protocol/) (LSP), so every editor that supports this protocol can use it.

## Principles

- The server only uses the frontend of the compiler. It never makes bytecode, and never runs a program.
- Everything that it knows about the code comes from [`program_structure`](../compiler/parser/definitions.md). It does not use the AST, the code map or the tokens of the parser.
- It has no rules of the language of its own. Names are looked up with the methods of `program_structure`, and errors are those of the compiler.
- After a change, the complete program is analyzed again. The lexer, parser and code analysis take about 2 microseconds for each line, so 10 milliseconds for 5,000 lines. Analyzing only a part of a program is therefore not needed.

## Place in the project

```text
editor <── stdin, stdout ──> shade-lsp ──> compiler/frontend ──> shared
```

| Target | Contents | Uses |
|---|---|---|
| `lib_shade_lsp` | everything in `integrations/lsp`, except `main.cpp`. An object library, so that the tests can use it. | `lib_shade_compiler`, `lib_shade_shared` |
| `shade-lsp` | `main.cpp`, and the implementations of `executable_path` and `standard_output` for the operating system | `lib_shade_lsp`, `lib_shade_compiler`, `lib_shade_shared` |

- Nothing uses the backend, the runtime or `asmjit`.
- `executable_path` and `standard_output` belong to libraries that need the runtime, but these two classes use nothing of it. `shade-lsp` therefore compiles only their files. They are not in `lib_shade_lsp`, because the tests already have them from the other libraries.
- `integrations/vscode` contains the [extension for Visual Studio Code](vscode.md). It colours the code, starts `shade-lsp`, and can run a program and its unit tests.

### JSON

The messages of the protocol are JSON. They are read and written with [nlohmann/json](https://github.com/nlohmann/json), a single header in `vendor/nlohmann` (version 3.12.0). Only `message_connection`, `protocol_conversion` and `language_server` include it. All other classes use ordinary structs, so they can be tested without JSON.

## Changes to the frontend

| Code | Change | Reason |
|---|---|---|
| `compiler` | `get_program_structure` and `get_source_table`, both of the last program, see [Entry point](../compiler/code-generation/code-organisation.md#entry-point) | The server needs them after compiling |
| `compile_options` | `stops_after_analysis`: `compiler` returns after the code analysis, so nothing is emitted | The server does not need bytecode |
| `compile_options`, `source_finder` | `open_files`: the texts that replace those on the disk, see [Texts of the host](../compiler/source-loading.md#texts-of-the-host) | The editor has changes that are not saved |
| `source_table` | The real path of each file, with `get_path`, see [Names of files](../compiler/source-loading.md#names-of-files) | The name of a file is only meant for messages |
| `source_table`, `source_loader` | The place in its file where each part starts, with `find_position`, see [Positions](../compiler/source-loading.md#positions) | The editor gives a place in a file, and positions can only be compared if the part is known |
| `function_definition`, `module_definition`, `function_argument`, `enum_entry` | `name_position`, see [Positions of definitions](../compiler/parser/definitions.md#positions-of-definitions) | Go to definition needs the place of the name |
| `type_definition`, `variable_definition` | `name_position` is also set for an enum, a local variable and a variable of a module | It was only set for structs and fields |
| `type_definition`, `function_definition`, `module_definition` | `range`, or `ranges` for a module: the start and end in the source | The server must know in which definition the cursor is |

### What stays valid

`program_structure` still contains pointers to the AST, and the AST and `related_token_capture` refer to tokens and a code map that no longer exist after compiling. The server must not use:

- `ast`, `variable_expression`, `default_value` and `related_node`, except to see whether a pointer is empty
- `related_token_capture`, and every field with the index of a token

Names, types, positions, ranges and marks such as `is_private` have their own memory. They stay valid until the `compiler` compiles the next program, or is destroyed.

## Programs

The compiler compiles one main file with everything that it imports. An imported file can need declarations of the files around it, so it can have errors when it is compiled by itself.

- Every open file is the main file of a program of its own, unless another open file imports it. There is no setting for a main file: what the editor checks is what `shade` compiles for the open file.
- An imported file that needs the files around it shows errors as long as none of the files that import it is open.
- A file belongs to a program if it is in the `source_table` of its last analysis, or of its last correct one.
- `project_folder` of `compile_options` is empty, so that `$project` is the folder of the main file.
- `import_folder` is the lib folder: that of the setting, or else the folder `lib` next to `shade-lsp`. That is the same folder as for the [`shade` command](../runtime/loading-and-running.md#the-command) if the two are installed together.

### Analyses

`program_analysis` does one analysis, and never changes afterwards. It has its own `compiler`:

```cpp
compile_options options;
options.stops_after_analysis = true;
options.import_folder = lib_folder;
options.project_folder = project_folder;
options.open_files = open_files;

p_compiler.compile_from_path(main_file, options);
```

For each program, the server keeps two of them:

| Analysis | Used for |
|---|---|
| the last one | errors, and every lookup |
| the last one without errors | a lookup that finds nothing in the last one |

The second one is needed because code is often incomplete while the user is typing:

| Mistake | Result of the last analysis |
|---|---|
| `p.` without a name, or a `(` that is not closed | Only the function around it has an error. All other definitions are there. |
| a missing `}` | The definition around it and everything after it are missing |
| an import that cannot be found | The parser does not run, so there are no definitions at all |

- If the last analysis has no errors, both are the same object.
- An analysis in which the parser did not run has no definitions, only the primitive types. If there is a correct one, only that one is used, because a completion with nothing but primitive types would otherwise count as a result.
- A result from the last correct analysis can be a few lines off, because the text has changed since then. That is accepted: it is right again as soon as the code is correct.

If the compiler throws a `compiler_exception`, the server writes its text to the log of the editor with `window/logMessage`. The analysis is not used, and the errors of the one before it stay visible.

## Main loop

The server has two threads:

| Thread | Work |
|---|---|
| reader | Reads messages from stdin, and adds them to a queue. It stops after `exit`, because the editor does not have to close stdin, and the server would then wait forever. |
| main thread | Takes messages from the queue, analyzes programs, and writes all answers |

- The analysis runs on the main thread, because a second thread has a much smaller stack on macOS and the parser is recursive.
- Only the main thread uses the compiler and its results, so these need no locks.

The main thread repeats these steps:

1. Wait for a message. If programs must be analyzed, wait at most until 200 milliseconds after the last change.
2. If there is a message, handle it. A change only stores the new text, and marks the programs with that file. A request for information first analyzes the marked program of its file, so that its answer always fits the text in the editor.
3. If the time has passed, analyze all marked programs, and send their [errors](#errors-in-the-editor).

A long series of changes in the queue therefore gives one analysis, and not one for each key.

## Messages

| Message | Effect |
|---|---|
| `initialize` | Stores the settings, and answers with what the server supports |
| `shutdown`, `exit` | Ends the server. The exit code is 0 if `shutdown` came first, and 1 otherwise, as the protocol requires. |
| `textDocument/didOpen`, `textDocument/didChange` | Stores the complete text of the file, and marks its programs |
| `textDocument/didClose` | Removes the text, so that the file on the disk is used again, and marks its programs. A program of which it was the main file is removed, and its errors are cleared. |
| `workspace/didChangeWatchedFiles` | Marks the programs that contain one of the files. The editor sends it if a file is changed by another program. A file that belongs to no program marks every program with errors, because it can be an import that was not found before. |
| `workspace/didChangeConfiguration` | Stores the new settings, and marks all programs |
| `textDocument/documentSymbol`, `definition`, `hover`, `completion`, `signatureHelp` | See [Features](#features) |

- The editor always sends the complete text (`TextDocumentSyncKind.Full`), so the server never has to apply a change to a text itself.
- A request before `initialize` gets the error `ServerNotInitialized`, and one after `shutdown` gets `InvalidRequest`.
- An unknown request gets the error `MethodNotFound`. An unknown notification is ignored.
- A message that is not valid JSON gets the error `ParseError`, and the server continues.
- On Windows, a line feed would be changed while reading and writing, and the length in the header would then be wrong. `main.cpp` prevents this with the existing `standard_output`, and with `standard_input` for the other direction.
- Nothing else may write to stdout.

### Settings

There is one, which is in `initializationOptions` of `initialize`, and in the field `settings` of `workspace/didChangeConfiguration`. In both, it is directly in the object, without the name of a section around it:

| Setting | Meaning |
|---|---|
| `libFolder` | The lib folder, absolute or relative to the folder that is open in the editor. It can be left out. |

## Files and positions

The editor and the compiler describe places differently:

| | Editor | Compiler |
|---|---|---|
| File | a URI, such as `file:///Users/me/a%20b.shade` | a real path, as the key of `open_files` and the result of `get_path` |
| Line | from 0 | from 1 |
| Column | from 0, in units of UTF-16 | from 1, in bytes of UTF-8 |

- `document_uri` converts between a URI and a path. The real path follows symbolic links. For an open file, the server always answers with the URI that the editor has used, because the editor would otherwise open the file a second time.
- Columns are converted with the text of the line. The server gets the text from `source_finder::read`, so it is the text that the compiler has used, also for a file that is not open.
- UTF-16 is the only encoding that every editor must support, so the server never asks for another one.

### The name at the cursor

`source_text` has the text of one file. It converts columns, and finds what is at a position. For this, it lets the [lexer](../compiler/source-loading.md#the-lexer) of the compiler divide the text of that one file into words and symbols. The server therefore has no second set of rules for names, strings and comments. A position in a comment gives nothing, and one in a string is not a name.

From the word at the cursor, it reads back over `::`, `.`, and complete pairs of `()`, `[]` and `<>`. The result is a list of parts:

| Source, with the cursor at the end | Parts |
|---|---|
| `std::io::pr` | the path `std::io::pr` |
| `player.position.` | the name `player`, the member `position`, and an empty member |
| `get_list()[0].na` | the function `get_list`, a call, an index, and the member `na` |

### The definition around the cursor

`definition_finder` finds the innermost definition of which the `range` contains the cursor. Outside every range, the cursor is in the global module.

All positions are compared in the order of the big source. An import can be [anywhere](../language/modules.md#place-of-an-import), so the content of a file can belong to a module that is opened in another file:

```shade
module geometry {
    import "shapes.shade";      // the cursor in shapes.shade is in geometry
}
```

[`find_position`](../compiler/source-loading.md#positions) of `source_table` converts the place of the cursor to a `source_position`. That includes the number of the part, so it can be compared with the start and end of a range directly.

It skips every [instance](../compiler/parser/struct-instances.md), because an instance has the same place as its template. The method of a [lambda](../compiler/parser/lambdas.md) does count, although it is generated.

## Looking up a name

`definition_finder` finds what the parts at the cursor refer to, in the order of the [language](../language/modules.md#name-lookup).

**The first part:**

1. In a function: its `variables` and `arguments`. In the body of a lambda, those of the functions around it follow, through `surrounding_function`.
2. In a method: the `fields` and `methods` of the struct. `this` is the struct itself.
3. `find_variable_by_relative_path`, `find_functions_by_relative_path` and `find_types_by_relative_path` of the module around the cursor, and `find_namespace_by_relative_path` for a module.
4. For a path of which the last name is not found: the enum with the rest of the path, and its `enum_entries`.

**Local variables** are searched in the list `variables`, and not with `find_variable`. The parser removes the variables of a block from the table of names when the block ends, so that function no longer finds them. Several blocks can have a variable with the same name. The server uses the last one of which `name_position` comes before the position of the cursor. The variables in a block of a module-level statement are found in the same way, in the `variables` of the module.

**Every next part** needs the type of the one before it:

| Part before it | Type |
|---|---|
| a variable, parameter or field | its `type_declaration` or `type`. For `var`, this is the type that the compiler has derived. |
| a call of a function or method | its `return_type`, if all functions with that name have the same one. Otherwise, it is unknown. |
| a call of a type, such as `point(1, 2)` | the type itself |
| an index | the type of the element |

A member is then looked up in the `fields` and `methods` of that type. For a generic struct, the type is an instance, such as `box<i32>`, so its members already have the right types. The place of a member in the source is the same as in the template.

If a type is unknown, there is no result. The server never guesses.

## Features

### Errors in the editor

After each analysis, the server sends the errors and warnings of the program with `textDocument/publishDiagnostics`:

| Field | Value |
|---|---|
| file | `get_path` of the position |
| start | the position of the `diagnostic` |
| end | the end of the name or symbol that starts there, or otherwise one character further |
| severity | error, or warning for one of `get_warnings` |
| related information | for an error in generic code: the position in `origin`, with the text "In the generic code." |

- The messages are sent for each file, so that an error in an imported file is shown there, also if that file is not open.
- A file that had errors before and has none now gets an empty list. The editor removes the old ones only then.
- If a file belongs to several programs, their errors are joined. The same error at the same place is sent once.
- An error without a place, such as a main file that cannot be read, is shown at the first character of the main file.
- The version of the text is sent along for an open file, so that the editor can ignore errors of an older text.

Errors that are found after the code analysis are not shown: those for the [limits of the generated code](../compiler/code-generation/limits.md), and the warning for a [macro of which a call stays](../compiler/optimizer.md#macros). They only appear when the program is compiled.

### Outline

`textDocument/documentSymbol` gives all definitions in one file as a tree: modules with their contents, structs with their fields and methods, enums with their names, functions, and variables of modules. A module that is opened several times is in the tree once for each part. Variables of a block, instances and generated definitions are left out. A definition is in the outline of the file in which it starts. If it ends in another file, the outline shows it up to the end of the file in which it starts, because the protocol has no range over two files.

### Go to definition

`textDocument/definition` gives the `name_position` of what is found. For a function with several definitions, it gives all of them, and the editor lets the user choose. The choice between [overloads](../language/functions.md#overloading) is stored in the AST, which the server does not use. A module gives all of its parts. A primitive type has no place in the source, so it gives nothing.

### Hover

`textDocument/hover` shows the declaration as it would be written in the source, without a body:

| Found | Text |
|---|---|
| function, method | `func m::largest(i32 a, i32 b) -> i32`, with one line for each definition |
| struct | `struct m::box<T>` |
| enum, name of an enum | `enum u8 m::color`, `m::color::red = 0` |
| variable, parameter, field | `i32 count` |
| module | `module m` |
| primitive type | nothing |

- `private` and `const` come in front, as in the source.
- A parameter with a default value ends with ` = ...`, because the value itself is only in the AST.
- `declaration_text` makes these texts. `signatureHelp` and `completion` use the same ones.

### Completion

`textDocument/completion` depends on what is before the cursor. The editor also asks for it after a `.` and a `:`.

| Before the cursor | Offered |
|---|---|
| a value and a `.` | the fields and methods of its type |
| a path and `::` | everything directly in that module, or the names of that enum |
| anything else | the local variables and parameters before the cursor, the members of the struct around it, and everything in its module and each enclosing one |

- A [private](../language/modules.md#visibility) declaration is only offered where it can be used. The type checker decides this with `check_declaration_access`, and with `is_inside_struct` for a member.
- Constructors, destructors, instances and generated definitions are left out.
- The editor filters the list with the letters that have been typed, so the server always gives all of it.
- Nothing is offered in a comment or string, or directly after a single `:`, which is usually the first half of a `::`.
- A variable of a block that has already ended is also offered, because the program structure does not know where a block ends.

### Signature help

`textDocument/signatureHelp` is asked after a `(` and a `,`. The server reads back to the `(` that is not closed, and finds the function in front of it. It gives the signature of each definition with that name, or the constructors for a struct, and which parameter the cursor is at: the number of commas outside brackets since the `(`.

### Not supported yet

- Finding all references, and renaming. Both need all places where a definition is used, which are not in the program structure.
- Going to the one overload that a call uses.
- Completion of keywords, and of paths in an `import`.
- Documentation comments, because the language does not have them.

## Classes

All are in `integrations/lsp`:

| File | Responsibility |
|---|---|
| `main.cpp` | Finds the lib folder next to the program, and starts `language_server` with stdin and stdout |
| `standard_input` | Makes sure that stdin does not change the bytes. It has a `.cpp` file for each operating system in `platform`, as for `standard_output`, and is only a part of `shade-lsp`. |
| `language_server` | The [main loop](#main-loop). Decides which class handles a message, and contains no other logic. |
| `message_connection` | Reads and writes messages: the header `Content-Length` and the JSON. Works with any stream, so that a test needs no process. |
| `message_queue` | The messages between the two threads |
| `protocol_conversion` | Converts between the structs of the server and JSON |
| `document_uri` | Converts between a URI and a path |
| `open_documents` | The files that are open: their URI, version and text |
| `program_list` | Which [programs](#programs) there are, which files belong to them, and which must be analyzed |
| `program_analysis` | One [analysis](#analyses): the `compiler` with its results |
| `source_text` | The text of one file: converting columns, and which tokens are before a position |
| `name_reader` | Reads the [parts of the name](#the-name-at-the-cursor) back from those tokens |
| `editor_types`, `editor_cursor` | The structs that the classes give to each other, such as a place as the editor describes it. They contain no JSON. |
| `definition_finder` | The definition around a position, and what a name refers to |
| `declaration_text` | The text of a declaration |
| `features/diagnostic_reporter` | [Errors](#errors-in-the-editor), and which files had errors before |
| `features/document_outline`, `features/definition_lookup`, `features/hover_text`, `features/completion_list`, `features/signature_help` | One class for each request |

The 200 milliseconds are the constant `analysis_delay` in `language_server.hpp`.

## Tests

| Folder | Tests |
|---|---|
| `tests/compiler` | `stops_after_analysis` gives no program, but does give the errors, the program structure and the source table, also after an error. A second program replaces them. |
| `tests/source` | A text in `open_files` is used instead of the file, for the main file and for an import, also through a symbolic link. `get_path` and `find_position` for each file, also before and after an import, and for an import that adds nothing. |
| `tests/parser` | `name_position` and `range` of every kind of definition, also after an error, in a module with several parts, in an imported file, and with attributes in front |
| `tests/lsp` | Each class. Converting columns with characters of 1 to 4 bytes, and URIs with spaces and drive letters. Every kind of name in `definition_finder`: equal names in two blocks, lambdas, a file that is imported inside a module or function, members through calls and indexes, and generic structs. |
| `tests/lsp` | Complete: messages go into `language_server`, and its answers are compared. Errors that appear and disappear, also in an imported file. A program with a missing `}` or import that still answers with its last correct analysis. One test starts `shade-lsp` itself, to show that it uses stdin and stdout. |

A lookup in the tests has a source with a mark for the cursor, so that no test has to count columns.

## Order of building

1. The [changes to the frontend](#changes-to-the-frontend). All existing tests must still pass.
2. `message_connection`, `language_server`, the programs and the errors in the editor
3. `definition_finder`, with the outline, go to definition and hover
4. Completion and signature help
5. The [extension](vscode.md) in `integrations/vscode`
