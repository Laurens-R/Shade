# Pass 1: the code map

`first_mapping_pass` divides the tokens into ranges. It looks only at keywords, symbols and brackets. It does not look up names, check types or change the program structure.

The result is a tree of `parsed_ranges`, the code map. Each item represents one construct:

| Field | Meaning |
|---|---|
| `type_key` | The kind of construct, such as `range_keys::function_type_key` |
| captured ranges | The parts of the construct, each with its own key, such as `function_name` and `function_body` |
| `child_results` | The constructs inside the body |
| `range_from_index`, `range_to_index` | The position in the list of tokens, see [Token positions](#token-positions) |
| `matched`, `failure_message` | Whether the rule matched, and if not, why |

## Constructs per scope

In each scope, the parser tries the rules in a fixed order and uses the first one that matches.

| Scope | Order |
|---|---|
| Global module, module | attribute, module, struct, enum, function, external function, then the rules for a body |
| Struct | attribute, constructor, destructor, function, then the rules for a body |
| Body of a function, conditional or loop | `if` with its `else if` and `else` blocks, `for`, `foreach`, `while`, block, statement |

- The bodies of modules, structs, functions, conditionals and loops are mapped recursively. They become the `child_results` of the construct.
- Attributes are not children of the declaration they belong to, but come before it in the same list.
- A `;` directly after a closing `}` is skipped.
- If no rule matches, pass 1 logs an error and skips the rest of that scope. The scopes around it are still mapped.
- The statement rule comes last, because it accepts everything up to the next `;`. It would otherwise also accept the start of any other construct.
- The body of a lambda is part of the statement that contains it. It gets a code map when that statement is parsed, see [Lambdas](lambdas.md#code-map-of-the-body).
- A field in a struct is captured as a statement. Pass 2 decides what it means.
- `else if` and `else` are only tried directly after an `if`. In the code map they are not children of the `if`, but follow it in the same list. The keys and functions for `else if` are called `if_else`.

## Token kinds

A token has a text, a [position in the source](../source-loading.md#positions), and a kind:

| `token_kind` | Tokens |
|---|---|
| `name` | Identifiers and keywords, including `true`, `false` and `null` |
| `number` | Integer and floating-point literals. The text does not contain the `_` between digits. |
| `character` | Character literals. The text is the code point as a decimal number. |
| `string` | The value of a string literal, without quotes and with all escape sequences replaced |
| `symbol` | Operators and punctuation, including the two `"` around a string |

The text alone is not enough to recognise a token: the string `"}"` has the same text as the symbol `}`, and `'b'` has the same text as the number `98`. Always use `language_token::has_spelling` to look for a keyword or symbol. It never matches a literal.

### Recognising a token

The parser asks the same questions about a token many times. The constructor of `language_token` therefore stores the answers:

| Field | Contents |
|---|---|
| `spelling_key` | The text as one number: its characters one after the other in a `uint64_t`. It is 0 if the text is empty or has more than 8 characters. |
| `is_identifier` | Whether the token can be a name: its kind is `name`, and `symbol_utils::is_valid_identifier` accepts its text |

- `has_spelling` compares the numbers. If the number is 0, it compares the texts. For a constant from `spelling.hpp`, the C++ compiler can calculate the number itself.
- `token_utils::is_identifier` gives the stored answer.
- The text and kind of a token never change after it has been created, because the stored answers would then be wrong. Code that needs another token creates a new one.

## Token positions

All positions are indices in the list of tokens, starting at 0.

| Position | Meaning |
|---|---|
| `from_token_index`, `to_token_index` of a captured range | The first and the last token. Both are included, and so are the brackets. The content of a body is therefore `from_token_index + 1` up to and including `to_token_index - 1`. |
| `range_from_index` of a construct | The first token of the construct |
| `range_to_index` of a construct | The first token that the rule has not consumed |

Constructs that end with a body have consumed the closing `}`, so `range_to_index` is the token after it. The next construct starts there.

A statement is the exception: its rule searches for the `;` but does not consume it. `range_to_index` is the position of the `;`, and the next construct starts one token later.

## Example

```shade
module counter {
    func step(i32 amount) {
        if (amount > 10) {
            reset();
        }
    }
}
```

The lexer produces these tokens:

```text
 0 module   1 counter   2 {
 3 func     4 step      5 (   6 i32   7 amount   8 )   9 {
10 if      11 (        12 amount     13 >       14 10  15 )  16 {
17 reset   18 (        19 )          20 ;
21 }       22 }        23 }
```

Pass 1 converts them into this code map:

```text
module                 from 0, to 24
├─ module_keyword      0..0
├─ module_name         1..1
├─ module_body         2..23
└─ child: function     from 3, to 23
   ├─ function_keyword    3..3
   ├─ function_name       4..4
   ├─ function_arguments  5..8
   ├─ function_body       9..22
   └─ child: if           from 10, to 22
      ├─ if_keyword          10..10
      ├─ if_condition        11..15
      ├─ if_body             16..21
      └─ child: statement    from 17, to 20
         └─ statement_expression  17..20
```
