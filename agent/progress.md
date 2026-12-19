# Progress

## Language specification

**Status on 2026-12-19:** all chapters in `/docs/language` written; the user is reviewing them. All status markers were removed at the user's request. The generics chapter was worked out with the user (Q67 to Q86), and the rules for moving were completed (Q87 to Q89). No questions about these chapters were open at that point.

No compiler work should start until the user marks the specification as complete.

Next steps:

1. The user reviews the chapters and marks the specification as complete.
2. The differences in [implementation-gaps.md](implementation-gaps.md) can then be planned.

## Lexer

**Status on 2026-12-19:** rewritten at the user's request to follow `/docs/language/lexical-structure.md`, with tests in `tests/parser/lexer_tests.cpp`. The parser now puts the separate tokens of a path such as `m::a` back together. Q92 to Q95 were answered and built on the same day: tokens have a kind, and the parser uses `has_spelling` to look for keywords and symbols.

## Compiler documentation

**Status on 2026-12-19:** `/docs/compiler/parser.md` rewritten, based on the code and the language specification. The user decided that definitions are registered in pass 2 (Q90), and that `? :` has its own node type (Q91). No questions about the parser design are open. New differences in the code are listed under "Parser design" in [implementation-gaps.md](implementation-gaps.md).

## Working notes

- Only `/docs/language` counts for the specification. What the compiler or the tests do now is not a source and not an argument for an answer. (Instruction from the user, 2026-12-19.)
- No status markers such as `[Defined]` in the specification. Whatever it states is defined. (Instruction from the user, 2026-12-19.)
- For documentation tasks, only write Markdown files. Do not build or run code. (Instruction from the user for the specification task, 2026-12-19.)
