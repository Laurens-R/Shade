# Code layout of the parser

## Source files

Each pass has its own subfolder in `compiler/frontend/parser`. The files in `parsing` use the rules and results in `scanning`, never the other way around.

| File in `compiler/frontend/parser` | Responsibility |
|---|---|
| `parser` | Runs both passes, and owns the code map |

| File in `compiler/frontend/parser/scanning` | Responsibility |
|---|---|
| `range_scanner` | Pass 1: builds the code map |
| `range_parser` | Generic engine that matches a list of tokens against a rule and captures ranges |
| `parse_methods` | All rules for Shade, as instances of `range_parser` |
| `range_keys.hpp` | The names (keys) of constructs and captured ranges |
| `parsedranges` | The result of a rule: `parsed_ranges`, which contains `parsed_range` items |

| File in `compiler/frontend/parser/parsing` | Responsibility |
|---|---|
| `definition_parser` | Pass 2: walks through the code map to register definitions, and has the functions parsed |
| `functionparser` | Function name, parameters, return type and body |
| `structparser` | The fields of a struct |
| `enum_parser` | The integer type, names and values of an enum, see [Enums](enums.md#enums) |
| `attribute_parser` | The attributes before a declaration, see [Attributes](attributes.md). It handles all of them in the same way. |
| `attributes` | A folder with one class for each attribute, such as `external_c_attribute`, see [The attributes that exist](attributes.md#the-attributes-that-exist) |
| `typed_declaration_parser` | A type, a name and an optional operator with a default value, for a field or a parameter. Its `check_name` checks the name in every declaration, also of a variable |
| `typeexpressionparser` | Type expressions, such as `const ref i32` |
| `generic_parameter_parser` | The generic parameters of a struct or function, such as `<T, U>` |
| `error_marker` | Marks the [definitions with an error](ast.md#definitions-with-an-error) |
| `instance_parser` | Creates the instances of [generic structs](struct-instances.md#instances-of-generic-structs) and [generic functions](function-instances.md#instances-of-generic-functions), and fills them in |
| `constant_expression_parser` | Expressions that the compiler can calculate: array sizes and default values |
| `body_parser` | A list of statements; passes each one to the correct parser, and handles `break` and `continue` |
| `block_scope` | Ends the visibility of the variables that were declared in a block |
| `conditional_parser` | `if`, `else if` and `else` |
| `loopparser` | `for`, `foreach` and `while` |
| `expressionparser` | Expressions, assignments and variable declarations |
| `lambda_parser` | Lambdas and their captured variables, see [Lambdas](lambdas.md) |
| `function_value_builder` | The function around an [external function](../code-generation/functions-as-values.md#external-functions) that is used as a value |
| `found_variable` | The result of looking up the name of a variable, shared by `expression_parser` and `lambda_parser` |
| `token_utils` | Finds or divides at a symbol in a range of tokens, without looking between nested brackets |
| `host_type.hpp` | The kind of definition that contains an expression |

| Other files | Responsibility |
|---|---|
| `shared/spelling.hpp` | All keywords and symbols of the language. The runtime and the bytecode use them too, for the names of types. |
| `compiler/frontend/lang/symbol_utils` | Classifies a single token: identifier, literal or operator |
| `compiler/frontend/ast/ast_node` | The AST node |
| `compiler/frontend/ast/ast_printer` | Writes the [AST as text](ast.md#ast-as-text) |
| `compiler/frontend/ast/variable_identity.hpp` | Which variable a node refers to |
| `compiler/frontend/lang/path_utils` | Divides and combines paths, see [Dividing a path](definitions.md#dividing-a-path) |
| `compiler/frontend/meta` | The program structure and its definitions, and the [type checker](../type-checker.md) |
| `compiler/frontend/meta/attribute_kind.hpp` | Which attributes exist, for the parser and all later steps |
| `compiler/frontend/meta/name_table` | Finds the definitions with a name in a list, see [Finding a name](definitions.md#finding-a-name) |

## Adding a language construct

1. **Specification**: describe the construct in `/docs/language`, including the [grammar](../../language/grammar.md). Do not start building before that is complete.
2. **Spelling**: add each new keyword and symbol to `shared/spelling.hpp`.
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
| `enum_tests.cpp` | Enums: registration, names and values, enum values, conversions and comparisons |
| `type_expression_parser_tests.cpp` | Modifiers, arrays, function types and generic arguments in type expressions |
| `body_parser_tests.cpp` | Conditionals, loops and the scope of variables |
| `module_statement_tests.cpp` | Variables of modules, and module-level statements |
| `private_declaration_tests.cpp` | Private modules, structs, functions and variables of modules |
| `definition_error_tests.cpp` | Which definitions are marked after an error |
| `definition_position_tests.cpp` | The place of the name and the range of each kind of definition |
| `expression_parser_tests.cpp` | The AST of an expression |
| `variable_identity_tests.cpp` | Which variable a node refers to, and the positions in a function that later steps need |
| `attribute_tests.cpp` | Attributes in the source, and external functions |
| `attributes` | A folder with the tests of what all attributes have in common, and a file for each new attribute |
| `assignment_tests.cpp` | `=`, `:=`, `<-` and the compound operators, their targets, and moved arguments |
| `inferred_type_tests.cpp` | Variables that are declared with `var` |
| `initializer_list_tests.cpp` | Initializer lists, with and without a name, and lists with the elements of an array |
| `new_array_tests.cpp`, `length_tests.cpp` | New arrays such as `i32[n]`, and `lengthof` |
| `increment_tests.cpp`, `sizeof_tests.cpp` | `++` and `--`, and `sizeof` in values, array sizes, fields and generic code |
| `conditional_expression_tests.cpp` | `? :` |
| `foreach_tests.cpp` | `foreach` |
| `allocation_tests.cpp` | `new`, with a constructor, an initializer list and a zero value |
| `member_access_tests.cpp` | Chains of `.`, `[ ]` and `( )`, `this` and `private` |
| `overload_tests.cpp` | Choosing between functions with the same name |
| `generic_arguments_tests.cpp` | Written generic arguments, and the difference with a comparison |
| `function_instance_tests.cpp` | Instances of generic functions and methods |
| `generated_definition_tests.cpp` | Bodies and errors of [generated definitions](../generated-definitions.md) |
| `function_value_builder_tests.cpp` | The function around an external one, and which external functions cannot be a value |

The parser depends on these subsystems, which have their own tests:

| File | Tests |
|---|---|
| `lexer/lexer_tests.cpp` | The tokens that the parser receives |
| `lang/namespace_tests.cpp` | Splitting and combining paths |
| `meta/module_definition_tests.cpp` | Adding definitions to modules, and looking them up by path |
| `meta/program_structure_tests.cpp` | Registering definitions, and errors |
| `meta/type_checker_tests.cpp`, `meta/constant_evaluator_tests.cpp` | See [Type checker](../type-checker.md#tests) |
| `parser/instance_parser_tests.cpp` | Instances of generic structs: identity, layout, used methods, errors and limits |
| `meta/definition_builder_tests.cpp` | Building [generated definitions](../generated-definitions.md) |
| `meta/type_definition_tests.cpp` | The layout of types, methods and monomorphizing |
| `meta/struct_layout_tests.cpp` | Offsets, size and alignment of structs, compared with structs in C |
| `meta/function_definition_tests.cpp` | Arguments, and the offsets and visibility of variables |
