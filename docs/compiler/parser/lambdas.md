# Lambdas

A [lambda](../../language/functions.md#functions-as-values) is a value in an expression, with a body of its own. The parser turns it into a [generated struct](../generated-definitions.md) with one method, and a node that creates a value of that struct. How that value is stored is described in [Function values](../function-values.md).

```shade
func adder(i32 n) -> owned ref func(i32) -> i32 {
    return [n](i32 x) -> i32 { return x + n; };
}
```

```text
struct <lambda 2:12 of adder>
├─ field   <release>    ptr
├─ field   n            i32
└─ method  <call>       (i32 x) -> i32      (return (+ x n))

in the body of adder:
return
└─ lambda                                   owned ref func(i32) -> i32
   └─ argument: assignment "="              the field n, the parameter n
```

## Recognising a lambda

`expression_parser::parse_nodes` checks for a lambda where a value is expected, so not directly after another value:

| Token | Lambda if |
|---|---|
| `[` or `[]` | always: no other value starts with it |
| `(` | the token after the matching `)` is `->` or `{` |

A `(` in every other case is a group. The conditions of an `if` or loop cannot be confused with a lambda, because the expression parser only receives the part between their parentheses.

The rule `lambdas` in `parse_methods` captures the parts:

```text
[ `[]` | `[…]` ] `(…)` [ `->` type ] `{…}`
```

If the rule does not match, for example because the body is missing after `->`, the error is "Expected a lambda. Check for a missing `)` or body.".

`lambda_parser::parse` handles everything below. It returns the node and the first token after the `}`. What follows is an ordinary [chain](chains.md), so a lambda can be called immediately.

## Code map of the body

Pass 1 captures a statement as a whole, including the body of a lambda in it. The body gets its own code map when the lambda is parsed: `range_scanner::scan_body` maps the tokens between the braces with the same rules as every other body, and gives the list that `body_parser::parse_body` needs.

Pass 1 does not do this itself, because a lambda can be at any depth in every part of the code that contains an expression, and only the expression parser knows where a value is expected. An error in the code map of the body is still reported once: every expression is parsed once, and the body of an instance is not parsed if its template has an error.

## Steps

1. **Create** the struct with `definition_builder::create_struct`. The surrounding function is the host of the expression, and empty in a module-level statement. The position is that of the first token of the lambda.
2. **Add the release address**, a `ptr` without a type, as the first field.
3. **Parse the capture list**, if there is one, and add a field for each captured variable. See [Capture list](#capture-list).
4. **Parse the signature** with the functions that `function_parser` uses for every other function, and add the method. If the capture list or the signature has an error, the body is not parsed: its errors could only be a result of the first one.
5. **Parse the body** with `body_parser::parse_body`, with the method as the host. `is_in_loop` is `false`, so a `break` cannot stop a loop around the lambda. Fields are added when the body uses a variable, see [Captured variables](#captured-variables).
6. **Complete** the struct with `definition_builder::complete`. With a capture list, this is done before step 5: nothing can be added after it, and `are_fields_known` tells `capture` that there is a list.
7. **Create the node**, see [AST](#ast).

An error in any step makes the node invalid. The struct, and the method if it was added, stay registered, and take over the mark of the surrounding code, see [Errors](../generated-definitions.md#errors).

The names `<release>` and `<call>` cannot be written in the source, so they never conflict with a captured variable or field, and cannot be found from the body.

### Signature

Each parameter is a type and a name. A default value is an error: "A parameter of a lambda cannot have a default value.". The name cannot be that of another parameter, of a name in the capture list, or of a [visible variable](#names-that-are-in-use) around the lambda.

Without `->`, the lambda returns nothing. The return type is never derived from the body.

## Names in the body

A name is looked up in this order. The first match is used:

1. The variables, parameters and fields of the lambda itself. The fields are what has been captured so far, including everything in the capture list.
2. The variables and parameters of the surrounding function. If that is a lambda too, its fields and its own surroundings follow. In a block of a module-level statement: the variables of that block.
3. The fields of the struct that the lambda is in, and for a call, its methods.
4. Everything that is found in every other function: generic parameters, and the variables, functions and types of the modules.

Steps 2 and 3 are new in `expression_parser::find_variable` and `find_functions`. Looking up a name never changes anything. `found_variable` tells that the variable is in the surroundings, and only the code that creates a node for it captures it.

A variable of the surrounding function has the same rules as there: it must be visible, and must have its value already. `ref func() f := () { f(); };` is therefore an error, because `f` has no value yet at that point.

### Names that are in use

`expression_parser::is_name_in_use` also checks step 2. A parameter or local variable of a lambda with the name of a visible variable or parameter around it is an error, the same as in a nested block. The capture list makes no difference. A field, or a variable of a module, can be hidden as in every other function.

## Captured variables

The first use of a variable from step 2 captures it. `lambda_parser::capture` then does this:

1. If the lambda has a capture list, the variable is not in it, because step 1 would have found it. This is an error: "`a` is not in the capture list.".
2. If the surrounding function is a lambda too, and the variable is not one of its own, that lambda captures it first. This repeats for each level. Each lambda therefore only refers to its direct surroundings.
3. The type of the field is determined, see below, and the field is added with the name of the variable.

The node in the body is a `variable_reference` with the type of the field. Every later use finds the field in step 1.

These are not captured, and can also be used with a capture list that does not contain them:

| Use | Node |
|---|---|
| A local [constant](constants.md) | A `variable_reference` to the constant itself, with its `constant_value`. It remains a constant, so it can be the size of an array. Its `variable` is empty, because the lambda can have a variable of its own with the same index. |
| A variable, a field or `this`, of which only the type is used in a [`sizeof`](expressions.md#size-of-a-type) | A node in the `sizeof`, which is never executed |

### Types of the fields

`type_checker::get_captured_type` gives the type of a field:

| Capture | Variable | Type of the field |
|---|---|---|
| `ref a`, or no list | every type except `ptr` and `T[n]` | the same as for `var x := a;`, see [Inferred types](../type-checker.md#inferred-types). A `const` or `const ref` gives a `const ref`, and an `owned ref` gives a `ref`. |
| no list | `ptr T`, `const ptr T` | the type itself |
| `ref a` | `ptr T`, `const ptr T` | an error |
| `a` | `owned ref func(...)`, `owned T[]` | an error |
| `ref a`, or no list | `T[n]` | the type itself with `is_ref`, see [Arrays](type-expressions.md#arrays) |
| `a` | `T[]` | the type itself |
| `a` | every other type | the same as for `var x = a;`. For a `ptr` and a `ref func(...)`, the type itself. |

- If the variable is not a `ref` or `ptr` itself, but its field is, `variable_definition::refers_to_plain_variable` is set. `type_checker::check_target` then gives an error for `:=` and `<-`: "The address of a `i32` cannot change. Use `=` to change the value.". A lambda in a lambda takes over the value from the field that it captures.
- If the type of the variable is unknown, because of an error or because it depends on a generic parameter, the type of the field is unknown as well. This gives no other error.
- Whether a value can be copied belongs to the checks of complete code, as for every other `=`.

### Capture list

The names are divided at each `,`. Each part is `a`, `ref a` or `ref this`. A name is looked up in the surroundings of the lambda: first in step 2 of the [lookup](#names-in-the-body), then as a field in step 3, and then as a variable of a module. If the surrounding function is a lambda too, that one captures a variable or `this` first, as for a use in the body.

These are checked in this order:

| Problem | Message |
|---|---|
| It starts with `<-` | "A variable cannot be moved into a lambda." |
| It is `this` without `ref` | "`this` can only be captured by reference. Write `ref this`." |
| The part is empty, or contains anything other than a name with or without `ref` | "Expected the name of a variable, with or without `ref`." |
| The name is already in the list | "`a` is captured twice." |
| No variable or field is found | "`a` is not a variable, parameter or field that can be used around this lambda." |
| It is a constant | "`a` is a constant, so it can be used without capturing it." |
| It is a variable of a module with `ref` | "`a` is a variable of a module, so it can be used directly. Only a copy can be captured." |
| It is a `ptr` with `ref` | "`a` is a `ptr`, so it can only be captured as a copy." |
| It is an `owned ref func` without `ref` | "`a` owns a lambda, which cannot be copied. Write `ref a`." |
| It is an `owned T[]` without `ref` | "`a` owns an array, which cannot be copied. Write `ref a`." |

A variable of a module also has the normal checks for `private`, and for a use before it has its value. In the body, the name of a captured field or module variable gives a `variable_reference` to the field of the lambda, because step 1 finds it. `this.total` does not use that field, and needs `ref this`.

### `this`

`this` in a lambda is the object of the innermost surrounding function that is in the source. If that is not a method, constructor or destructor, `this` is an error, as in every other function.

It is captured as a field with the name `this`, which is a keyword and therefore cannot conflict. Its type is `this_type` of that function. For nested lambdas, each level captures it, as for a variable. It is not captured in a `sizeof`.

| In the body | Node |
|---|---|
| `this` | `this_reference` with the type of the field. It never means the struct of the lambda. |
| `total`, a field from step 3 that is not in the capture list | `member_access` with a `this_reference` as its child, the same as for `this.total` |
| `add(1)`, a method from step 3 | `function_call` with a `this_reference` as its child, the same as for `this.add(1)` |

If a capture list does not contain `ref this`, all three are errors: "`this` is not in the capture list. Add `ref this`.".

## AST

The new node type is `lambda`:

| Part | Contents |
|---|---|
| arguments | An `assignment` for each captured variable, in the order of the fields, as in an `initializer_list`. Child 0 is a `variable_reference` with the name and type of the field, and child 1 is the value in the surrounding code: a `variable_reference`, a `this_reference`, or a `member_access` for a field of the struct around it. |
| children | none |
| `related_function_definition` | the method `<call>`. Its `related_type` is the struct. |
| `related_type_expression` | the function type from `function_definition::get_type` |

- The operator of the assignment is `:=` for a reference and for the address in a `ptr`, and `=` for a copy.
- The release address is not in the arguments: it is only known when code is generated.
- In a nested lambda, child 1 refers to what the lambda around it has captured.

### Owner

A lambda has the type `ref func(...)`, and exists until the end of its block. If the place where it is used has the type `owned ref func(...)`, the node gets that type instead, and the object has its own memory. `apply_expected_type` does this, as it gives a type to an [initializer list](expressions.md#initializer-lists).

In the type checker, a lambda follows the rules of a function that is used as a value, with one addition: it counts as a new object for an `owned ref func`. It can therefore be used after `:=` and `<-` in a declaration or assignment, as a field or argument, and after `return`. A function with a name cannot, because nothing would be owned. `var f := () { };` gives a `ref func()`.

`can_convert` compares the function type exactly, without the ownership. When a [function is chosen](../type-checker.md#choosing-a-function), a lambda therefore fits both a `ref func` and an `owned ref func` parameter. If both exist, the call is ambiguous.

## Generic code

A lambda in a generic function needs nothing special, see [Generic code](../generated-definitions.md#generic-code): it is parsed with the placeholders for the template, and again for every instance. A lambda cannot have generic parameters of its own.

Its type is known before the function that it is passed to is chosen, so `map(items, (i32 x) -> string { ... })` derives `U` from its return type.

## Where a lambda cannot be used

A lambda is not a constant expression, so it is an error in a default value, the value of an enum name, the size in a type and the argument of an attribute. `constant_expression_parser` reports it as every other expression that is not constant, also in a `sizeof`, and does not create a struct for it.

## Changes to existing code

| Code | Change |
|---|---|
| `lambda_parser` in `compiler/frontend/parser/parsing` | New: the steps, the capture list, and `capture` |
| `parse_methods`, `range_keys` | The rule `lambdas`, with its keys |
| `range_scanner` | `scan_body` |
| `function_parser` | The functions for parameters and the return type can be used for a signature without a construct in the code map |
| `expression_parser` | Recognises a lambda, and looks up names in the surroundings |
| `type_checker` | `get_captured_type`, and a lambda as a new object |
| `ast_node_types` | `lambda` |

## Tests

`tests/parser/lambda_tests.cpp` checks the AST, the generated struct and the exact messages:

- With and without a capture list, parameters and a return type, and the difference with a group and an array.
- Every row in the tables for the types of the fields and the capture list.
- Names: the order of the lookup, names that are in use, constants and `sizeof`.
- `this`: written, and through the name of a field or method, also if it is private.
- Fields and variables of a module in a capture list, also together with `ref this`.
- A lambda that is called immediately.
- Nested lambdas that use a variable or `this` from more than one level away.
- Module-level statements, inside and outside a block.
- Bodies with their own `if`, loops and `return`, and a `break` for a loop around the lambda.
- Ownership in a declaration, assignment, field, argument and `return`.
- Generic functions and methods, and deriving a generic argument from a lambda.
- Errors in the signature and body: reported once, and with the right marks.

`tests/parser/code_map_tests.cpp` tests `scan_body`, and `tests/meta/type_checker_tests.cpp` tests `get_captured_type`.
