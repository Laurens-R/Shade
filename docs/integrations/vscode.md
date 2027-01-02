# Extension for Visual Studio Code

The extension makes Visual Studio Code recognise `.shade` files. It colours the code, starts the [language server](lsp.md) for everything that needs knowledge of the program, such as errors and completion, can [run a program](#running-a-program) and its [unit tests](#running-unit-tests), and can [show its AST and bytecode](#showing-the-ast-and-bytecode).

## Principles

- The extension contains no knowledge of a program. Everything beyond colours and brackets comes from `shade-lsp`, so that another editor can have the same features.
- It uses the [language client](https://www.npmjs.com/package/vscode-languageclient) of Microsoft for the protocol. The extension itself never handles a message about code.
- It compiles and runs a program only with the `shade` command, exactly as a user would in a terminal.

## Files

All are in `integrations/vscode`:

| File | Contents |
|---|---|
| `package.json` | What the extension adds to the editor: the language, the settings and the commands |
| `language-configuration.json` | [Brackets and comments](#brackets-and-comments) |
| `syntaxes/shade.tmLanguage.json` | [Colours](#colours) |
| `source/extension.ts` | Registers the commands, and saves files before one of them starts |
| `source/server_connection.ts` | [Starts and stops the server](#starting-and-stopping-the-server) through the language client |
| `source/toolset_finder.ts` | [Finds the toolset](#finding-the-toolset) |
| `source/shade_command.ts` | Decides how `shade` is started, to [run](#running-a-program), to [run the unit tests](#running-unit-tests) or to [make a dump](#showing-the-ast-and-bytecode): its arguments and its folder. It also makes the dump. |
| `source/dump_viewer.ts` | Shows a dump in the editor |

The code is TypeScript. `esbuild` joins it with the language client into one file, so the package needs no `node_modules`. The [code rules](../project/code-rules.md) also hold here, as far as they are not about C++.

## The language

- The identifier of the language is `shade`, for files that end with `.shade`.
- Visual Studio Code starts the extension when the first file of that language is opened, or when the tests of a [folder](#running-the-unit-tests-of-a-folder) are run. Before that, no server runs.

### Colours

The editor colours code with a TextMate grammar: a list of regular expressions. It works immediately, also before the server has started and if there is no server.

| Source | Scope |
|---|---|
| comments, also [nested](../language/lexical-structure.md#comments) | `comment.line`, `comment.block` |
| strings and characters, over several lines, with their [escape sequences](../language/lexical-structure.md#escape-sequences) | `string.quoted`, `constant.character.escape` |
| `$project` and `$lib` at the start of an import | `variable.language` |
| numbers in every notation, `true` and `false` in any casing, `null` | `constant.numeric`, `constant.language` |
| control flow, such as `if` and `return` | `keyword.control` |
| declarations and modifiers, such as `struct`, `private` and `ref` | `storage.type`, `storage.modifier` |
| `new` and `sizeof` | `keyword.operator.word` |
| built-in functions: `lengthof`, `byte_length`, `substring` and those of [SIMD](../language/types/simd.md) | `support.function` |
| primitive types, `simd128` and `simd256` | `support.type` |
| `this` | `variable.language` |
| attributes, such as `@external_c` | `entity.name.function.decorator` |
| the name after `func`, `struct`, `enum` and `module` | `entity.name` |
| a name before a `(` | `entity.name.function` |
| operators | `keyword.operator` |

A regular expression cannot know whether a name such as `point` is a type or a variable, so such a name has no colour of its own.

The keywords are therefore in two places: in the grammar, and in the compiler. A test compares the two, so that a new keyword cannot be forgotten. For this, `symbol_utils` gives its list of reserved words with `get_reserved_words`. That is the only change to the compiler.

### Brackets and comments

- `()`, `[]` and `{}` are pairs: the editor adds the closing one, and shows which ones belong together. `"` and `'` are also closed, except in a string or comment.
- `<` and `>` are not a pair, because they are comparisons as well.
- The command for comments uses `//` for lines, and `/*` with `*/` for a selection.
- A new line after a `{` is indented.

## The toolset

### Finding the toolset

The Shade toolset is one folder with `shade`, `shade-lsp` and the folder `lib`. The extension does not contain a copy of it. The editor and the compiler of the user then always know the same language.

The extension looks for the folder with `shade-lsp` in this order:

1. the setting `shade.toolsetFolder`. If `shade-lsp` is not there, the search ends with an error.
2. the folders of the environment variable `PATH`

`shade` is always used from that same folder, so the server and the command never come from two versions.

If it is not found, the editor shows an error with a button that opens the setting. Colours and brackets still work.

### Starting and stopping the server

- There is one server for each window, and it uses stdin and stdout.
- If the server stops unexpectedly, the language client starts it again. It gives up after five times within three minutes, and shows an error.
- The server is stopped when the window is closed, with `shutdown` and `exit`.
- The command *Shade: Restart Language Server* starts it again, for example after a new version of the toolset was built. The same happens if `shade.toolsetFolder` changes.
- What the server writes to its log is in the output channel *Shade*.

### Settings

There is only one: `shade.toolsetFolder`, the folder with `shade-lsp`. If it is empty, `PATH` is used.

- There is no setting for a main file. The open file is what is checked and what is run, see [Programs](lsp.md#programs) for a file that is imported by another one.
- There is no setting for the lib folder, although the server has one. The `shade` command always uses the folder `lib` next to itself, so with another folder, the editor would accept a program that cannot be run.
- `shade.toolsetFolder` can only be set by the user, and not by a workspace. A downloaded project could otherwise start any program on the computer. In a [folder that is not trusted](https://code.visualstudio.com/api/extension-guides/workspace-trust), everything works except running a program or its unit tests, because the server and a dump only read the source.

### Changed files

The extension asks the editor to watch `**/*.shade`, and the language client passes changes on as `workspace/didChangeWatchedFiles`. This only covers the folders that are open in the window. A change in a lib folder outside them is seen at the next analysis.

## Running a program

| Command | Runs | Shortcut |
|---|---|---|
| *Shade: Run (Release)* | `shade <file>` | Ctrl+F5 |
| *Shade: Run (Debug)* | `shade --debug <file>` | F5 |
| *Shade: Run Unit Tests* | `shade --test <file>`, see [Running unit tests](#running-unit-tests) | |
| *Shade: Run Unit Tests (Debug)* | `shade --test --debug <file>` | |

- All four are in the menu of the run button at the top right of a `.shade` file, and in the list of commands. *Shade: Run (Release)* is the first one, so it is what the button does, until the user chooses another one from its menu: the editor then remembers that one for the button.
- They are also in the [menu of the right mouse button](#the-menu-of-the-right-mouse-button). *Run (Release)* and *Run (Debug)* are in that of a `.shade` file in the file tree too.
- The shortcuts are those that the editor already has for running without and with debugging. They only have this meaning in a `.shade` file.
- The file is the one in the active editor, or the one in or on which the menu was opened. A file in the file tree does not have to be open. If another open file imports it, the editor checks it as a part of that program. It can then have errors when it is run by itself, although the editor shows none.
- All changed `.shade` files are saved first, because `shade` reads them from the disk. If the file that must run has never been saved, the editor asks for its name. If the user cancels that, nothing runs.
- The program runs as a task, in a terminal of the editor. It can therefore read input, and the user can stop it. If it still runs when it is started again, the editor asks what to do.
- The path and the arguments are given to the process directly, and not through a shell, so spaces and quotes in a path need no attention.
- The current folder is the first folder of the window, or that of the file if no folder is open. The path of the file is relative to it if it is inside that folder. A place in an error, such as `src/main.shade:12:5`, is then a link in the terminal.
- Compile errors are not copied from the terminal to the list of problems, because the server already shows them there.

### Running unit tests

*Run Unit Tests* and *Run Unit Tests (Debug)* run the [tests](../runtime/testing.md) in the file. Everything else is the same as for running a program: saving first, the task in a terminal, and the current folder.

- The results are in the terminal, as `shade` writes them. The place of a failure, such as `src/geometry.shade:10`, is a link there.
- *Run Unit Tests* makes a release build, as *Run (Release)* does. *Run Unit Tests (Debug)* makes a debug build, which also finds [blocks that are not released](../runtime/testing.md#running-the-tests-of-a-file).
- Only the tests in that file run, and not those in the files that it imports.
- The commands are there for every `.shade` file, also for one without tests, because the extension has no knowledge of the program. `shade` then writes that there are no tests.
- A run of the program and a run of its tests are different tasks, and so are the two builds, so they can run at the same time.

### Running the unit tests of a folder

A right click on a folder in the file tree of the editor (*Explorer*) has the same two commands, *Run Unit Tests* and *Run Unit Tests (Debug)*. They start `shade --test <folder>` and `shade --test --debug <folder>`, which run the tests in [every `.shade` file](../runtime/testing.md#which-files) in that folder, and in the folders in it.

- The commands are there for every folder, also for one without tests or `.shade` files, because the extension does not look in it. `shade` then writes that there are no tests.
- A right click on the empty part of the file tree is one on the folder that is open in the window, and runs all its tests. The argument is then `.`. With several open folders, it is the last one, as for the other commands in that menu.
- If several folders are selected, only the one that was clicked on is used.
- Everything else is the same as for the tests of a file: saving all changed `.shade` files first, the task in a terminal, the current folder, and the places of failures as links.
- The list of commands does not have them for a folder: *Run Unit Tests* is always about the active editor there.

## The menu of the right mouse button

The menu that opens with a right click in a `.shade` file, which also has *Go to Definition*, gets two groups:

| Group | Commands |
|---|---|
| running | *Run (Release)*, *Run (Debug)*, *Run Unit Tests*, *Run Unit Tests (Debug)* |
| [dumps](#showing-the-ast-and-bytecode) | *Dump AST*, *Dump Bytecode (Debug)*, *Dump Bytecode (Release)* |

The menu of a folder in the file tree gets the group for running, with only *Run Unit Tests* and *Run Unit Tests (Debug)*, see [Running the unit tests of a folder](#running-the-unit-tests-of-a-folder). That of a `.shade` file in the tree gets this group with only *Run (Release)* and *Run (Debug)*. If several files are selected, only the one that was clicked on runs. The menu of any other file does not change.

The commands for running are grey in a folder that is [not trusted](#settings).

## Showing the AST and bytecode

Three commands show what the compiler makes of a file. They are in the [menu of the right mouse button](#the-menu-of-the-right-mouse-button):

| Command | Starts |
|---|---|
| *Dump AST* | `shade --dump-ast <path> <file>` |
| *Dump Bytecode (Debug)* | `shade --debug --dump-bytecode <path> <file>` |
| *Dump Bytecode (Release)* | `shade --dump-bytecode <path> <file>` |

They are in the list of commands too, with *Shade:* in front.

- `shade` only compiles then, and does not run the program, see [Options](../runtime/loading-and-running.md#options).
- The file is the one in which the menu was opened. The current folder and saving first are the same as for [running a program](#running-a-program). A dump contains that file with everything that it imports.
- `<path>` is a temporary file, which is removed after reading. Nothing is written in the project.
- The text opens in a tab next to the source. After the editor has been restarted, such a tab only says that the command must be used again. It can only be read, so the editor never asks to save it. The title tells what it is, such as `main.shade: Bytecode (Release)`.
- Each file has one tab for each command. Using the same command again replaces the text in that tab, so two dumps can be compared by opening both.
- If there are compile errors, there is still an AST, but [no bytecode](../runtime/loading-and-running.md#writing-a-dump). If there is no dump, the editor shows an error, and the texts of `shade` are in the output channel *Shade*.
- There is one command for the AST, because it is never optimized. It is the same in a debug and a release build.

## Building and installing

```bash
npm ci
```

```bash
npm run package
```

- This makes `shade-<version>.vsix` in `integrations/vscode`, which can be installed with *Install from VSIX* in the editor. It contains no machine code, so there is one file for all platforms.
- CMake does not build the extension, so nobody needs Node.js for the compiler.
- `package-lock.json` is in git, so that every build uses the same versions.
- The version is that of the toolset, see [Bytecode files](../compiler/code-generation/bytecode-file.md).

### Developing

Open the folder `integrations/vscode` in the editor, after `npm ci`, and press F5. This builds the extension, and opens a second window that uses it. Breakpoints in the TypeScript code work.

- That window finds the toolset in `cmake-build-debug`, because `.vscode/launch.json` puts that folder first in `PATH`. The setting `shade.toolsetFolder` still comes first.
- After a change in the extension, start it again. After a new build of `shade-lsp`, *Shade: Restart Language Server* is enough.

## Tests

| Where | Tests |
|---|---|
| `tests/vscode` | In C++, with the other unit tests: the grammar has exactly the keywords and primitive types of the compiler, and the package has the version of the toolset |
| `integrations/vscode/tests` | The colours of pieces of source, with [`vscode-tmgrammar-test`](https://www.npmjs.com/package/vscode-tmgrammar-test): every row of the [table](#colours), nested comments, and a string over several lines |
| `integrations/vscode/tests` | `toolset_finder` and `shade_command`, with the test runner of Node.js. They do not use the editor, so no copy of Visual Studio Code is needed. |
| `integrations/vscode/tests/editor` | The complete extension with the real toolset, in an editor with an empty profile: go to definition, errors, running, unit tests that pass and that fail in both builds, those of a folder and of the complete open folder, dumps and restarting the server |

`npm test` runs all tests of the extension except the last ones. Those open a window of the editor for a few seconds, and need to know where the programs are. [VSCodium](https://vscodium.com) can be used too:

```bash
SHADE_TEST_EDITOR=/Applications/VSCodium.app/Contents/MacOS/VSCodium SHADE_TEST_TOOLSET=../../cmake-build-debug npm run test:editor
```

The connection itself is already tested in [`tests/lsp`](lsp.md#tests).

## Not supported yet

- Arguments for the program: `shade` cannot pass them on
- Publishing in the Marketplace. The extension has no use for others before they can download the toolset.
- Debugging, because the runtime has no support for it
- The list of tests in the side bar of the editor (*Test Explorer*), and a button next to each test
- Colours that depend on the meaning of a name (*semantic tokens*). The server would need all places where a definition is used, see [Not supported yet](lsp.md#not-supported-yet) there.
- Formatting code

## Order of building

1. The language, colours and brackets, with their tests
2. `toolset_finder` and the client
3. `shade_command`, and the two commands to run a program
4. `dump_viewer`, and its three commands
5. The package
6. *Run* in the menu of the right mouse button
7. *Run Unit Tests* and *Run Unit Tests (Debug)*, after [`shade --test`](../runtime/testing.md#order-of-building) for a file
8. The same two commands for a folder in the file tree
9. *Run (Release)* and *Run (Debug)* in both menus: in a file, and for a `.shade` file in the file tree
