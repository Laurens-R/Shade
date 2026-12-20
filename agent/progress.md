# Progress

Start with [next-steps.md](next-steps.md) for the current state and the work that comes next. This file is the history.

## Language specification

**Status on 2026-12-19:** all chapters in `/docs/language` written; the user is reviewing them. All status markers were removed at the user's request. The generics chapter was worked out with the user (Q67 to Q86), and the rules for moving were completed (Q87 to Q89). No questions about these chapters were open at that point.

No compiler work should start until the user marks the specification as complete. (Outdated: the user has asked for the compiler work described below since then.)

Next steps:

1. The user reviews the chapters and marks the specification as complete.
2. The differences in [implementation-gaps.md](implementation-gaps.md) can then be planned.

## Lexer

**Status on 2026-12-19:** rewritten at the user's request to follow `/docs/language/lexical-structure.md`, with tests in `tests/lexer/lexer_tests.cpp`. The parser now puts the separate tokens of a path such as `m::a` back together. Q92 to Q95 were answered and built on the same day: tokens have a kind, and the parser uses `has_spelling` to look for keywords and symbols.

## Parser

**Status on 2026-12-19:** `range_parser` and pass 1 (the code map) checked against the specification and fixed at the user's request. `/docs/compiler/parser.md` was extended with the new rules; the user still has to review that. Q96 (`import`) and Q97 (array parts and function types) are deferred by the user. Pass 2 does not use the new constructs yet, see [implementation-gaps.md](implementation-gaps.md).

**Pass 2, 2026-12-19:** the parts that already existed were checked against the specification at the user's request, and fixed: registering definitions, name lookup, functions and methods, type expressions, conditionals, `for` and `while`, and expressions with their operators, calls, assignments and declarations. Constructs without a parser were out of scope; they give an error instead of being ignored. `/docs/compiler/parser.md` was changed in the same places; the user still has to review that. Declarations without an initial value and `null` were added on the same day, after Q98 to Q100 were answered.

**Tests, 2026-12-19:** at the user's request, every test that runs pass 2 or the expression parser compares the resulting AST, also for invalid code (`describe_node` and `describe_function` in `tests/parser/parsed_source.hpp`). Do the same in new tests: only checking for errors is not enough. This showed that an invalid type, such as `owned i32` or `i32[0]`, gave an error but also an ordinary AST; fixed with `type_expression::is_valid`.

**Folders, 2026-12-19:** at the user's request, the passes were separated into `compiler/parser/scanning` (pass 1, `range_scanner`) and `compiler/parser/parsing` (pass 2, `definition_parser`). `parser` only runs them. Behavior did not change. The source files section of `/docs/compiler/parser.md` was updated; the user still has to review that.

**Type expressions and signatures, 2026-12-19:** completed at the user's request, after Q97 and Q107 to Q109 were answered: any number of array parts, calculated array sizes, function types, generic parameters and arguments, and default values. The documentation was changed first; the user still has to review that. Q106 (arrays of functions) is open. What remains is listed in [implementation-gaps.md](implementation-gaps.md).

**`return` and struct fields, 2026-12-19:** built at the user's request, after Q102 and Q110 were answered. Parameters and fields share `typed_declaration_parser`. Sizes stop at `largest_size` instead of overflowing, because a struct can still grow while other structs are parsed. The user still has to review the changes in `/docs`.

**Member access, 2026-12-19:** fields, method calls, `this` and assigning to fields, built at the user's request after Q111 to Q113 were answered. `private` is checked for fields and methods. The user still has to review the changes in `/docs`.

**Chains, 2026-12-19:** indexing, calls to stored functions and chains of up to 128 parts, built at the user's request (Q114). `fill_in_generics` is shared by chains and `monomorphize`. The user still has to review the changes in `/docs`.

**Design of generic structs, 2026-12-19:** written in `parser.md` after Q103 and Q116 to Q118 were answered. Approved and built on the same day: `instance_parser`, `instance_queue` and `type_definition::monomorphize`, with tests in `tests/parser/instance_parser_tests.cpp`. Two things differ from the first design, and are now in `parser.md`: the types in a signature get instances only when the method is first called, and there is a limit on the length of a name. For what comes next, see [next-steps.md](next-steps.md).

**Design of generic functions, 2026-12-19:** written after Q130 to Q135 were answered, in `parser.md` (Functions with the same name, Instances of generic functions, Written generic arguments) and `type-checker.md` (Choosing a function). Two rules were added to `generics.md` and `functions.md`. Approved on the same day.

