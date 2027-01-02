# Organisation of the code

This document describes how the code of the [code generation](../code-generation.md) is divided over folders and classes.

## Projects

| Folder | Library | Contents | Uses |
|---|---|---|---|
| `shared/bytecode` | `lib_shade_shared` | the bytecode as a data structure, with everything to make, check and print it | |
| `compiler/frontend/emit` | `lib_shade_compiler` | step 1: from the AST to bytecode | `shared` |
| `compiler/frontend/optimize` | `lib_shade_compiler` | step 2: from bytecode to better bytecode, see [Optimizer](../optimizer.md). | `shared` |
| `compiler/backend` | `lib_shade_backend` | steps 3 and 4: from bytecode to machine code | `shared`, `asmjit` |
| `runtime` | `lib_shade_runtime` | loading and running a program, memory, strings, the host | `shared`, `backend` |
| `lib/std/native` | `shade_std` | the C++ side of the [standard library](../../runtime/standard-library.md) | `shared`, `runtime` |
| `shared/runtime` | `lib_shade_shared_runtime` | what `shade` and `shade-run` share, and the program `shade-run` itself, see [Standalone programs](../../runtime/standalone-programs.md#classes) | `shared`, `runtime`, `lib/std/native` |
| `cli` | `lib_shade_command` | the `shade` command | `shared`, `compiler`, `runtime`, `shared/runtime` |
| `integrations/lsp` | `lib_shade_lsp` | the [language server](../../integrations/lsp.md) for editors | `shared`, `compiler/frontend` |

```text
             shared/bytecode
            /       |       \
     frontend    backend     |
        |           |        |
        |           runtime -+
        |              |
        |        lib/std/native
        |              |
        |        shared/runtime
        |         /         \
        +------ cli      shade-run
```

- `compiler/frontend` and `compiler/backend` do not know each other. The bytecode is all that they share, so each can change and be tested without the other.
- `runtime.load` gives the bytecode to the backend. The frontend has no part in that, so a [bytecode file](bytecode-file.md) is loaded in the same way.
- The names of the libraries `lib_shade_compiler`, for the frontend, `lib_shade_backend` and `lib_shade_command` do not follow the folders.
- `integrations/lsp` is not in the drawing. It uses only `shared` and the frontend, and nothing uses it.
- Only `lib_shade_backend` uses `asmjit`.
- The libraries in the table are object libraries, which only group the sources. Only `shade_std` is a static library, because another host can link it too. `shade_runtime` is a static library that contains everything needed to load and run bytecode: `lib_shade_shared`, `lib_shade_backend` and `lib_shade_runtime`. It brings `asmjit` with it, and contains nothing of the frontend, `cli`, `shared/runtime` or the standard library. Every program links this library and never its parts: `shade`, `shade-run`, the tests, the benchmarks, and any other C++ program that is a [host](../../runtime/host-interface.md).
- All [limits](limits.md) are constants in `shared/limits.hpp`, so that every project uses the same ones.
- All keywords and symbols of the language are constants in `shared/spelling.hpp`, for the same reason. No other file contains them as a literal, also not for a part of the name of a type, such as `owned ref`. The text of an error gets them through `std::format`.

## Division into files

Each subsystem is divided over small files, so that the code of one instruction or one construct can be found by the name of its file. There is no file that contains the logic of all instructions.

- **One domain for each file.** The instructions are divided into the same domains everywhere, which are the sections of [Instructions](bytecode.md#instructions): constants, memory, integers, floating point, comparisons, conversions, checks, calls and the end of a block.
- **One instruction for each file, if it needs its own logic.** An instruction that only maps to one operation stays in the file of its domain. One that takes several steps, or that differs from the others, gets its own class and file. Examples are a signed division, and the conversion of a floating-point number to an integer.
- **A class that chooses does nothing else.** The code that looks at the kind of instruction or AST node only calls the class for it, and contains no logic of its own. It is the only place with a `switch` over all kinds.
- **The same division on both sides.** `integer_instructions`, `integer_lowering` and `integer_instructions_tests` belong together.
- **The tests follow the files.** Each class with logic has its own test file.

## Entry point

`compiler` returns the bytecode, or nothing if there are errors:

```cpp
struct compile_options {
    /// Skips the optimizer, and adds the checks that the runtime only does in a debug build.
    bool is_debug_build = false;
    /// Keeps the tests of the main file, and does not call `main`. See /docs/runtime/testing.md#a-test-build.
    bool is_test_build = false;
    /// The name of the source for errors, see /docs/compiler/source-loading.md#names-of-files.
    cstring source_name = cstring::empty();
    /// Where an import is looked for after the folder of its own file. Empty if there is no such folder.
    std::filesystem::path import_folder;
    /// The folder of `$project` in an import. If it is empty, that is the folder of the main file.
    std::filesystem::path project_folder;
    /// Keeps the AST as text for `get_ast_text`.
    bool keeps_ast_text = false;
    /// Only finds the errors and fills the program structure. There is no bytecode then, also if the program is correct.
    bool stops_after_analysis = false;
    /// The texts that replace those on the disk, by the real path of the file. See /docs/compiler/source-loading.md#texts-of-the-host.
    std::unordered_map<std::filesystem::path::string_type, cstring> open_files;
};

class compiler {
    public:
        std::optional<bytecode_program> compile_from_source(const cstring &source, const compile_options &options = {});
        std::optional<bytecode_program> compile_from_path(const cstring &source_path, const compile_options &options = {});

        /// Of the last program that was compiled.
        [[nodiscard]] const std::vector<diagnostic> &get_errors() const;
        [[nodiscard]] const std::vector<diagnostic> &get_warnings() const;

        /// The AST of the last program as text, also if it has errors. Empty without `keeps_ast_text`, or if a source file is missing.
        [[nodiscard]] const std::optional<std::string> &get_ast_text() const;

        /// Of the last program that was compiled, also if it has errors. The AST in it can no longer be used.
        [[nodiscard]] program_structure &get_program_structure();

        /// Of the last program that was compiled.
        [[nodiscard]] const source_table &get_source_table() const;
};
```

The `compile_context` stays inside `compiler`: only the parts of the compiler share it. `get_errors`, `get_warnings`, `get_program_structure` and `get_source_table` give what is in it, and are the only way to get them. Each program gets a new context, so nothing of the previous one remains. A warning does not change the result.

`tests/compiler/compiler_tests.cpp` tests this, for `compile_from_source` and `compile_from_path`:

- a correct program gives a program, without errors and warnings
- a program with errors gives nothing, and `get_errors` has all of them, with their file, line and column. This also holds for a file that cannot be read.
- a [macro of which a call stays](../optimizer.md#macros) gives a program and one warning, with the file and the line, and column 0. Also in an imported file, and in a file that continues after an import. A debug build gives no warning.
- a second program with the same `compiler` has no errors, warnings or text of the AST of the first one
- the text of the AST only exists if it is asked for, also after an error, but not if a file is missing
- `stops_after_analysis` gives no program and no errors for a correct source, and the same errors as otherwise for a source that the code analysis rejects. The program structure and the source table are those of the last program.

The text of the AST is made between the code analysis and the emitter, because the AST itself does not exist anymore after compiling. It is only made if it is asked for, so it costs nothing otherwise.

The [language server](../../integrations/lsp.md) uses the program structure and the source table after compiling. The tokens, the code map and with them the AST are gone by then, so only the names, types, positions and marks of the definitions [stay valid](../../integrations/lsp.md#what-stays-valid). They exist until the next program is compiled.

The `bytecode_program` does not refer to the tokens, the AST or the definitions. All of these can be released after compiling.

## The bytecode

Everything is in `shared/bytecode`, with one class or struct for each file:

| Part | Responsibility |
|---|---|
| `bytecode_type`, `bytecode_number` | The [types](bytecode.md#types) of a register with their size, and the types of all numbers |
| `opcode` | Only the `enum` with all instructions, in the order of the domains |
| `opcode_properties` | What must be known about each instruction |
| `opcode_table` | Joins the tables of the domains to one `constexpr` table. It does not compile if an instruction is not in exactly one of them. |
| `instruction` | One instruction |
| `bytecode_block`, `bytecode_function`, `bytecode_program` | The [parts of a program](bytecode.md#parts-of-a-program). Only data. |
| `instruction_writer` | Adds instructions and registers to a function. Only used by the domains and by `function_builder`. |
| `function_builder` | The only way to add blocks and instructions. Gives out the numbers of blocks, slots and registers, and has one member for each domain, see [Domains](#domains). It can also add instructions at an earlier `code_place`, for a flag that gets its first value at the start of a statement. |
| `list_storage` | Keeps the [memory of lists](#memory-of-the-lists) for the next function |
| `bytecode_verifier` | Checks a function, see [Verification](bytecode.md#verification). It uses a class for each kind of rule: `block_verifier` for the structure of the blocks, `instruction_verifier` for a single instruction, which asks its domain to check the types, and `register_verifier` for the use of registers. |
| `verification_error` | A mistake that the verifier found, with the block and the instruction |
| `block_targets` | Gives the blocks that an instruction can continue with |
| `reachable_blocks` | Tells to which blocks there is a path from the start of the function. Used by the backend. |
| `block_dominance` | Tells which blocks always run before another one, and which ones continue with it. Used by `register_verifier` and the optimizer. |
| `bytecode_printer` | Writes a function or a [complete program](bytecode.md#a-complete-program) as [text](bytecode.md#notation) |
| `runtime_error_kind` | The errors that the instruction `check` can cause |
| `runtime_function` | The list of the functions of the runtime that `call_runtime` can call, with their signatures. |

The folder `shared/bytecode/file` stores a program in a file and reads it back, see [Classes](bytecode-file.md#classes).

### Domains

The folder `shared/bytecode/instructions` has a class for each domain, with its own `.cpp` and `.hpp` file:

| Class | Instructions |
|---|---|
| `constant_instructions` | constants and addresses |
| `memory_instructions` | `load`, `store`, `copy_memory`, `clear_memory` |
| `integer_instructions` | calculations with integers |
| `float_instructions` | calculations with floating-point numbers |
| `comparison_instructions` | comparisons, `logical_not` and `select` |
| `conversion_instructions` | conversions |
| `simd_instructions` | everything for [SIMD](simd.md#instructions) |
| `check_instructions` | checks |
| `call_instructions` | calls |
| `block_end_instructions` | `jump`, `branch`, `return`, `exit` |

Each class contains everything that the bytecode knows about its instructions: the table with their properties, a method to add each one, and the check of their types. The builder only gives access to them:

```cpp
const auto sum = builder.integers.add(left, right);
const auto is_less = builder.comparisons.less_signed(sum, limit);
builder.block_ends.branch(is_less, body, end);
```

### Properties of an instruction

The table of a domain contains the name, the number of operands, whether it has a result, whether it needs a position, and its [effect](../optimizer.md#changes-to-the-bytecode), such as writing memory or ending a block. The builder, verifier, printer and optimizer all use this table. A new instruction is therefore added to `opcode` and to the class of its domain, together with its translation in the backend.

### Storage

- Every number has a type of its own, such as `register_number`, `block_number` and `function_number`. The C++ compiler then rejects a block where a register is needed.
- An `instruction` has a fixed size of 32 bytes, so that two fit in a cache line. It contains the `opcode`, the type, the number of its first result, its fixed value, the number of what it refers to, and the number of its position.
- The operands are in one list for each function. An instruction has the place of the first one, and their number.
- The types of the registers are also in one list for each function, with the number of the register as the index.
- Each block has its own list of instructions, so that the optimizer can change one block without moving the others.

#### Memory of the lists

How long the lists of a function become is not known before it is complete. A list that grows step by step asks for memory again and again, and moves its contents each time. `list_storage` therefore keeps the memory of lists that are complete, for the next function:

1. `function_builder` takes an empty list with memory from the `list_storage` for each list of the function, and for the instructions of each block.
2. `finish` replaces each list by one of exactly the right size, and gives the old memory back, without its contents.

- `finish` is called when the code of the function is complete. No instruction can be added after it.
- Several functions can be filled at the same time, because each one takes its own lists. Lists are only shared after each other.
- One `list_storage` belongs to one call of `bytecode_emitter::emit`, in the `program_context`. It is released with the emitter, and is never `static`.
- The `list_storage` is optional. Without one, the lists of a function simply grow. That is enough for a test, and for the few functions of which a program has at most one, such as "release an object".

## From the AST to bytecode

Everything is in `compiler/frontend/emit`:

| Part | Responsibility |
|---|---|
| `bytecode_emitter` | The entry point. Decides which functions are emitted, makes the start function, and fills the other parts of the program. |
| `definition_numbers` | The number in the bytecode of each function, module variable, text and external function |
| `preserved_definitions` | Which functions and structs are [preserved](#preserved-definitions) |
| `type_translator` | Tells how a type of Shade is stored: in one register, in two, or in memory. Asks `type_expression` and `type_definition` for sizes and offsets. |
| `function_context` | What all parts share for one function: the `function_builder`, the current block, the place of each variable, and the classes below |
| `statement_emitter` | Chooses the class for a statement |
| `expression_emitter` | Chooses the class for an expression that gives a value |
| `place_emitter` | Chooses the class for a variable, field or element: the address where something is stored |

Those three only choose. The logic is in a folder for each domain, with one class for each construct, as for the checks of the code analysis:

| Folder | Classes |
|---|---|
| `statements` | `if_emitter`, `while_emitter`, `for_emitter`, `foreach_emitter`, `loop_exit_emitter` for `break` and `continue`, `return_emitter`, `exit_emitter` |
| `expressions` | `literal_emitter`, `enum_value_emitter`, `stored_value_emitter`, `arithmetic_emitter`, `bitwise_emitter`, `comparison_emitter`, `reference_comparison_emitter`, `logical_emitter`, `increment_emitter`, `conditional_expression_emitter`, `length_emitter`, `function_value_emitter`, `lambda_emitter` |
| `places` | `variable_emitter`, `field_emitter`, `element_emitter`, `this_emitter` |
| `assignments` | `assignment_emitter`, which chooses, and `declaration_emitter`, `value_assignment_emitter`, `reference_assignment_emitter`, `move_assignment_emitter`, `compound_assignment_emitter` |
| `conversions` | `conversion_emitter`, which chooses, and `number_conversion_emitter`, `boolean_conversion_emitter`, `character_conversion_emitter`, `enum_conversion_emitter`, `text_conversion_emitter`, `reference_conversion_emitter`, `array_conversion_emitter` |
| `calls` | `function_call_emitter`, `function_value_call_emitter`, `method_call_emitter`, `argument_emitter` |
| `creation` | `first_value_emitter`, which chooses, and `field_value_emitter`, `initializer_list_emitter`, `array_list_emitter`, `element_loop`, `new_object_emitter`, `new_array_emitter`, `zero_value_emitter` |
| `lifetimes` | `scope_tracker`, for what must be released at the end of a block, and `release_emitter`, for the code that does it |

The folder `simd` is described in [SIMD](simd.md#classes).

A class is only added when the [part of the language](translation.md#order-of-building) that needs it is built.

A small struct goes between them: `emitted_value`, the result of an expression. It is nothing, one register, two registers, or the address of a value in memory.

### Rules

- The emitter has no type rules of its own. It asks the [type checker](../type-checker.md), as the code analysis does.
- The emitter does not change the AST or the definitions. The numbers are therefore in `definition_numbers`, and not in the definitions.
- It never logs an error about the source. All of these have been reported before. Something that it does not expect is a mistake in the compiler, and gives a `compiler_exception`.
- The order of the module-level statements comes from `get_module_statements`, which the code analysis uses too. It is in `compiler/frontend/meta`, so that the emitter does not depend on the analysis.
- It does not optimize. The code can contain more loads, stores and checks than needed.
- It walks through the AST itself. `preserved_definitions` does this too, before anything is emitted. They do not use the `code_walker` of the [code analysis](../code-analysis.md#overview). That one tells many checks what happens, but an expression here must give a value back to the code around it.

### Preserved definitions

`preserved_definitions` passes [`@preserve`](../../language/attributes.md#what-is-preserved-with-it) on to everything that is used. `bytecode_emitter` makes it once, before the first function is emitted. It gives the values of `is_preserved` for the [functions](bytecode.md#functions) and the [descriptions of structs](objects-and-ownership.md#in-the-bytecode), so the optimizer only has to read them.

It keeps one list of definitions to visit, which starts with each function and struct with `@preserve`. Each definition is added at most once, so functions that call each other and structs that refer to each other need no special care.

| Visited | Adds |
|---|---|
| a struct | the structs in the types of its fields, its constructors, methods and destructor, and each node in the default value of a field, because a constructor runs that code |
| a function | the structs in the types of its parameters and result, each node in the default value of a parameter, and for a method or constructor its own struct |
| each node in the body of a function | the structs in the type of the node, and the function that it calls or uses as a value. For the call of an external function, which is not visited itself, also each node in the default value of an argument that is left out. |

- The type of each node is enough to find every instance: variables, new objects, temporary values, zero values, the variable of a `foreach`, and variables of modules. Constructors that run for a zero value belong to such a struct, so they need no rule of their own.
- A type gives the struct itself, and otherwise that of its elements or of what it refers to. The parameters and result of a function type are not followed.
- The body of a lambda is that of the function that was generated for it, and the `lambda` node leads to it.
- `@preserve` of a template holds for its instances, as for `@macro`. Only instances are visited, because a template has no code. A method of an instance that is never used has no body, and is not emitted.
- An external function is not added, because it has no code in Shade. The value that it gives is a node, so its struct is.
- Nothing is marked in the AST or the definitions.
- It works in the same way in a debug build, so that the bytecode says the same. The optimizer then does not run, so nothing else changes.
- Without `@preserve` in the program, the list is empty and no body is read. Otherwise only the bodies of preserved functions are read.

## The backend

### Targets

A target is what the backend turns the bytecode into. Each one has its own folder in `compiler/backend/targets`. It can be a processor, but also something else, such as another code generator or the bytecode of a virtual machine.

```text
compiler/backend/                     what does not depend on a target
compiler/backend/targets/native/      machine code in memory, made with asmjit
    lowering/                         from bytecode to the operations of the machine layer
    machine/                          the machine layer
        arm64/                        what differs for each processor
        x64/
```

- `native` is the only target now.
- A file belongs in `compiler/backend` itself only if it knows nothing about how a target works, such as the result of a call or the memory of the module variables. Everything else is in the folder of the target.
- The files in `compiler/backend` do not include those of a target, and a target does not include those of another one.
- A new processor for machine code is a folder in `native/machine`, and not a new target.

### Division of the native target

The native target gets the same division as the emitter. `compiler/backend/targets/native/lowering` has a class for each domain, such as `integer_lowering`, and one for each instruction that takes several steps, such as `division_lowering`. The classes are in [Backend](backend.md#classes).

The [machine layer](machine-layer.md#processors) has a class for each group of operations, with one `.cpp` file for each processor.

## Tests

| Folder | Tests |
|---|---|
| `tests/bytecode` | The builder, the verifier with correct and incorrect functions, and the printer |
| `tests/emit` | A source is compiled, and the text of a function in the bytecode is compared. The verifier runs for each of them. |
| `tests/backend` | Bytecode is made with the `function_builder`, without a source. It is run, and the result is compared. |
| `tests/runtime` | A source is compiled and run |

A helper `emitted_source` in `tests/emit` does for the bytecode what `parsed_source` and `analyzed_source` do for the steps before it. The [benchmarks](../benchmarks.md) measure the emitter, the verifier, the backend and loading.
