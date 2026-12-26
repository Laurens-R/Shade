# The range parser

`range_parser` is a small engine that knows nothing about Shade. A rule is a series of instructions, which are added by chaining method calls. `try_capture` executes them one by one, starting at a given token.

The rule for a `while` loop:

```cpp
while_loop.match_and_capture_token(spelling::loops::keyword_while, range_keys::while_loop_keyword)
          .capture_range(spelling::loops::begin_conditions, spelling::loops::end_conditions, range_keys::while_loop_condition)
          .capture_range(spelling::loops::begin_body, spelling::loops::end_body, range_keys::while_loop_body)
          .set_type(range_keys::while_type_key);
```

## Instructions

| Method | Effect | If the token is not there |
|---|---|---|
| `match_and_capture_token` | Captures one specific token | No match |
| `match_and_capture_any_token` | Captures one token that is in a list | No match |
| `optional_match_and_capture_token` | Captures one specific token | Continues with the next instruction |
| `optional_capture_repeated_token` | Captures one specific token as often as it is repeated, as one range, such as `ptr ptr` | Continues with the next instruction |
| `optional_match_and_capture_any_token` | Captures one token that is in a list | Continues with the next instruction |
| `capture_tokens_by_count` | Captures a fixed number of tokens, whatever they are | No match if there are too few tokens |
| `capture_joined_tokens` | Captures one token, and every next token that is joined to it by the given separator, such as the path `a::b`. A separator before the first token is captured as well. | No match |
| `skip_tokens_by` | Skips a fixed number of tokens | No match if there are too few tokens |
| `capture_range` | Captures from an opening up to and including its closing token; nested pairs are counted | No match, also if the range is never closed |
| `optional_capture_range` | The same | Continues with the next instruction |
| `optional_capture_range_outside_range` | `optional_capture_range`, but skips other ranges while looking for the closing token, such as the size of an array inside generic arguments | Continues with the next instruction |
| `take_token_until` | Captures up to and including the given token, but does not consume that token | No match |
| `skip_token_until` | Skips up to the given token, without consuming it | No match |
| `take_token_until_outside_range` | `take_token_until`, but skips nested ranges, such as the body of a lambda | No match |
| `optional_take_until_if_previous_key` | `take_token_until` for any token in a list, but only if the last captured range has the given key | Continues if the key is different, otherwise no match |
| `if_next_token_present` | Continues only if the next token is the given one, without consuming it | Stops; what has been captured so far is a match |
| `set_type` | Sets the `type_key` of the result; is not executed as an instruction | |

## Results

`try_capture` always returns a `parsed_ranges`. It does not log errors.

- **Match:** `matched` is `true`, and the parts are available through `get_captured_range(key)`.
- **No match:** `matched` is `false`, all captured ranges are removed, and `failure_message` contains the reason. This is not an error in the source: the parser simply tries the next rule.
- **The tokens run out:** the remaining instructions are skipped. The result is still a match, with a `failure_message`. A rule with optional parts at the end depends on this: `i32` on its own is a complete type expression.

Because of the last case, `matched` does not guarantee that every required part is present. Always check a part with `contains_key` or `get_captured_range` before using it, and log an error if it is missing.

## Rules for Shade

`parse_methods` contains all rules. There is one instance, available through `parse_methods::get_instance()`. Do not create another one.

Rules always use the constants in `compiler/frontend/lang/spelling.hpp`, never string literals. Changing a keyword then only requires changing one constant.

The keys are the constants in `range_keys`. A result only refers to the text of a key and does not copy it, so a key must never be a text that is made while the program runs.

In the patterns below, `(…)`, `{…}` and `<…>` are ranges including their brackets, `[ ]` is optional, and `{ }` without `…` is zero or more times.

| Rule | Pattern | Type key |
|---|---|---|
| `modules` | [ `private` ] `module` name `{…}` | `module_type_key` |
| `structs` | [ `private` ] `struct` name [ `<…>` ] `{…}` | `struct_type_key` |
| `enums` | [ `private` ] `enum` [ primitive type ] name [ `<…>` ] `{…}`, see [Enums](enums.md#code-map) | `enum_type_key` |
| `constructors` | [ `private` ] `constructor` `(…)` `{…}` | `constructor_type_key` |
| `destructors` | `destructor` `(…)` `{…}` | `destructor_type_key` |
| `functions` | [ `private` ] `func` name [ `<…>` ] `(…)` [ `->` type ] `{…}` | `function_type_key` |
| `external_functions` | [ `private` ] [ `ref` ] `func` name `(…)` [ `->` type ] `;` | `external_function_type_key` |
| `if_conditional` | `if` `(…)` `{…}` | `if_type_key` |
| `if_else_conditional` | `else` `if` `(…)` `{…}` | `if_else_type_key` |
| `else_conditional` | `else` `{…}` | `else_type_key` |
| `for_loop` | `for` `(…)` `{…}` | `for_type_key` |
| `foreach_loop` | `foreach` `(…)` `{…}` | `foreach_type_key` |
| `while_loop` | `while` `(…)` `{…}` | `while_type_key` |
| `raw_scope` | `{…}` | `raw_type_key` |
| `statements` | [ `private` ] everything up to and including the first `;` outside `{…}` | `statement_type_key` |
| `attributes` | `@` name [ `(…)` ] | `attribute_type_key` |
| `type_expressions` | [ `owned` ] [ `const` ] [ `ref` ] { `ptr` } path [ `<…>` ] | none |
| `function_types` | [ `owned` ] [ `const` ] [ `ref` ] { `ptr` } `func` `(…)` [ `->` ] | none |
| `array_parts` | [ `[]` ] [ `[…]` ] | none |
| `paths` | [ `::` ] name { `::` name } | none |
| `function_arguments` | `(…)` | none |
| `sub_expressions` | `(…)` | none |

The rules without a type key are not used for the code map, but by the parsers of pass 2.

The range `function_return_type` also contains the `{` of the body, or the `;` of an external function, because it is captured with `take_token_until`. The type expression parser ignores it, because it stops at the end of the type.

The `(…)` of a function can contain a `...`. `parse_signature` checks its place, and not the code map.

The complete syntax is defined in [Grammar](../../language/grammar.md).