**Overloads, 2026-12-19:** built as the first part of that design, after Q136 was answered: a list of functions for each path, an error for functions with the same parameter types, and `type_checker::choose_function`, with tests in `tests/parser/overload_tests.cpp`. The parser now chooses the function after the arguments of a call are parsed. 

**Written generic arguments, 2026-12-19:** built as the second part: `max<u8>(1, 2)`, `a.map<string>(f)` and `twice<i32>` as a value, with tests in `tests/parser/generic_arguments_tests.cpp`. `find_generic_arguments_end` decides between generic arguments and a comparison. 

**Instances of generic functions, 2026-12-20:** built as the last two parts of the design, also for methods with generic parameters of their own, with tests in `tests/parser/function_instance_tests.cpp`. `instance_origin` is shared by structs and functions, and `generic_method` is now `generic_function`. The queue handles the functions that a body needs before the others: with the old order, code that needs two new instances each time would never reach the limit.

**Design of the type checker, 2026-12-19:** written in `type-checker.md` after Q119 to Q122 were answered. It only has what is needed now: the user will create a complete code-checking subsystem later, so do not add checks of complete code. The existing rules were moved on the same day without a change in behavior: from `expressionparser`, `typeexpressionparser`, `type_definition` and `constant_expression_parser` to `type_checker` and `constant_evaluator`. `symbol_utils` moved to `compiler/lang`, because `compiler/meta` must not depend on the parser. After that, operators, conversions, literals and deriving generic arguments were built, with tests in `tests/parser/expression_types_tests.cpp` and `tests/meta`.

**Feedback from the user, 2026-12-19:** do not call an existing test invalid because new code rejects it. Compare it with the text of the specification first. If the specification does not state the rule, ask the user, and do not edit the test before the answer.

**Feedback from the user, 2026-12-19:** never put type rules outside `compiler/meta`. Check the documentation and the closed questions before presenting something as open.

**Feedback from the user, 2026-12-19:** extend existing structures as much as possible, and do not invent new ones next to them. Search the specification before calling a rule new: "a method always works on a value" was already in `structs.md`.

**Feedback from the user, 2026-12-20:** never have separate code paths for the same check. If something works in one place and not in another, such as `::m::p a;` in a parameter but not in a variable, first look for a duplicated check and remove it, instead of only adding it to the gap list. The cause there was a check on the name of a type that only `find_end` had; `type_expression_parser::parse` and `find_end` now share `capture_named_type`. At the user's request, the checks on the name in a declaration and the token after it were then merged into `typed_declaration_parser::check_name`, for variables, fields and parameters. `wrong_declarations_give_the_same_error_everywhere` in `expression_parser_tests.cpp` compares all places.

**Module-level statements, 2026-12-20:** built at the user's request: the variables of modules are registered before the signatures of functions (`register_variables` in `definition_parser`), and module-level statements are parsed with `body_parser` into `module_definition::ast`. The order of steps 2 and 3 in `definitions.md` was corrected, and `bodies.md` describes the new host `module_block`. A variable of a module is now hidden by a function or struct in a nearer module. Not included: `import`, and checking a function that uses a variable before it has its value. Q162 to Q164 were answered on the same day. Since then, a local variable cannot be used in its own initial value either (`declaration_end_token_index`). The user still has to review the changes in `/docs`. Tests are in `module_statement_tests.cpp`.

**References declared with `=`, 2026-12-20:** declaring a `ref` or `ptr` with `=` and a value other than `null` is now an error, built at the user's request: `type_checker::check_initial_value`, used by `expression_parser::parse` for variables and by `struct_parser::check_default_value` for fields, also in instances. The zero value of a reference counts as `null`, so `T b = T();` works for every `T`. Not included: `:=` and `<-` themselves, and assigning with `=` to an existing `owned ref`. Q165 was answered afterwards: a default value of a parameter follows the rules for an argument. That is in the specification, but not checked yet. The user still has to review the changes in `/docs`. Tests are in `expression_parser_tests.cpp`, `struct_parser_tests.cpp`, `module_statement_tests.cpp`, `function_instance_tests.cpp`, `instance_parser_tests.cpp` and `type_checker_tests.cpp`.

**Private declarations, 2026-12-20:** `private` is now checked for modules, structs, module functions and module variables, built at the user's request: `type_checker::check_declaration_access`, used by `type_expression_parser` for names of types and by `expression_parser` for everything else. A private module also hides what is in it. `is_private` was added to `module_definition` and `type_definition`, and `related_module` to `variable_definition`. One existing test used a private function outside its module, and was corrected. Not included: enums and external functions, which are not parsed yet. Q166 was answered on the same day: a part of a module with another visibility than the first part is an error. The user still has to review the changes in `/docs`. Tests are in `private_declaration_tests.cpp`, `type_checker_tests.cpp` and `module_definition_tests.cpp`.

