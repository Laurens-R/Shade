# Next steps

Handover for a new session, last changed on 2026-12-20. Start here, and only open the other files when a step needs them.

## Where things stand

- The user committed the work up to `fdc43b4`. The code and tests that keep fields and parameters with an error, and everything for `has_errors`, are **uncommitted** on `master`. Do not discard or overwrite them. The user has not asked for a commit.
- The full build has no errors or warnings, and all 484 tests pass.
- Built last: `has_errors` on every definition, fields and parameters with an error stay in the program structure, module-level statements, the rule for `=` in the declaration of a `ref` or `ptr`, and `private` for modules, structs, functions and variables. See the last entries under "Parser" in [progress.md](progress.md).
- Built before that: chains such as `a.items[0].next().x`, the type checker, overloads, and instances of generic structs and functions such as `box<i32>` and `max<u8>`.

| Subject | Design | Code |
|---|---|---|
| Type rules, conversions, deriving `T` | [type-checker.md](../docs/compiler/type-checker.md) | `compiler/meta/type_checker`, `constant_evaluator` |
| Instances of generic structs | [parser/struct-instances.md](../docs/compiler/parser/struct-instances.md#instances-of-generic-structs) | `compiler/parser/parsing/instance_parser`, `compiler/meta/instance_queue.hpp`, `type_definition::monomorphize` |
| Functions with the same name | [parser/definitions.md](../docs/compiler/parser/definitions.md#functions-with-the-same-name), [type-checker.md](../docs/compiler/type-checker.md#choosing-a-function) | `type_checker::choose_function`, `expression_parser::apply_function` |
| Instances of generic functions | [parser/function-instances.md](../docs/compiler/parser/function-instances.md#instances-of-generic-functions) | `instance_parser::use_function`, `function_definition::monomorphize` |
| Chains and calls | [parser/chains.md](../docs/compiler/parser/chains.md#chains) | `compiler/parser/parsing/expressionparser` |

## Step 1: generic functions (done)

Built on 2026-12-19 and 2026-12-20: choosing between overloads, written generic arguments, and instances of generic functions and methods. The decisions are Q130 to Q136 in the [closed questions](open-questions.md#closed). The most important one: after monomorphizing, an instance is an ordinary function or overload in the existing definitions. Every structural detail is stored there, and nowhere else.

## Step 2: questions for the user

There are no open questions, except the three that the user deferred. Q137 to Q161, about missing error states, explicit conversions, zero values, constructors and destructors, and Q162 to Q166, about module-level statements, default values of parameters and private modules, were closed on 2026-12-20. Q96 (`import`), Q104 (arrays of references) and Q106 (arrays of functions) were deferred by the user. Do not raise them again until the user does.

## Step 3: what is still missing for generics

Generic code can be declared, used, resolved and type-checked, up to the AST. A generic struct can be created with a constructor, but not with an initializer list yet. There is no code generation for any code: `compiler/emit` is empty.

The agent proposed this order on 2026-12-20. **The user has not chosen it yet, so ask first.** For each part, check whether `/docs/compiler` has a design. If not, discuss one before building.

1. **Initializer lists and `new`**: `cell { value = 5 }` and `new box(5)`. Constructors and destructors are done. The arguments of a generic struct are derived from the fields, see [Creating a generic struct](../docs/language/generics/creating-structs.md#creating-a-generic-struct) and `type_checker::choose_constructor`. `new` gives an `owned ref`, which needs `<-`.
2. **`<-`, `:=` and `var`** in declarations. Generic code stores a `T` of any type with `<-` (Q82). Deriving `T` from a moved argument, as in `show(<- n)`, depends on it as well.

Also missing, without a proposed order:

- **`sizeof(T)`** is not parsed.
- **`? :`** is not parsed, so the example `max<T>` in [generics/using-parameters.md](../docs/language/generics/using-parameters.md#what-a-generic-parameter-supports) does not compile as written.
- **Lambdas** are not parsed, so `map(items, (i32 x) -> string { ... })` does not work. A named function does.
- **Structs with the same name** and a different number of generic parameters, such as `result<T>` and `result<T, E>`, give an error, although the language allows them.
- **Arrays of references** wait for Q104. Until then, the `T[]` field in `list<ref point>` has no known type, and the size of that struct is wrong, without an error.
- If only one function has a name, the number and types of its arguments are not checked. This belongs to the code-checking subsystem below.

The complete list, also for code that is not generic, is in [implementation-gaps.md](implementation-gaps.md).

The user will design a complete code-checking subsystem later. It will check whether every path returns, whether a variable is used after a move, and whether a value fits where it is used. Do not add such checks to the type checker.

## How the user wants to work

`CLAUDE.md` and [code-rules.md](../docs/project/code-rules.md) always apply. In earlier sessions, these points went wrong:

- Read the existing documentation and closed questions **before** calling something open, new or your own idea. On 2026-12-20, `a :== null` (Q128) was raised as open, while types.md already stated the rule.
- Extend existing structures. Do not build something new next to them. Every structural detail of a program belongs in the existing definitions: `module_definition`, `type_definition`, `function_definition` and `program_structure`.
- Keep all type rules in `compiler/meta`. The parser only asks the type checker.
- Do not call an existing test invalid because new code rejects it. Compare it with the text of the specification. If the specification does not state the rule, ask the user before changing the test.
- Change the documentation before the code. Discuss design choices with the user first.
- Test through unit tests only. Check the resulting AST and the exact error message, not only that there is an error.

## Build and test

Use one build at a time, with at most 6 threads:

```bash
/Applications/CLion.app/Contents/plugins/cmake/bin/cmake/mac/aarch64/bin/cmake --build cmake-build-debug --target tests -j 6
```

```bash
./cmake-build-debug/tests --gtest_filter='instance_parser.*'
```

Leave out `--target tests` to build everything, and `--gtest_filter` to run the full suite.

| Tests | Subject |
|---|---|
| `tests/parser/instance_parser_tests.cpp` | Instances of generic structs |
| `tests/parser/expression_types_tests.cpp` | Types of operators, literals and generic calls |
| `tests/parser/member_access_tests.cpp` | Chains |
| `tests/parser/overload_tests.cpp` | Choosing between functions with the same name |
| `tests/parser/generic_arguments_tests.cpp` | Generic arguments in an expression, and the difference with a comparison |
| `tests/parser/function_instance_tests.cpp` | Instances of generic functions and methods |
| `tests/meta/type_checker_tests.cpp`, `tests/meta/constant_evaluator_tests.cpp` | Type rules without the parser |
| `tests/parser/parsed_source.hpp` | Helpers: `parsed_source`, `describe_node`, `describe_type`, `describe_signature`, `describe_declaration`, `describe_errors` |
