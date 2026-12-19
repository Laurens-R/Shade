# Progress

## Language specification

**Status on 2026-12-19:** all chapters in `/docs/language` written; the user is reviewing them. All status markers were removed at the user's request. The generics chapter was worked out with the user (Q67 to Q86), and the rules for moving were completed (Q87 to Q89). No questions about these chapters were open at that point.

No compiler work should start until the user marks the specification as complete.

Next steps:

1. The user reviews the chapters and marks the specification as complete.
2. The differences in [implementation-gaps.md](implementation-gaps.md) can then be planned.

## Lexer

**Status on 2026-12-19:** rewritten at the user's request to follow `/docs/language/lexical-structure.md`, with tests in `tests/parser/lexer_tests.cpp`. The parser now puts the separate tokens of a path such as `m::a` back together. Q92 to Q95 were answered and built on the same day: tokens have a kind, and the parser uses `has_spelling` to look for keywords and symbols.

## Parser

**Status on 2026-12-19:** `range_parser` and pass 1 (the code map) checked against the specification and fixed at the user's request. `/docs/compiler/parser.md` was extended with the new rules; the user still has to review that. Q96 (`import`) and Q97 (array parts and function types) are deferred by the user. Pass 2 does not use the new constructs yet, see [implementation-gaps.md](implementation-gaps.md).

**Pass 2, 2026-12-19:** the parts that already existed were checked against the specification at the user's request, and fixed: registering definitions, name lookup, functions and methods, type expressions, conditionals, `for` and `while`, and expressions with their operators, calls, assignments and declarations. Constructs without a parser were out of scope; they give an error instead of being ignored. `/docs/compiler/parser.md` was changed in the same places; the user still has to review that. Declarations without an initial value and `null` were added on the same day, after Q98 to Q100 were answered.

**Tests, 2026-12-19:** at the user's request, every test that runs pass 2 or the expression parser compares the resulting AST, also for invalid code (`describe_node` and `describe_function` in `tests/parser/parsed_source.hpp`). Do the same in new tests: only checking for errors is not enough. This showed that an invalid type, such as `owned i32` or `i32[0]`, gave an error but also an ordinary AST; fixed with `type_expression::is_valid`.

**Folders, 2026-12-19:** at the user's request, the passes were separated into `compiler/parser/scanning` (pass 1, `range_scanner`) and `compiler/parser/parsing` (pass 2, `definition_parser`). `parser` only runs them. Behavior did not change. The source files section of `/docs/compiler/parser.md` was updated; the user still has to review that.

## Compiler documentation

**Status on 2026-12-19:** `/docs/compiler/parser.md` rewritten, based on the code and the language specification. The user decided that definitions are registered in pass 2 (Q90), and that `? :` has its own node type (Q91). No questions about the parser design are open. New differences in the code are listed under "Parser design" in [implementation-gaps.md](implementation-gaps.md).

## Working notes

- Put every suspected bug in a unit test first, then fix the code and run the tests again. Do not use separate throwaway programs to investigate. (Instruction from the user, 2026-12-19.)
- Only `/docs/language` counts for the specification. What the compiler or the tests do now is not a source and not an argument for an answer. (Instruction from the user, 2026-12-19.)
- No status markers such as `[Defined]` in the specification. Whatever it states is defined. (Instruction from the user, 2026-12-19.)
- For documentation tasks, only write Markdown files. Do not build or run code. (Instruction from the user for the specification task, 2026-12-19.)
