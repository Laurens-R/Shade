# Parser

The parser converts the tokens of the lexer into two results:

- the **program structure**: all modules, types, functions and variables of the program, with their paths
- an **AST** (abstract syntax tree) for each executable part, such as a function body

The [language specification](../language/readme.md) defines what the parser must accept. This document describes how the parser does it. Where the code currently behaves differently, the difference is listed in [implementation-gaps.md](../../agent/implementation-gaps.md).

## Contents

- [Overview](#overview)
- [Source files](#source-files)
- [Pass 1: the code map](#pass-1-the-code-map)
- [The range parser](#the-range-parser)
- [Pass 2: program structure and AST](#pass-2-program-structure-and-ast)
- [Expressions](#expressions)
- [AST nodes](#ast-nodes)
- [Errors](#errors)
- [Ownership and lifetime](#ownership-and-lifetime)
- [Adding a language construct](#adding-a-language-construct)
- [Tests](#tests)

## Overview

Parsing happens in two passes over the same list of tokens.

```text
tokens ──> pass 1: first_mapping_pass ──> code map
                                             │
tokens ──────────────────────────────────────┤
                                             v
                             pass 2: second_parsing_pass
                                             │
                                             ├──> program structure
                                             └──> AST per function body
```

| Pass | Question it answers | Result |
|---|---|---|
| 1 | Where is everything? | A code map: the token ranges of modules, structs, functions, `if` blocks, loops and statements |
| 2 | What does it mean? | Registered definitions with resolved types, and AST nodes |

The split exists because [declaration order does not matter](../language/modules.md#name-lookup) in Shade. A function can use a type that is defined further down, so all names must be known before the first body is parsed. It also keeps pass 2 simple: it knows the exact range of every construct, and does not have to search for where one ends.

The class `parser` runs both passes. It receives a `compile_context`, which holds the program structure and the diagnostics, and the tokens:

```cpp
auto parser = shade::parser(context, tokens);
parser.first_mapping_pass();
parser.second_parsing_pass();
```

## Source files

Each pass has its own subfolder in `compiler/parser`. The files in `parsing` use the rules and results in `scanning`, never the other way around.

| File in `compiler/parser` | Responsibility |
|---|---|
| `parser` | Runs both passes, and owns the code map |

| File in `compiler/parser/scanning` | Responsibility |
|---|---|
| `range_scanner` | Pass 1: builds the code map |
| `range_parser` | Generic engine that matches a list of tokens against a rule and captures ranges |
| `parse_methods` | All rules for Shade, as instances of `range_parser` |
| `parser_range_keys.hpp` | The names (keys) of constructs and captured ranges |
| `parsedranges` | The result of a rule: `parsed_ranges`, which contains `parsed_range` items |

| File in `compiler/parser/parsing` | Responsibility |
|---|---|
| `definition_parser` | Pass 2: walks through the code map to register definitions, and has the functions parsed |
| `functionparser` | Function name, parameters, return type and body |
| `structparser` | The fields of a struct |
| `typed_declaration_parser` | A type, a name and an optional default value, for a field or a parameter |
| `typeexpressionparser` | Type expressions, such as `const ref i32` |
| `generic_parameter_parser` | The generic parameters of a struct or function, such as `<T, U>` |
| `constant_expression_parser` | Expressions that the compiler can calculate: array sizes and default values |
| `body_parser` | A list of statements; passes each one to the correct parser |
| `conditional_parser` | `if`, `else if` and `else` |
| `loopparser` | `for` and `while` |
| `expressionparser` | Expressions, assignments and variable declarations |
| `symbol_utils` | Classifies a single token: identifier, literal or operator |
| `token_utils` | Finds or divides at a symbol in a range of tokens, without looking between nested brackets |
| `host_type.hpp` | The kind of definition that contains an expression |

| Other files | Responsibility |
|---|---|
| `compiler/lang/spelling.hpp` | All keywords and symbols of the language |
| `compiler/ast/ast_node` | The AST node |
| `compiler/meta` | The program structure and its definitions |

## Pass 1: the code map

`first_mapping_pass` divides the tokens into ranges. It looks only at keywords, symbols and brackets. It does not look up names, check types or change the program structure.

The result is a tree of `parsed_ranges`, the code map. Each item represents one construct:

| Field | Meaning |
|---|---|
| `type_key` | The kind of construct, such as `range_keys::function_type_key` |
| captured ranges | The parts of the construct, each with its own key, such as `function_name` and `function_body` |
| `child_results` | The constructs inside the body |
| `range_from_index`, `range_to_index` | The position in the list of tokens, see [Token positions](#token-positions) |
| `matched`, `failure_message` | Whether the rule matched, and if not, why |

### Constructs per scope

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
- A field in a struct is captured as a statement. Pass 2 decides what it means.
- `else if` and `else` are only tried directly after an `if`. In the code map they are not children of the `if`, but follow it in the same list. The keys and functions for `else if` are called `if_else`.

### Token kinds

A token has a text, a position in the source, and a kind:

| `token_kind` | Tokens |
|---|---|
| `name` | Identifiers and keywords, including `true`, `false` and `null` |
| `number` | Integer and floating-point literals. The text does not contain the `_` between digits. |
| `character` | Character literals. The text is the code point as a decimal number. |
| `string` | The value of a string literal, without quotes and with all escape sequences replaced |
| `symbol` | Operators and punctuation, including the two `"` around a string |

The text alone is not enough to recognise a token: the string `"}"` has the same text as the symbol `}`, and `'b'` has the same text as the number `98`. Always use `language_token::has_spelling` to look for a keyword or symbol. It never matches a literal.

### Token positions

All positions are indices in the list of tokens, starting at 0.

| Position | Meaning |
|---|---|
| `from_token_index`, `to_token_index` of a captured range | The first and the last token. Both are included, and so are the brackets. The content of a body is therefore `from_token_index + 1` up to and including `to_token_index - 1`. |
| `range_from_index` of a construct | The first token of the construct |
| `range_to_index` of a construct | The first token that the rule has not consumed |

Constructs that end with a body have consumed the closing `}`, so `range_to_index` is the token after it. The next construct starts there.

A statement is the exception: its rule searches for the `;` but does not consume it. `range_to_index` is the position of the `;`, and the next construct starts one token later.

### Example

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

## The range parser

`range_parser` is a small engine that knows nothing about Shade. A rule is a series of instructions, which are added by chaining method calls. `try_capture` executes them one by one, starting at a given token.

The rule for a `while` loop:

```cpp
while_loop.match_and_capture_token(spelling::loops::keyword_while, range_keys::while_loop_keyword)
          .capture_range(spelling::loops::begin_conditions, spelling::loops::end_conditions, range_keys::while_loop_condition)
          .capture_range(spelling::loops::begin_body, spelling::loops::end_body, range_keys::while_loop_body)
          .set_type(range_keys::while_type_key);
```

### Instructions

| Method | Effect | If the token is not there |
|---|---|---|
| `match_and_capture_token` | Captures one specific token | No match |
| `match_and_capture_any_token` | Captures one token that is in a list | No match |
| `optional_match_and_capture_token` | Captures one specific token | Continues with the next instruction |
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

### Results

`try_capture` always returns a `parsed_ranges`. It does not log errors.

- **Match:** `matched` is `true`, and the parts are available through `get_captured_range(key)`.
- **No match:** `matched` is `false`, all captured ranges are removed, and `failure_message` contains the reason. This is not an error in the source: the parser simply tries the next rule.
- **The tokens run out:** the remaining instructions are skipped. The result is still a match, with a `failure_message`. A rule with optional parts at the end depends on this: `i32` on its own is a complete type expression.

Because of the last case, `matched` does not guarantee that every required part is present. Always check a part with `contains_key` or `get_captured_range` before using it, and log an error if it is missing.

### Rules for Shade

`parse_methods` contains all rules. There is one instance, available through `parse_methods::get_instance()`. Do not create another one.

Rules always use the constants in `compiler/lang/spelling.hpp`, never string literals. Changing a keyword then only requires changing one constant.

In the patterns below, `(…)`, `{…}` and `<…>` are ranges including their brackets, `[ ]` is optional, and `{ }` without `…` is zero or more times.

| Rule | Pattern | Type key |
|---|---|---|
| `modules` | [ `private` ] `module` name `{…}` | `module_type_key` |
| `structs` | [ `private` ] `struct` name [ `<…>` ] `{…}` | `struct_type_key` |
| `enums` | [ `private` ] `enum` [ integer type ] name `{…}` | `enum_type_key` |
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
| `type_expressions` | [ `owned` ] [ `const` ] [ `ref` ] [ `ptr` ] path [ `<…>` ] | none |
| `function_types` | [ `owned` ] [ `const` ] [ `ref` ] [ `ptr` ] `func` `(…)` [ `->` ] | none |
| `array_parts` | [ `[]` ] [ `[…]` ] | none |
| `paths` | [ `::` ] name { `::` name } | none |
| `function_arguments` | `(…)` | none |
| `sub_expressions` | `(…)` | none |

The rules without a type key are not used for the code map, but by the parsers of pass 2.

The range `function_return_type` also contains the `{` of the body, or the `;` of an external function, because it is captured with `take_token_until`. The type expression parser ignores it, because it stops at the end of the type.

The complete syntax is defined in [Grammar](../language/grammar.md).

## Pass 2: program structure and AST

`second_parsing_pass` walks through the code map and fills the program structure. The order matters, because each step uses the results of the previous one:

1. **Register** all modules, types and functions under their full path, throughout the whole code map.
2. **Parse the types**: first the generic parameters of all structs, and then the fields of structs and their types, and the generic parameters, parameters and return types of functions.
3. **Parse the variable declarations** of modules and the instantiations of generic types, so that code can refer to them.
4. **Parse the executable parts**: function bodies and module-level statements.

The first three steps only change the program structure. Only step 4 creates AST nodes. Every name that is used in an expression can then be resolved and checked, wherever it is defined.

### Registering definitions

| Construct | Registered with | Path |
|---|---|---|
| Module | `add_module_definition` | path of the enclosing module, `::`, name |
| Struct | `add_type_definition` | path of the module, `::`, name |
| Function in a module | `add_function_to_module` | path of the module, `::`, name |
| Method | `add_function_to_type` | path of the struct, `::`, name |

- A module that is opened again is not registered twice: its contents are added to the existing module.
- The path of the global module is empty. Names in the global module have no prefix: `d`, not `::d`.
- The primitive types and `string` are registered in the global module when the program structure is created.
- Each definition keeps a pointer to its part of the code map in `related_token_capture`.
- Module-level statements, including conditionals and loops, are collected in source order in `module_statements` of the module.
- A statement in a struct is a field, which is parsed in step 2. Every other construct that is not a method is an error.

`program_structure` is the only place that stores definitions and looks them up. Methods that start with `get_` expect a full path. Methods that start with `find_` expect a path as it is written in the source, and the path of the module in which it is used. The order of the search is defined in [Name lookup](../language/modules.md#name-lookup).

### Fields

`struct_parser::parse_fields` adds the fields of a struct to its `type_definition`. This is done for all structs after their generic parameters, and before the first signature. Each statement in the struct must be a type, a name and an optional default value. The default value is a [constant expression](#constant-expressions), and its AST node is stored in `variable_expression`. `is_private` tells whether the field is private.

A field that cannot be used is reported and left out. This includes a field that would make the struct contain itself, which is found with `contains_by_value`: the last field of the circle gives the error.

A struct can be used as the type of a field before its own fields are known. `struct_parser::finish_layout` therefore calculates the offsets again when the fields of all structs are known. It also reports fields and structs that are too large. Sizes never overflow: they stop at `largest_size`.

### Functions

`function_parser::parse` fills a registered `function_definition`. Parsing the same function again replaces the earlier result:

1. **Name**: it must be a valid identifier. A method cannot have the name of a field of its struct, and a function cannot have the name of a variable of its module.
2. **Generic parameters**: see [Generic parameters](#generic-parameters). They can be used in the rest of the signature and in the body.
3. **Parameters**: the range between the parentheses is divided at each `,` that separates two parameters. Each part consists of a type, a name and an optional default value. A `<` before the `=` belongs to the type, and after it to the default value, where it is a comparison or a shift.
4. **Return type**: without a `->`, `has_return_type` is `false` and `return_type.is_void()` is `true`.
5. **Body**: `body_parser` converts `child_results` into a list of AST nodes, stored in `ast`.

`parse_signature` does steps 1 to 4, and `parse_body` does step 5. Pass 2 first parses the signatures of all functions and then the bodies, so a body can call any function. `parse` does both for a single function.

`parse_signature` and `parse` return `false` if the name, a parameter or the return type is invalid. The error has then already been logged, and the body is not parsed.

A default value is a [constant expression](#constant-expressions). Its AST node is stored in `default_value` of the parameter, which is empty if there is none. The parser does not check whether the value fits the type of the parameter; that is the task of the type checker.

### Generic parameters

`generic_parameter_parser::parse` handles the list between `<` and `>` after the name of a struct or function. Each parameter becomes a placeholder: a `type_definition` with only a name, in which `is_generic_type` is `true`. The struct or function owns its placeholders, in `generic_parameters`. They are not registered in the program structure, because they only exist inside that struct or function.

- The name must be a valid identifier that is not visible as a type yet, see [Generics](../language/generics.md#what-can-be-generic). The generic parameters of all structs are parsed after all types are registered, so declaration order does not matter for this check.
- `generic_scope` finds a placeholder by name: first in the function, then in the struct that the function belongs to. It is passed to the type expression parser together with the path of the module.

### Type expressions

`type_expression_parser::parse` handles every place where a type is written: parameters, return types, variables and fields. It receives a range of tokens, the path of the module in which the type is used, and the generic parameters that are visible there. A name is looked up as a generic parameter first, and then as a type.

The result is a `type_expression`:

| Field | Contents |
|---|---|
| `type` | The type it refers to. This is a placeholder for a generic parameter, and empty for a function type. |
| `generic_arguments` | The arguments after the name, as a list of type expressions |
| `function` | For a function type: the types of the parameters and the return type. Otherwise empty. |
| `array_parts` | Every `[]` and `[n]` in the order in which they are written. A part is dynamic, or has a fixed size. |
| `is_owned`, `is_const`, `is_ref`, `is_ptr` | The modifiers |
| `is_valid` | `false` if something is wrong with the type. The error has then already been logged. |


- The range can be longer than the type itself. The parser stops at the end of the type, and `token_index_to` is the first token after it. In a declaration, that is the name of the variable.
- An unknown type gives a `type_expression_errors` value instead of a result. The parser does not log this, because it is not always an error: the expression parser uses it to tell a declaration from an assignment.
- `find_end` gives the first token after a type, without looking up names or logging errors. The expression parser uses it to see whether a statement can be a declaration.
- An array size is a [constant expression](#constant-expressions) that gives an integer of at least 1. An array that does not fit in a 64-bit address space is an error.
- The number of generic arguments must be equal to the number of generic parameters of the type. The parser only stores the arguments: creating a separate version of the type for them (monomorphizing) is a later step. Until then, the size of such a type is not final.
- The return type of a function type is a complete type expression. The array parts after it therefore belong to the return type: `ref func() -> i32[]` is a function that returns an array.

Which combinations of modifiers are valid is defined in [Types](../language/types.md).

### Constant expressions

`constant_expression_parser::parse` parses an expression of which the compiler must be able to calculate the value, with the [expression parser](#expressions), and gives its AST node. `evaluate_integer` calculates the value of such a node as an `i64`, the [default type](../language/types.md#types-of-literals) of an integer literal. An overflow and a division by zero are errors.

Every name is an error, because the parser does not know the values of constants and enums yet. See [implementation-gaps.md](../../agent/implementation-gaps.md).

### Bodies

`body_parser::parse_body` processes the constructs of a body in order and gives one AST node for each. It uses `type_key` to choose a parser:

| `type_key` | Parser |
|---|---|
| `statement_type_key` | `expression_parser::parse` |
| `if_type_key` | `conditional_parser::parse_if` |
| `if_else_type_key` | `conditional_parser::parse_if_else` |
| `else_type_key` | `conditional_parser::parse_else` |
| `for_type_key` | `loop_parser::parse_for` |
| `while_type_key` | `loop_parser::parse_while` |

The conditional and loop parsers pass the condition to the expression parser, without the surrounding parentheses. They pass their own body to `parse_body` again, so nesting works to any depth.

A `for` header is divided at each `;` into exactly three expressions: initializer, condition and update. Any other number is an error.

All variables of a function stay in its list `variables`. At the end of a block, and at the end of a `for` statement, the variables that were declared in it get `is_visible = false`. They are then no longer found, and their name can be used again.

### Host

An expression is always part of a module or a function. This *host* determines where names are looked up and where a new variable is added. It is passed as a `host_type` with a pointer to the definition:

| `host_type` | Pointer | Meaning |
|---|---|---|
| `function` | `function_definition *` | Code in a function or method |
| `module` | `module_definition *` | Module-level statements |
| `type` | | Not allowed: a statement cannot be directly in a struct |

A sub-expression has no host of its own: its names are looked up in the function or module of the surrounding expression. Use `parse_sub_expression` for an expression that must have a value, such as a condition. Assignments and declarations are errors there.

The pointer is a `void *`, so the compiler cannot check that it belongs to the `host_type`. The bodies of conditionals and loops receive the host of the surrounding function or module, never their own AST node.

## Expressions

`expression_parser::parse` converts a range of tokens into one AST node. It works in three steps.

### 1. Declaration or assignment

This step is skipped for a sub-expression.

A statement that starts with `return` becomes a `return_statement`. Everything after the keyword is parsed as a sub-expression, and stored as its operand. It is an error outside a function, without a value in a function with a return type, and with a value in a function without one. The parser does not check whether every path of a function ends with `return`, or whether the value fits the return type.

For every other statement, the parser searches the statement for an assignment operator, and checks whether it starts with a type:

| The statement | Meaning |
|---|---|
| starts with a type and a name | A declaration: the variable is added to the function or module. The initial value is optional. |
| has an assignment operator, but does not start with a type | An assignment to an existing variable; an error if it does not exist |
| has neither | An ordinary expression |
| has more than one assignment operator | An error. An `=` inside an initializer list belongs to that list, and does not count. |

If there is an assignment operator, a node for the variable and a node for the operator are placed at the start of the list of step 2. Parsing continues after the operator.

Every declaration gives a `variable_definition` node. Its initial value, if there is one, is the complete assignment as a child. The operator is therefore kept as well:

```text
i32 a;        variable_definition "a"

i32 a = 1;    variable_definition "a"
              └─ assignment "="
                 ├─ variable_reference "a"
                 └─ constant_value "1"

a = 1;        assignment "="
              ├─ variable_reference "a"
              └─ constant_value "1"
```

A `variable_definition` without a child gives the variable its [zero value](../language/variables.md#zero-value), every time the statement is executed.

### 2. From tokens to a flat list of nodes

The parser goes through the tokens from left to right. For each token, the first case that applies is used:

1. **String literal**: a token of the kind `string` becomes a constant. The `"` tokens around it are skipped.
2. **Number or `bool`**: becomes a constant.
3. **`null`**: becomes a `null_value`. It is not a constant, because it has no type of its own.
4. **Operator**: becomes an operation.
5. **Variable**: becomes a reference to the variable that is found.
6. **Function**: becomes a call. Each argument is parsed as a sub-expression.
7. **`(`**: the range up to the matching `)` is parsed as a sub-expression, which gives one node.
8. **`;`**: ends the expression.
9. Anything else is an error.

A name is looked up as a variable first, and then as a function.

The lexer produces `<<` and `>>` as two separate tokens. Combining them is the task of this step, see [Shift operators and generics](../language/lexical-structure.md#shift-operators-and-generics).

### 3. From a flat list to a tree

`build_expression_tree` uses the shunting yard algorithm. It first puts the nodes in postfix order, in which an operator comes after its operands. It then builds the tree by combining each operator with the operands before it.

- The levels and the associativity come from the [precedence table](../language/expressions.md#precedence) in the language specification. `get_precedence` and `is_right_associative` must match it.
- A unary operator takes one operand, and all other operators take two. `return` is not part of the list, because it takes the whole expression after it, see [step 1](#1-declaration-or-assignment).
- The conditional expression `? :` takes only its condition from the list. Both branches are complete expressions, which are parsed at the `?` and stored as arguments of the `conditional_expression` node. Operators around the conditional expression therefore do not affect the branches.
- Exactly one node must remain. If there are more, an operator or `,` is missing, as in `1 2`, and this is logged as an error.

`10 * 20 / 12` becomes the following tree. The operators have the same level, so they are grouped from left to right:

```text
operation "/"
├─ operation "*"
│  ├─ constant_value "10"
│  └─ constant_value "20"
└─ constant_value "12"
```

## AST nodes

An `ast_node` has two lists of nodes: *children* and *arguments*. Their meaning depends on `type`:

| `type` | Arguments | Children |
|---|---|---|
| `operation` | | 0: left operand, 1: right operand |
| `assignment` | | 0: variable, 1: value |
| `constant_value` | | |
| `null_value` | | |
| `variable_definition` | | 0: the assignment of the initial value, if there is one |
| `variable_reference` | | |
| `function_call` | the arguments of the call | |
| `conditional`, `conditional_else_if` | 0: condition | the body |
| `conditional_else` | | the body |
| `conditional_expression` | 0: condition, 1: value if true, 2: value if false | |
| `loop_for` | 0: initializer, 1: condition, 2: update | the body |
| `loop_while` | 0: condition | the body |
| `return_statement` | | 1: the value, if there is one |
| `empty` | | |

- An operator with a single operand, such as a unary operator or `return`, stores it as the right operand. Child 0 is then a node of type `unknown`.
- `conditional` is an `if` statement and `conditional_expression` is the operator `? :`. Only the second one has a value.
- As in the code map, `conditional_else_if` and `conditional_else` follow the `conditional` node in the same list.
- `empty` represents a statement without content: a single `;`.

The other fields:

| Field | Contents |
|---|---|
| `value` | The text of the literal or operator, or the name of the variable or function |
| `token` | The token from which the node was made, for the position in an error message |
| `related_type`, `related_type_expression` | The type of a constant, a variable, or the result of a call. Empty for `null_value`: the type checker has to take it from the context. |
| `related_function_definition` | The function that is called |
| `is_unary_operation`, `is_binary_node` | Whether the operator has one operand, and whether children 0 and 1 are a left and a right operand |
| `node_state` | `compiler_error` if the node could not be parsed completely |

## Errors

| Kind | How it is reported |
|---|---|
| An error in the source code | `context.log_error(line, column, message)`, after which parsing continues where possible |
| An error in the compiler itself | A `compiler_exception` |

- Give the line and column of the token that caused the error.
- A parser that cannot complete a node sets `node_state` to `compiler_error`.
- A rule that does not match is not an error, see [Results](#results).

## Ownership and lifetime

The results of the parser refer to data that is owned by others:

| Owner | Data | Referred to by |
|---|---|---|
| The caller of the parser | the list of tokens | `ast_node::token` and all token positions |
| `parser` | the code map | `related_token_capture` of modules, types and functions |
| `compile_context` | the program structure and the diagnostics | `related_type` and `related_function_definition` of AST nodes |

- The list of tokens and the `parser` must exist for as long as the program structure and the AST are used.
- `first_mapping_pass` clears the code map. Calling it again makes every `related_token_capture` invalid.
- A copy of an `ast_node` shares its children and arguments with the original.

## Adding a language construct

1. **Specification**: describe the construct in `/docs/language`, including the [grammar](../language/grammar.md). Do not start building before that is complete.
2. **Spelling**: add each new keyword and symbol to `compiler/lang/spelling.hpp`.
3. **Reserved words**: add each new keyword to `symbol_utils::is_valid_identifier`, so that it cannot be used as a name.
4. **Keys**: add a type key and a key for each part to `range_keys`.
5. **Rule**: add a `range_parser` to `parse_methods`, and define it in `init`. Do not write your own loops over tokens if a rule can do the work.
6. **Pass 1**: in `range_scanner`, try the rule in the scopes where the construct is allowed, before the statement rule, and map its body.
7. **Pass 2**: register the definition in `definition_parser`, or add a case to `body_parser` that calls the parser for the construct.
8. **Build**: add new source files to `CMakeLists.txt`.
9. **Tests**: test the code map and the result of pass 2 separately.

For a new operator, steps 4 to 7 are replaced by `symbol_utils::is_operator` and `expression_parser::get_precedence`.

## Tests

Every subsystem has its own folder in `tests`. The tests of the parser are in `tests/parser`:

| File | Tests |
|---|---|
| `range_capture_test.cpp` | The instructions of `range_parser` |
| `parser_tests.cpp` | Pass 1: the code map for each construct |
| `code_map_tests.cpp` | Pass 1: combinations of constructs, and errors |
| `parser_scan_tests.cpp` | Both passes: registering modules, types and functions |
| `function_parser_tests.cpp` | Parameters, return types, `return` and errors in functions |
| `struct_parser_tests.cpp` | The fields of structs, and their layout |
| `type_expression_parser_tests.cpp` | Modifiers, arrays, function types and generic arguments in type expressions |
| `body_parser_tests.cpp` | Conditionals, loops and the scope of variables |
| `expression_parser_tests.cpp` | The AST of an expression |

The parser depends on these subsystems, which have their own tests:

| File | Tests |
|---|---|
| `lexer/lexer_tests.cpp` | The tokens that the parser receives |
| `lang/namespace_tests.cpp` | Splitting and combining paths |
| `meta/module_definition_tests.cpp` | Adding definitions to modules, and looking them up by path |
| `meta/program_structure_tests.cpp` | Registering definitions, and errors |
| `meta/type_definition_tests.cpp` | The layout of types, methods and monomorphizing |
| `meta/struct_layout_tests.cpp` | Offsets, size and alignment of structs, compared with structs in C |
| `meta/function_definition_tests.cpp` | Arguments, and the offsets and visibility of variables |
