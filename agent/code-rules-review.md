# Review of the code rules

On 2026-12-20, all code outside `/vendor` was checked against [code-rules.md](../docs/project/code-rules.md), and the clear breaches were fixed. The user decides on what is left; do not start on it without asking.

The code rules are only about the C++ code of this project. The Shade language is out of scope: its keywords, type names, syntax and specification never change because of these rules.

## Decisions of the user

On 2026-12-20, the user decided on the points that were unclear. They are part of [code-rules.md](../docs/project/code-rules.md). The code follows them, except for the points in the next chapter:

- Established technical terms, such as `ast`, are allowed in C++ names. `func` is a keyword of Shade and is not an exception for C++ names.
- Only classes and structs with logic need their own source files. A struct that only holds data needs no `.cpp`.
- Fixed texts are `std::string_view` everywhere. Only `cstring` still accepts a `const char *`, because `cstring name = "text"` does not compile without it.
- Documentation uses `///` everywhere, without tags.
- Lists, chains of calls and long conditions may span several lines.
- A `.cpp` first includes its own header, and does not repeat the includes of that header.
- `private:` and `public:` are indented.

## Larger changes that were not made

- `host_type` with a `void *` becomes one typed scope. [bodies.md](../docs/compiler/parser/bodies.md) describes the current design, so it changes first.
- Divide long functions and files: `expression_parser::parse_nodes`, `range_parser::try_capture`, `type_checker.cpp` and `lexer::read_escape_sequence`.
- `emit` has its whole implementation in the header, and `emit.cpp` is empty.
- One lookup system for absolute paths: both `program_structure` and `module_definition` have one.
- `cstring` also recognises and converts numbers. `symbol_utils` converts integers as well.
- `language_token` and `compiler_exception` have small methods or constructors, but no `.cpp`. `token_part` has one small method and shares a file with `token_utils`. Moving `language_token::has_spelling` to a `.cpp` can make the parser slower, so measure that first.
- C++ variables and parameters are still called `func` in 8 files, mostly in `function_parser.cpp`. The naming rule asks for `function`.
- The older tests write out the lexer and parser themselves instead of using `parsed_source`.

## Possible bugs, found during the review

- `shared/vmconstants.hpp`: `register_a` to `register_h` all have the value 0.
- `shared/instruction.hpp`: the `mode_*` flags share the same bit, because they are separate members of a union.
- `runtime/vm/vmstate.hpp` includes `../vendor/sse2neon/sse2neon.h`, which does not exist. No source file uses this header.