**Fields and parameters with an error, 2026-12-20:** built at the user's request: they stay in the program structure, with an unknown type (`type_expression::create_unknown`), an invalid default value or an empty name. The rest of a function is parsed after an error in a parameter or the return type. If one of several overloads has an error in its signature, none is chosen. These are no new checks: the later code-checking subsystem needs the complete structure. The user decided that checks of complete code stay out of the parser. Only an invalid function name or wrong generic parameters still end a function. Tests that expected such fields and bodies to be missing were changed with the design. New tests are in `struct_parser_tests.cpp`, `function_parser_tests.cpp` and `overload_tests.cpp`.

**`has_errors` on every definition, 2026-12-20:** built at the user's request, so that a later analyzer can skip what is already known to be wrong. `error_marker` sets it from the positions of the errors, so new errors are included automatically and no parser has to set it. See "Definitions with an error" in `docs/compiler/parser/ast.md`, also for the two cases in which a type is unknown without a mark. `parsed_source` checks for every test source that the marks match the errors. Other tests are in `definition_error_tests.cpp`.

## Program structure (`compiler/meta`)

**Status on 2026-12-19:** checked against the specification and made more robust at the user's request, with tests in `tests/meta`. Sizes and offsets follow [Layout](../docs/language/types/layout.md#layout), and one rule (`variable_definition::get_offset_for_next`) is used for fields, local variables and module variables. Adding a definition under a module or type that does not exist returns `nullptr`. `type_definition::alignment` was removed, because the alignment follows from the fields. Q101 was answered on the same day; Q102 and Q103 are open, and Q104 (arrays of references) is deferred by the user.

**C layout, 2026-12-19:** struct layouts verified at the user's request in `tests/meta/struct_layout_tests.cpp`, which takes the expected values from `offsetof`, `sizeof` and `alignof` of the same structs in C. One bug was fixed: `type_definition::get_size` used the stored offsets, so the size was wrong if a nested struct got its fields later. Enums with their own integer type are still a gap. Q105 was answered on the same day: an empty struct takes 0 bytes.

## Compiler documentation

**Status on 2026-12-19:** `/docs/compiler/parser.md` rewritten, based on the code and the language specification. The user decided that definitions are registered in pass 2 (Q90), and that `? :` has its own node type (Q91). No questions about the parser design are open. New differences in the code are listed under "Parser design" in [implementation-gaps.md](implementation-gaps.md).

**Smaller files, 2026-12-20:** at the user's request, large documents were divided so that a session only loads what it needs. `parser.md`, `types.md` and `generics.md` are now an index, with the contents in a folder of the same name. The closed questions moved to `agent/closed-questions`. The text itself did not change. The comments in the code and tests refer to the new files.

**Error states, 2026-12-20:** at the user's request, every file of the language specification ends with a table of error states, see [Error states](../docs/language/readme.md#error-states). They follow from the rules in the text, not from what the compiler does now. The user still has to review them. Q137 to Q149, about cases that the specification did not state, were answered on the same day, and added to the chapters and tables. The code does not follow the new answers everywhere yet, see [implementation-gaps.md](implementation-gaps.md).

**Bitwise operators, references and names, 2026-12-20:** the three gaps that followed from Q137 and Q139 to Q141 were fixed at the user's request: a `bool` next to an integer in a shift, constants and temporary values for a `ref` or `ptr` parameter when choosing between overloads, and a module, struct or function with the path of another kind. A part of a constant is now also `const` when `T` is derived for `ref T`. Tests are in `expression_types_tests.cpp`, `overload_tests.cpp` and `parser_scan_tests.cpp`. After Q150 and Q151, an integer literal is accepted as a raw address for every `ptr` parameter, as the last choice, and other temporary values are not.

**Explicit conversions, 2026-12-20:** `i32(a)`, `string(a)`, `ptr(a + 8)` and the other primitive types, built at the user's request after Q152 to Q155 were answered: `expression_parser::parse_conversion` and `type_checker::check_explicit_conversion`. The type of `ptr(...)` is a `type_expression` with only `is_ptr`, see `is_raw_address`. Converting text to a number is an error: the user wants library functions for that. Tests are in `expression_types_tests.cpp`, `overload_tests.cpp` and `type_checker_tests.cpp`.

