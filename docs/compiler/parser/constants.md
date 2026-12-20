# Constants

How the parser finds the [constants](../../language/variables.md#constants) of the program, and how a constant expression uses them. For the other parts of a constant expression, see [Constant expressions](type-expressions.md#constant-expressions).

## What is stored

A constant is an ordinary `variable_definition`, of a function or of a module. Two members of it are used:

- `variable_expression` is the AST node of the initial value of a constant, as it is the default value of a field. It is empty for every other local variable or variable of a module.
- `constant_state` is `unknown` until it is known whether the variable is a constant, `in_progress` while the initial value of a constant of a module is parsed, and `known` afterwards. A variable is a constant if `constant_state` is `known`, `variable_expression` is set, its node is valid, and `constant_evaluator::is_constant` is `true` for it.

A `variable_reference` to a constant has its value in `constant_value`, a `std::shared_ptr<const ast_node>` to the same node as `variable_expression`. The variables of a function are in a vector, so the node cannot point to the variable itself.

`type_checker::can_be_constant_type` tells whether the type of a declaration allows a constant: `const`, without `ref`, `ptr` and `owned`, and a number type, `bool`, `string` or an enum. A type that is or contains a generic parameter does not.

## Local constants

A local variable, in a function or in a block of a module-level statement, is declared in the order of the source. When `expression_parser` has parsed a declaration with `=` of which the type allows a constant, and the initial value is constant, it stores that node in `variable_expression`, and sets `constant_state` to `known`. Every other declaration gets `known` without a value.

The value of a local constant is parsed once, as part of its declaration. It can only be used after it, because a local variable is not visible before its declaration.

## Constants of a module

The type of a field is parsed in step 2 of [pass 2](definitions.md#pass-2-program-structure-and-ast), and it can use a constant of a module that is declared anywhere, see Q206. The variables of a module are only added in step 3. Its constants are therefore found earlier:

1. **Step 1** adds every module-level statement that starts with `const`, or with `private const`, and that has an `=` outside brackets, to `variables` of its module: with the name before the `=`, `is_private`, `related_module`, `declaration_end_token_index` and an unknown type. A statement that does not have this form is left for step 3, which reports what is wrong with it.
2. **On demand**, `constant_expression_parser::complete_constant` determines whether such a variable is a constant, as described below. It is called when a constant expression uses the name, also in step 2.
3. **Step 3** finds a variable that is already in `variables` by the position of its name, as step 4 does, and does not add it again. Its type is only parsed if `complete_constant` has not done that. Step 3 then calls `complete_constant` for every variable of a module of which `constant_state` is still `unknown`.
4. **Step 4** parses the declaration as every other module-level statement. If `complete_constant` has parsed the initial value, that node is used, and the value is not parsed again. Its errors are therefore logged once.

`complete_constant` does this for a variable of a module:

1. If `constant_state` is `known`, the answer is already there. If it is `in_progress`, it returns `false`, and the caller logs "The value of this constant depends on itself." at the name that it uses.
2. It sets `in_progress`, and parses the type with `type_expression_parser`, with a `declaration_scope` of the module as host. The errors in it are logged here, so step 3 does not parse it again.
3. If the type does not allow a constant, the variable is not one.
4. `could_be_constant` checks the tokens of the initial value without logging anything. Every name must be one that [`check_names`](type-expressions.md#constant-expressions) accepts, and a constant of a module must be declared before this one, because its initial value is a statement that runs at the start of the program. If a name is not accepted, the variable is not a constant: step 4 parses the value as every other initial value, and reports what is wrong with it, such as a variable that has no value yet.
5. Otherwise the initial value is parsed with `constant_expression_parser::parse`, with the same host, and stored in `variable_expression`, also if it is invalid. Its errors are logged here.
6. It sets `known`.

Two constants of a module can never need each other, because each one can only use those before it. A circle through enum values or the size of a struct is still possible, as in `const u64 a = sizeof(s);` with `struct s { u8[a] x; }`. It is reported where the constant is used while its value is `in_progress`.

## Using a constant

`check_names` accepts the name of a constant, or a path to one, such as `m::limit`. `expression_parser::find_constant` looks it up from the host, with the same rules as every other variable: a local variable comes first, then a variable of a module. A name of a variable that is not a constant is still rejected by `check_names`.

When the expression parser creates a `variable_reference` to a variable of a module that has a `constant_state` of `unknown`, it calls `complete_constant` first. If the variable is a constant, `constant_value` of the node is set.

In a constant expression, `name_scope::is_constant` is `true`. A constant of a module can then be used before its declaration, so the check that a variable has no value yet is skipped for it, see Q206. In every other expression, that check stays.

A `variable_reference` without `constant_value` in a constant expression gives `value_not_constant` in `constant_evaluator`: "The value of `m` is not known during compilation." This is the error for `const i32 m = n;` with `u8[m] a;`.

## Calculating

`constant_evaluator::is_constant` and `is_generic_constant` are `true` for a `variable_reference` with `constant_value`. The node is not a literal: like a variable, it does not take the type of the other operand.

The value of the node is that of `constant_value`, calculated with `evaluate_bits` in the integer type of the variable, and it must fit in the type of the calculation. A value that does not fit in the type of the constant, as in `const u8 c = 300;`, gives `number_overflow` at that literal, when the value is needed.

`for_each_size` also goes through `constant_value`, so that the layouts that a `sizeof` in the value of a constant needs are determined before the calculation.

## In a new array

A size after the first one is fixed if it is constant, see [New arrays](expressions.md#new-arrays). A constant is constant, so `i32[n][c]` with `const i32 c = 4;` is an `i32[][4]`. A `const` variable with a value that is only known at runtime is not, so `i32[n][m]` with `const i32 m = n;` creates new dynamic arrays. `can_be_constant` therefore no longer counts `const` variables, and `unsupported_constant_message` no longer names them. It remains for a conversion of a floating-point value and for `? :`.

## Generic code

A constant with a type that is or contains a generic parameter is not a constant. A local constant of which the value depends on a generic parameter, as in `const u64 s = sizeof(T);`, is not one either: the body of a generic function is parsed once, and `constant_value` is not a part of the calculation that [`array_part::fill_in_generics`](type-expressions.md#sizes-with-a-generic-parameter) fills in. See [implementation-gaps.md](../../../agent/implementation-gaps.md).

## Errors

| Error state in the specification | Reported by |
|---|---|
| Invalid fixed size, for a variable that is not a constant | `constant_evaluator`, `value_not_constant` |
| Default value is not constant | `check_names`, or `check_value` for a `variable_reference` without `constant_value` |
| Constant depends on itself | the expression parser, when `complete_constant` returns `false` |
| Variable has no value yet, in the initial value of a constant of a module | step 4, as for every other module-level statement |
