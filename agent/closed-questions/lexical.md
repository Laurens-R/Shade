# Closed questions: lexical structure

| # | Question | Answer | Date |
|---|---|---|---|
| Q39 | How is `>>` read, as a shift or as the end of nested generics? | The lexer produces separate tokens. The parser combines two adjacent ones into a shift inside an expression and keeps them separate in a type. | 2026-12-19 |
| Q1 | What is the source encoding, and which characters can an identifier contain? | UTF-8. Identifiers use ASCII letters, digits and `_`, and do not start with a digit. | 2026-12-19 |
| Q2 | Can `_` be used in decimal and floating-point literals? | Yes, in every number literal, but only between two digits. | 2026-12-19 |
| Q3 | Are only `true` and `false` boolean literals? | No, any casing is valid: `true`, `True` and `TRUE` mean the same. | 2026-12-19 |
| Q4 | What is the type of a character literal, and how are characters outside ASCII handled? | **Partly replaced by Q422.** Was: It behaves like an integer literal. The value is the Unicode code point, the type adapts to the context, and the default is `i64`. | 2026-12-19 |
| Q5 | Is an unknown escape sequence such as `\q` an error? Are `\x` or `\u` forms needed? | An error. `\x41` (two hex digits, ASCII) and `\u{20AC}` (any Unicode character) are added. | 2026-12-19 |
| Q6 | Are an unclosed string and an unclosed block comment errors? | Yes, both, reported at the place where they start. | 2026-12-19 |
| Q7 | Is a newline inside a string literal dropped from the value? | Yes, as the compiler does now. Use `\n` for a newline in the value. | 2026-12-19 |
| Q8 | Is `<-` the move operator, and how is `x<-1` read? | Yes (see Q12). `x<-1` is read as a move, because the longest token wins. A comparison needs a space: `x < -1`. | 2026-12-19 |
| Q9 | Are spaces required around `:`, and allowed around `::`? | Both are separate tokens, so spaces around them are optional. | 2026-12-19 |
| Q10 (part) | What is `#label` for? | `#` followed by a name is a compiler directive. | 2026-12-19 |
| Q10 (part) | Which compiler directives exist? | None yet. The form is reserved, and using a directive is a compile error. | 2026-12-19 |
| Q64b | Can block comments be nested? | Yes, as in Rust and Swift. | 2026-12-19 |
| Q64c | Are `.5` and `5.` valid numbers? | No, a digit is required on both sides of the decimal point. | 2026-12-19 |
| Q64j | Is `i32[ ]`, with a space, the same as `i32[]`? | No, `[]` is a single symbol without a space. | 2026-12-19 |
| Q92 | How does the parser see that a token comes from a literal? | Each token has a kind: name, number, character, string or symbol. See [parser/code-map.md](../../docs/compiler/parser/code-map.md#token-kinds). | 2026-12-19 |
| Q93 | Can a character literal contain a newline itself, instead of `\n`? | No, that is an error. | 2026-12-19 |
| Q94 | With Windows line endings, is the carriage return in a string that spans lines part of the value? | No, a carriage return directly before a newline belongs to that newline. | 2026-12-19 |
| Q95 | Can a source file start with a UTF-8 byte order mark? | Yes, it is ignored. | 2026-12-19 |
