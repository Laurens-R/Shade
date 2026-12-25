# Building the faster parser: brief for each step

**Status: approved, built and reviewed on 2026-12-25 on the Mac. Not committed, never run on Windows.** The results are in [performance.md](performance.md#result-of-the-faster-parser).

The profile and the measurements are in [performance.md](performance.md#the-second-pass-of-the-parser). The general rules for a step are those of [part 6](part-6-build.md#rules).

## Design

- [Texts in the compiler](../docs/compiler/texts.md)
- [Recognising a token](../docs/compiler/parser/code-map.md#recognising-a-token)
- [From a flat list to a tree](../docs/compiler/parser/expressions.md#3-from-a-flat-list-to-a-tree)
- [Comparing types](../docs/compiler/parser/type-expressions.md#comparing-types)
- [Dividing a path](../docs/compiler/parser/definitions.md#dividing-a-path), [Finding a name](../docs/compiler/parser/definitions.md#finding-a-name) and [Functions with the same name](../docs/compiler/parser/definitions.md#functions-with-the-same-name)
- [Stored sizes](../docs/compiler/parser/definitions.md#stored-sizes)
- [Large definitions](../docs/compiler/benchmarks.md#large-definitions)

## Steps

| # | Step | Tests that must be there |
|---|---|---|
| 1 | The benchmark for large definitions, so that every next step can be compared | the programs pass the parser without errors |
| 2 | `cstring` with a `std::string` | lengths 0, 15, 16, 22, 23 and 100 for copying, moving, adding and comparing. A text with a 0 in it. Assigning a text to itself, and a view of itself. |
| 3 | `build_expression_tree`, and no copy of an operand with the right type | the existing tests |
| 4 | `has_same_name` | both ways of comparing for every pair of a list with every kind of type |
| 5 | `path_utils::split`, and searching tables with a view | `::d`, `a::`, `::`, an empty path, `box<a::b>::get`, a function type with `->` in a generic argument |
| 6 | `spelling_key` and `is_identifier` | texts of 7, 8 and 9 characters, two texts of 9 with the same start, a literal with the text of a symbol, an empty string |
| 7 | `name_table` for modules, types and functions | lists around `names_without_table`, a name that is hidden and declared again, a copy of the owner, an emptied list. Existing tests for conflicts, private names and names in outer modules also with lists that are long enough for a table. |
| 8 | `get_parameter_key` | the existing tests for overloads, also with generic functions and with methods of two structs with the same path |
| 9 | Stored sizes, `declare_field`, known contents | a struct with 2 fields of the one before it, 40 levels deep, with the innermost struct declared first and last. Structs that contain each other in a circle, also through an instance. |
| 10 | Review of everything, all benchmarks again, results in performance.md | full suite in debug and in release. x64 compiled. Once with the address sanitizer, because short texts now move with their `cstring`. The user allowed that only this one time, see [No sanitizers](next-steps.md#no-sanitizers). |

Step 9 can be tested without measuring time: without the design, 40 levels would never end.

## Tests that change

Only two existing tests do not fit the design. The user approves this together with the design:

| Test | Why | Change |
|---|---|---|
| `cstring.copy_reserves_only_the_length_of_the_text` | It expects that a copy of `abc` has room for exactly 4 characters. A short text is now in the `cstring` itself, which has room for more. | It uses a text of 60 characters in a `cstring` with room for 1,000, and tests that the copy has much less room than the original. |
| the one in `parser_scan_tests.cpp` that replaces a symbol by a string literal | It changes the text and kind of a token that exists. | It creates a new token. What it tests stays the same. |

## Mistakes that the experiment made

- A field also gets its `index` in the list, together with its offset. Without it, `declare_field` gives wrong programs that crash.
- `has_spelling` was ambiguous for a `const char *`.
- A type can have no `type` without being `void`: a function type.
- Visiting each struct once is not enough for long chains. Only the known contents make that fast.

## Not in this design

- `release_rules` of the emitter also visits the fields of every struct inside a struct, see [performance.md](performance.md#growth-in-other-programs).
- The body of a generic function is still parsed for each instance.
