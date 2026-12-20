# Type checker

The type checker is the only place in the compiler that contains type rules. It is the class `type_checker` in `compiler/meta`. The parser asks it, and has no type rules of its own.

The rules themselves are in the language specification. This document describes how the compiler applies them.

## Scope

The type checker answers the questions that the parser needs to give every expression a type:

| Method | Question | Rules |
|---|---|---|
| `get_operation_type` | Which type does an operator give, and which types must its operands have? | [Expressions](../language/expressions.md) |
| `get_common_type` | To which type are two values converted if they must have the same one? | [Operands of different types](../language/expressions.md#operands-of-different-types) |
| `takes_type` | Does a literal get this type itself, so that it is not converted? | [Types of literals](../language/types/conversions.md#types-of-literals) |
| `can_convert` | Can a value be converted to a type automatically? | [Automatic conversions](../language/types/conversions.md#automatic-conversions), [Passing arguments](../language/functions.md#passing-arguments) |
| `check_explicit_conversion` | Can a value be converted to a type explicitly? | [Explicit conversions](../language/types/conversions.md#explicit-conversions) |
| `get_member_owner` | Which struct has the members of this value? | [Accessing members](../language/structs.md#accessing-members) |
| `get_element_type` | Which type does `a[i]` have? | [Arrays](../language/types/arrays.md#arrays), [Strings](../language/types/primitive-types.md#strings) |
| `check_index` | Is an index of which the value is known valid? | [Arrays](../language/types/arrays.md#arrays) |
| `get_call_type` | Can this value be called, and which type does that give? | [Chains](../language/expressions.md#chains) |
| `can_access_private` | Can a private member be used in this function? | [Visibility](../language/modules.md#visibility) |
| `check_declaration_access` | Can the name of a struct, function or variable of a module be used in the code of this module? | [Visibility](../language/modules.md#visibility) |
| `check_initial_value` | Can a variable or field of this type be declared with `=` and this value? | [Assigning to references](../language/types/references.md#assigning-to-references) |
| `can_assign_to` | Can this expression be the target of an assignment? | [Assignment](../language/variables.md#assignment) |
| `has_valid_modifiers` | Is this combination of modifiers allowed? | [Modifiers](../language/types/type-expressions.md#modifiers) |
| `combine_modifiers` | Which type is `ref T` if `T` is a `const point`? | [Combining modifiers](../language/generics/arguments.md#combining-modifiers) |
| `derive_generic_arguments` | What are the generic arguments for this call? | [Calling a generic function](../language/generics/calls.md#calling-a-generic-function) |
| `choose_function` | Which of the functions with this name is called, and with which generic arguments? | [Overloading](../language/functions.md#overloading), [Overloading of generic functions](../language/generics/calls.md#overloading) |
| `choose_constructor` | Which constructor creates this value, and what are the generic arguments of the struct? | [Constructors](../language/structs.md#constructors-and-destructors), [Creating a generic struct](../language/generics/creating-structs.md#creating-a-generic-struct) |
| `get_zero_value_constructors` | Does this type have a zero value, and which constructors give it? | [Zero value](../language/variables.md#zero-value) |
| `choose_function_value` | Which function is meant if its name is used without a call, and with which generic arguments? | [Functions as values](../language/functions.md#functions-as-values), [Generic functions as values](../language/generics/calls.md#generic-functions-as-values) |
| `has_same_parameters` | Do two functions with the same name have the same parameter types, so that they cannot exist together? | [Name conflicts](../language/modules.md#name-conflicts) |

One question can use another, so each rule has one implementation.

The type checker does not check complete code. Whether every path returns, whether a variable is used after it was moved, and whether a value fits in every place where it is used, belong to a separate subsystem. That subsystem uses the type checker for its type rules.

The type checker keeps no state, and never changes an AST or a definition. It does not look up names, create instances or calculate sizes: those stay in `program_structure`, `type_definition` and `type_expression`.

## Input and results

A question about a value receives its `ast_node`, because some rules depend on what the value is: a literal takes another type more easily than a variable, and `null` has no type. Its type is read from `related_type_expression`. Operators are passed as `ops_and_actions`, from `compiler/lang`.

Every question that can fail gives a `std::expected` with the answer or a `type_error`:

| Field of `type_error` | Contents |
|---|---|
| `reason` | Why it is not allowed, as an `enum class` |
| `node` | The part of the expression that caused it. Empty if that is the value that the question was about. |

The type checker never logs. The caller logs the error at the position of `node`, or of the value itself, with the text that `type_error::get_message` gives.

## Private declarations

`check_declaration_access` receives the name of a declaration, whether it is private, the module that contains it, and the module of the code that uses it. A private declaration can be used if the second module is the first one, or is nested in it at any depth.

The same holds for every module around the declaration. `a::b::f` can therefore only be used inside `a` if `b` is a private module of `a`, also if `f` is public. The error names the outermost one that cannot be used, because nothing inside it can be used either.

The question is about a name, not about a value. A value with a private type, such as the result of a public function, can be used everywhere. For members of a struct, see `can_access_private`.

## Initial values

`check_initial_value` only checks the operator, not whether the value fits the type. For a `ref` or `ptr`, the value must be `null`. A `zero_value` node with the type of a `ref` or `ptr`, such as `T()` in an instance, is null as well. Otherwise the `reason` tells which operator is needed: `needs_move_operator` for an `owned ref`, and `needs_reference_operator` for every other `ref` or `ptr`.

In a template, `T x = v` gives `depends_on_generic`, and so does `ref T x = T()`. The answer follows in the instance.

## Operators

`get_operation_type` gives three types: those that the left and the right operand must have, and that of the result.

| Operators | Operands | Result |
|---|---|---|
| `+` with a `string` | both a `string` | `string` |
| `+` `-` `*` `/` `%` | the common type | the common type |
| `&` `\|` `^` | the common type, an integer | the common type |
| `<<` `>>` | each keeps its own integer type; a `bool` gets the type of the other operand | the type of the left operand |
| `==` `!=` `<` `>` `<=` `>=` | the common type | `bool` |
| `:==` `!==` | references or pointers, not converted | `bool` |
| `&&` `\|\|` `!` | `bool` | `bool` |
| `-` before an operand | a signed integer or floating point | the same type |
| `~` | an integer | the same type |

If an operand is a `ref` or `ptr`, its underlying type counts, except for `:==`, `!==` and a comparison with `null`. The parts of the specification about [logical operators](../language/expressions.md#logical-operators) and [null](../language/types/references.md#null) describe the exceptions for `bool` and `null`.

## Conversions

If an operand must get another type, the parser puts a node of the type `conversion` around it:

```text
i32 a;  i64 b;

a + b         operation "+"                    i64
              ├─ conversion                    i64
              │  └─ variable_reference "a"     i32
              └─ variable_reference "b"        i64
```

The type of the node is the type after the conversion, and child 0 is the value. `i64(a)` in the source gives the same node. A later step therefore converts where there is a node, and nowhere else.

A `ref` is used like the value itself, so reading through it gives no `conversion` node.

An explicit conversion gives a node in every case, see [Explicit conversions](parser/expressions.md#explicit-conversions). An address from `ptr(...)` has no type of its own. Like `null`, it is skipped when generic arguments are derived, and it fits every `ptr`. A question that needs the type of the value at the address gives `address_without_type`.

## Literals and constants

A literal starts with its [default type](../language/types/conversions.md#types-of-literals). If the other operand requires another type, and the value fits, the node of the literal gets that type. There is no `conversion` node, because nothing is converted when the program runs. `x * 2` is therefore an `i32` if `x` is one. A calculation with only literals follows the same rule as a whole.

A character literal next to a string gets the type `string`, because it is joined as the character. Its `value` remains the number of the character.

`constant_evaluator` calculates the value, to see whether it fits:

| Method | Result |
|---|---|
| `is_constant` | Whether the compiler can calculate the value of a node |
| `evaluate_integer` | The value as an `i64`, or an error, such as an overflow or a division by zero |
| `check_fits` | Whether every step of the calculation fits in a given integer type |

It does not log either. The parser also uses it for the size of an array. `constant_expression_parser` only parses constant expressions.

## Choosing a function

`choose_function` receives all functions that can be meant, the written generic arguments if there are any, and the nodes of the arguments. The caller looks up the functions, see [Functions with the same name](parser/definitions.md#functions-with-the-same-name). The answer is the function and its generic arguments, in the order of its parameters.

If there is only one function, there is nothing to choose. Its generic arguments are determined, and it is an error if their number is wrong. The number and types of the other arguments are not checked: that belongs to the checks of complete code, see [Scope](#scope). With several functions, the following steps are done:

1. **Written arguments**: if there are any, only functions with that number of generic parameters remain.
2. **Number of arguments**: a function remains if it has a parameter for every argument, and every other parameter has a default value.
3. **Generic arguments**: they are the written ones, or the result of `derive_generic_arguments`. They are filled in in the types of the parameters. A function for which this fails does not match.
4. **Conversions**: a function remains if `can_convert` is true for every argument.
5. **Default values**: if a function without missing arguments remains, those with missing arguments are left out.
6. **Ranking**: each argument gets the level of its conversion, from the [list in the specification](../language/functions.md#overloading). A function is better if it is at least as good for every argument, and better for at least one. The functions for which no other one is better remain.
7. **Equally good functions**: an ordinary function is chosen before a generic one. Of several generic functions, the most specific one is chosen. Of two methods of an instance, the one without a generic parameter in the parameters of its template is chosen.

Exactly one function must remain. Otherwise the `reason` is `no_matching_function` or `ambiguous_call`.

Function A is more specific than B if the generic arguments of B can be derived from the types of the parameters of A, but not the other way around. The generic parameters of A then count as ordinary types. This uses the same comparison of types as `derive_generic_arguments`.

If one of several functions has an error in its signature, it is not certain which function is meant. None is chosen then, also if another one matches: the `reason` is `depends_on_generic`, so the result of the call is unknown and there is no second error. If such a function is the only one, it is chosen, but a problem with its generic arguments is not reported. If two functions are left with the same parameters, the first one is used: the other one has already been reported.

If the type of an argument depends on a generic parameter, steps 2 and 4 only leave out a function if it is certain that it cannot match. If none remains, that is an error in the template itself. If several remain, the `reason` is `depends_on_generic`.

`choose_constructor` uses the same steps for the constructors of a struct. If the arguments of a generic struct are not written, the generic parameters of the struct take the place of those of the function. Without values, only constructors that can be called without them take part, also if there is just one: otherwise the struct has no zero value.

`choose_function_value` has no arguments to choose with. Written generic arguments leave out the functions with another number of generic parameters. It is an error if more than one function is left, or if a generic function has no written arguments.

For a `ref` or `ptr` parameter that is not `const`, `can_convert` is false for a constant or a part of one. For such a `ref`, and for every `ptr`, it is also false for a temporary value that is not a new struct value. The exception is an integer literal for a `ptr`, which is a raw address, whatever the type of the `ptr` is. A reference in a constant struct refers to something that is not a part of that constant. See [Passing arguments](../language/functions.md#passing-arguments).

`has_same_parameters` compares generic parameters by their position, not by their name: `f<T>(T x)` and `f<U>(U x)` have the same parameters.

## Generic code

In a [template](parser/struct-instances.md#instances-of-generic-structs), the answer can depend on a generic parameter. The `reason` is then `depends_on_generic`, which the caller does not log. The node keeps an empty type, and so does an expression that uses it, except for an operator that always gives a `bool`. If the parameter makes no difference to the answer, the question is answered normally.

When the body is parsed again for an instance, all types are known. The type checker does not know whether it is working on an instance.

`choose_function` and `derive_generic_arguments` only give the generic arguments. The parser finds or creates the [instance](parser/function-instances.md#instances-of-generic-functions) in `program_structure`.

## When it is used

The expression parser asks for the type of a node as soon as that node is complete, in step 4 of [pass 2](parser/definitions.md#pass-2-program-structure-and-ast). The types of everything inside it are known by then. A chain and deriving `T` both need the type of an expression before the rest can be parsed.

## Source files

| File in `compiler/meta` | Contents |
|---|---|
| `type_checker` | All type rules |
| `type_error` | The reason and the node of an error |
| `operation_types` | The types of the operands and the result of an operator |
| `chosen_function` | The function that a call refers to, and its generic arguments |
| `constant_evaluator` | The value of a constant expression |

They do not depend on the parser.

## Tests

`tests/meta/type_checker_tests.cpp` and `tests/meta/constant_evaluator_tests.cpp` test the rules without the parser, with the combinations in the language specification. The parser tests check the types and the `conversion` nodes in the AST.