**Zero values, 2026-12-20:** `i32()`, `T()`, `m::point()` and `box<i32>()`, built at the user's request after Q156 and Q157 were answered: the node type `zero_value`, and `expression_parser::parse_zero_value`. A struct in a nearer module now hides a function with the same name further out, confirmed with a test first (`nearest_struct_or_function`, and `nearest_struct_or_function_as_value` for a function that is not called). Tests are in `expression_types_tests.cpp` and `overload_tests.cpp`.

**Constructors and destructors, 2026-12-20:** definition, overloads, `private`, calls such as `file("a")`, `box(5)` and `T(5)`, and zero values that need a constructor. Built at the user's request after Q158 to Q161 were answered. A constructor is a method with a `function_kind`; see `type_checker::choose_constructor` and `get_zero_value_constructors`, `expression_parser::parse_new_value` and `instance_parser::use_zero_value`. Not included: `new`, initializer lists, and checks that need the control flow. Tests are in `constructor_tests.cpp`.

**Design of assignments, 2026-12-20:** `:=`, `<-`, `var`, compound operators, `<-` before an argument and changes to a `const`, written after Q167 to Q173 were answered. The user decided that `=` and `==` always work on the value, and `:=` and `:==` always on the address, also for `null`. That reversed earlier answers, which are marked in the closed questions.

**Assignments, 2026-12-20:** the complete design above was built at the user's request. `type_checker::check_assignment`, `check_target` and `get_inferred_type` replace `check_initial_value` and `can_assign_to`, and are used for variables, fields, parameters and assignments alike. `definition_parser::parse_module_statements` parses the statements of all modules in source order, before the bodies of functions. Tests that used `=` or `==` with `null` for a reference followed the old specification, and were changed with Q167. Not included: `new`, initializer lists, and checks of complete code such as use after a move. Q174, which came up while building, was answered on the same day: a constructor can give a value to a `const` field of its own struct, see `is_field_in_constructor` in `type_checker.cpp`. Tests are in `assignment_tests.cpp`, `inferred_type_tests.cpp`, `expression_types_tests.cpp` and `type_checker_tests.cpp`.

**`new` and initializer lists, 2026-12-20:** built at the user's request after Q175 to Q178 were answered, and the design was added to `docs/compiler/parser/expressions.md` and `docs/compiler/type-checker.md`. See `expression_parser::parse_list`, `apply_list`, `apply_expected_type` and `parse_allocation`, and `type_checker::check_list_fields` and `derive_list_arguments`. A list without a name is parsed first, and gets its type from the place where it is used. Not included: lists with the elements of an array, and reporting every `new` without an owner, see [implementation-gaps.md](implementation-gaps.md). Tests are in `initializer_list_tests.cpp`, `allocation_tests.cpp` and `type_checker_tests.cpp`.

**Array lists, 2026-12-20:** `{ 1, 2, 3 }` and `{ }` for an array, built at the user's request after Q179 and Q180 were answered. See `expression_parser::parse_list` and `apply_array_list`, and `type_checker::check_list_elements`. Only the parser and its type rules: there is no code generation. Not included: checking whether each element can be converted, see [implementation-gaps.md](implementation-gaps.md). Tests are in `initializer_list_tests.cpp` and `type_checker_tests.cpp`.

**Lists as default values, 2026-12-20:** `i32[2] a = { 1, 2 }` and `point p = { x = 1 }` for fields and parameters, built after Q181 was answered. They are parsed in a separate step after all fields and signatures are known, and again for each instance: see [Default values with a list](../docs/compiler/parser/definitions.md#default-values-with-a-list), `constant_expression_parser::parse_default_value` and `typed_declaration_parser::parse_default_list`. A default value that needs itself again is an error (Q182), see `has_infinite_default_value` in `struct_parser.cpp`. Tests are in `initializer_list_tests.cpp`.

## Working notes

- Put each test in the subfolder of `tests` for the subsystem that it tests: `lang`, `lexer`, `meta`, `parser` or `shared`. Add a folder for a new subsystem. (Instruction from the user, 2026-12-19.)
- Put every suspected bug in a unit test first, then fix the code and run the tests again. Do not use separate throwaway programs to investigate. (Instruction from the user, 2026-12-19.)
- Only `/docs/language` counts for the specification. What the compiler or the tests do now is not a source and not an argument for an answer. (Instruction from the user, 2026-12-19.)
- No status markers such as `[Defined]` in the specification. Whatever it states is defined. (Instruction from the user, 2026-12-19.)
- For documentation tasks, only write Markdown files. Do not build or run code. (Instruction from the user for the specification task, 2026-12-19.)
