# Compiler overview

The frontend of the compiler sits under /compiler/frontend. It consists out of the following high level subsystems (which are located in their subsequent subfolders):

- analysis: checks whether a complete program is correct and safe, after the parser. See [code analysis](code-analysis.md).
- ast: contains the basic definition for an AST node, and writes the [AST as text](parser/ast.md#ast-as-text).
- emit: emits the bytecode, the first step of the [code generation](code-generation.md).
- lang: contains all central definitions for the operations and spellings of the shade language. All spellings for the language should be defined in constants here. `symbol_utils` classifies a single symbol, such as a literal or an operator. So the change of keywords etc become a single constant change.
- lexer: converts a raw source into language tokens which can be parsed.
- meta: contains all the code that captures Shade program types, type definitions (both native system types and custom user types) code structure, code definitions and program metadata. Program elements which are considered "executable" (for example, but not limited to: function bodies) contain and AST root node. It also contains the [type checker](type-checker.md), the only place with type rules, and the builder for [generated definitions](generated-definitions.md): structs and functions that are not in the source. How a function is stored as a value is described in [function values](function-values.md).
- source: reads the main file and all imported files, and joins their tokens into one list for the parser. See [Loading the sources](source-loading.md).
- parser: contains all the code to convert from lexer tokens to program (meta) structure and AST nodes. See [parser](parser.md), which is an index of the files in `parser/`.

All subsystems use the same [text type](texts.md), `shade::cstring`.
