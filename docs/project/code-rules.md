# Coding rules

These rules win over the style of existing code. Apply them to the lines you change, and do not reformat other code unless asked.

## Language
- The entire project is written in the latest version of C++ (26 at the time of writing). Always prefer modern ways of doing things in C++ above older C++ language versions. Avoid C++ elements that have been deprecated in later versions.

## Naming conventions

- all names (functions, classes, namespaces, variable names, methods, etc) are named in a lower case mannner. seperate words are seperated by underscore. For example: logic_parser, apply_type_check)
- Never abbreviate names: `program_structure`, not `ps`. Established technical terms are allowed, such as `ast` in `ast_node`.
- always use descriptive names that actually tell us what symbols contain, mean or do. for example:
    - a function/method-name: apply_typechecks_after_first_parse_pass
    - a variable-name: all_types_in_struct
- Constants and `constexpr` functions follow the same naming rules as everything else: `maximum_level_count`, not `CONST_MAXIMUM_LEVEL_COUNT`.
- Private fields of classes and structs, including constants, are prefixed with `p_`: `p_ascii_character_count`.
- A file is named after its class: `function_parser.cpp`.

## Formatting

### Indentation and line length
- Indent with 4 spaces, never with tabs. The content of a namespace is indented as well.
- There is no maximum line length. Function signatures, normal calls and ternaries stay on a single line and are not wrapped.
- Only these may span several lines: lists of values or test cases, chains of calls, and long conditions with `&&` or `||`, with one part per line.
- `private:` and `public:` are indented by 4 spaces inside the class, and the members by 8.

### Curly braces
- if-then-else/conditional blocks are always within curly braces. No single line statements like if(condition) continue;
- loop bodies are also always within curly braces.
- The opening brace is on the same line as the statement it belongs to. This applies to namespaces, functions, conditions, loops and lambdas.
- The body starts on a new line and the closing brace is on its own line, also when the body is a single statement.
- `else` is on the same line as the closing brace before it: `} else {`.
- The closing brace of a namespace is followed by a comment with its name: `} // shade`.

### Spaces
- One space between a keyword and its parenthesis: `if (`, `for (`, `while (`. No space between a function name and its parenthesis, and no spaces on the inside of parentheses.
- `&` and `*` are attached to the name, not to the type: `const token_part &part`, `type_definition *type`, `auto &field`.
- Spaces on both sides of the colon in a range-based for loop: `for (const auto &field : fields)`.
- No spaces on the inside of the braces of an initializer: `{from_token_index, end_token_index}`, `{.name = name, .type = type}`.
- One space after a C-style cast to void: `(void) some_call();`.

### Blank lines
- Exactly one blank line between functions.
- No blank line directly after an opening brace or directly before a closing brace.
- Inside a function, use a single blank line to separate logical steps. Statements that form one step stay together.
- Put a blank line before and after a conditional block or loop, unless it is the first or last thing in its enclosing block. A comment that belongs to the block stays directly above it.
- Put a blank line before the last `return` of a function, unless the function body has at most two statements. In that case the `return` follows directly, also after a conditional block.

For example:

```cpp
bool function_parser::parse_generic_parameters(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func) {
    const auto generic_range = ranges.get_captured_range(range_keys::function_generic_arguments);

    if (!generic_range) {
        return true;
    }

    return generic_parameter_parser::parse(tokens, *generic_range, context, func.related_module->full_path, func.related_type, func.generic_parameters);
}
```

## Comments
- Only comment where the code is ambiguous, and explain the WHY. The WHAT can be read from the code itself. Not `//validate the name`, but `//a destructor name is a keyword, so it cannot conflict`.
- Comments inside a function are on their own line, directly above the code they belong to. They start with `//`, without a space after it, and a lower case letter.
- Comments that document a function, class, struct or field are directly above it and start with `///`, followed by a space and normal sentences. Do not use `/** */` blocks or tags such as `@brief` and `@param`.

## Code structure

### Structure
- Follow DRY and SOLID principles. Put repeated tasks in a separate function or method.
- Search for existing code in the same domain first, and extend it. Never build a second version next to it. For example: type information is stored and resolved in a single place in the code base.

### Code files

- classes are always defined in both a .cpp and .hpp file. The only exceptions are templated classes and structs that only hold data, which may only have a .hpp file.
- Put every class or struct with logic into its own source files. Enums, private nested types and small structs that only hold data may stay with the type they belong to.
- The layout of a class is first `private:`, then `public:`. Within each: fields, then methods.
- A .cpp file first includes its own header, and does not repeat the includes of that header. The other includes are always defined in the following logical order:
    - STL includes
    - Vendor includes
    - Other subsystem includes
    - Local includes
- Per logical include grouping, the includes are alphabetically sorted.
- Always avoid indirect inclusion of classes and types. If type is directly needed, always directly include it's corresponding header. Never assume that types are included indirectly through some other header for a specific type. (exceptions are instances where for example the STL recommends against including a specific type header, because it is subject to change)
- Every limit and every size that can be changed, such as the largest depth of something, is a constant in `shared/limits.hpp`. No other file contains the number, except for the tests.
- Any other value that has a meaning, and that is used in more than one place or can be changed later, is also a named constant in exactly one header. It belongs to the subsystem that decides about it, such as the exit codes in `shared/runtime/command_exit_code.hpp`. A value that follows from another constant is calculated from it.
- If a constant must respect something outside the project, such as the platform or a library, a `static_assert` next to it checks that.
- Make everything `const` unless it must change.
- Pass by const reference. Use a raw pointer only if the value can be absent (`nullptr`) or for working with memory directly.
- Use `std::string_view` for fixed texts, such as error messages and keys, not `const char *`.
- Store owned objects in a `unique_ptr`, or in a `shared_ptr` if ownership is shared. A raw pointer never owns anything.

## Performance

- Always try to follow the following utilities to ensure optimal performance (and in this order):
    - Compile time logic (through constant expressions/evals, type traits or templates if there is no other compile time mechanism available) for compile time execution, evaluations, or lookups
   - Cache-friendliness of code and data structures
   - Always check data size vs data structure. Sometimes arrays are faster than trees if it fits the cache better or where there is a tipping point between choosing one datastructure over the other.
- Back up a performance claim with a measurement from the `benchmark` project.

### First working, then fast

"First make it work, then optimize" does not mean that the first version can be naive. If a smart solution or best practice is obvious, use it from the start.
