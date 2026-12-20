# Expressions

`expression_parser::parse` converts a range of tokens into one AST node. It works in three steps.

## 1. Declaration or assignment

This step is skipped for a sub-expression.

A statement that starts with `return` becomes a `return_statement`. Everything after the keyword is parsed as a sub-expression, and stored as its operand. It is an error outside a function, without a value in a function with a return type, and with a value in a function without one. The parser does not check whether every path of a function ends with `return`, or whether the value fits the return type.

For every other statement, the parser searches the statement for an assignment operator, and checks whether it starts with a type:

| The statement | Meaning |
|---|---|
| starts with a type and a name | A declaration: the variable is added to the function or module. The initial value is optional. |
| has an assignment operator, but does not start with a type and a name | An assignment to an existing variable or field; an error if it does not exist |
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

A `variable_definition` without a child gives the variable its [zero value](../../language/variables.md#zero-value), every time the statement is executed.

## 2. From tokens to a flat list of nodes

The parser goes through the tokens from left to right. For each token, the first case that applies is used:

1. **String literal**: a token of the kind `string` becomes a constant. The `"` tokens around it are skipped.
2. **Number or `bool`**: becomes a constant.
3. **`null`**: becomes a `null_value`. It is not a constant, because it has no type of its own.
4. **Operator**: becomes an operation.
5. **`.`, `[` or `(` directly after an operand**: takes that operand from the list, and replaces it by the whole chain that starts there, see [Chains](chains.md#chains).
6. **`this`**: becomes a `this_reference`. It is an error outside a method.
7. **Name of a primitive type, or `ptr`, with a `(` after it**: becomes an explicit conversion, see [Explicit conversions](#explicit-conversions).
8. **Variable**: becomes a reference to the variable that is found.
9. **Function**: becomes a call. Each argument is parsed as a sub-expression. If there are [several functions](definitions.md#functions-with-the-same-name) with the name, the type checker then chooses one. Without a `(` after it, the function itself is the value. The node then has `is_function_value`, and the type of the function instead of its return type. It is an error if there is more than one function, or if the function is generic and has no [written arguments](#written-generic-arguments).
10. **Name of another type, with `()` after it**: becomes a `zero_value`, see [Zero values](#zero-values).
11. **`(`**: the range up to the matching `)` is parsed as a sub-expression, which gives one node.
12. **`;`**: ends the expression.
13. Anything else is an error.

A name is looked up as a variable first, then as a generic parameter, and then as a function or struct. Of those two, the nearest one is used: `find_functions_by_relative_path` stops at a module that has a struct with the name.

### Explicit conversions

`parse_conversion` handles `i16(a)` and `ptr(a + 8)`. There must be exactly one value between the parentheses, which is parsed as a sub-expression. The type checker decides with `check_explicit_conversion` whether the conversion exists.

The result is a `conversion` node, the same as for an automatic conversion, but its `token` is the name of the type. An explicit conversion always gives a node, also if the type stays the same: the value inside it is then no longer a literal that can take another type. A literal inside it gets the target type itself if it fits, so that `f64(1 / 2)` is 0.5.

`ptr(...)` gives a type with only the modifier `is_ptr`, for which `type_expression::is_raw_address` is `true`.

### Zero values

The name of a type with `()` after it, such as `i32()`, `T()`, `m::point()` and `box<i32>()`, becomes a `zero_value` node. It has no children: its type says everything. A conversion to a primitive type and its zero value start in the same way, so `parse_conversion` handles both. `parse_zero_value` handles every other type, with `type_expression_parser`.

In an instance, `T()` gets the type of the argument, including its modifiers. The zero value of a `ref point` is therefore null.

### Written generic arguments

A `<` after the name of a function or method can start generic arguments, as in `max<u8>(1, 2)`, `twice<i32>` and `a.map<string>(f)`. [Shift operators and generics](../../language/lexical-structure.md#shift-operators-and-generics) defines when it does. `type_expression_parser::find_end` finds the end of each type without looking up names, so the choice does not depend on their meaning.

- The arguments are parsed with `type_expression_parser`, with the generic parameters that are visible in the body.
- A `,` between generic arguments does not divide the arguments of a call: `f(max<u8, i8>(a, b), c)` has two arguments. In `f(a < b, c > d)`, it does.
- The target of an assignment can contain generic arguments as well, as in `get<i32>().x = 1`.
- Generic arguments after a function that is not generic are an error, and so is the wrong number of them.
- After a variable or field they are an error too, because the meaning of the name plays no part. A comparison then needs parentheses.
- `<>` is recognized as an empty list, so that the error can tell to leave out the brackets.

The lexer produces `<<` and `>>` as two separate tokens. Combining them is the task of this step, see [Shift operators and generics](../../language/lexical-structure.md#shift-operators-and-generics).

## 3. From a flat list to a tree

`build_expression_tree` uses the shunting yard algorithm. It first puts the nodes in postfix order, in which an operator comes after its operands. It then builds the tree by combining each operator with the operands before it.

- The levels and the associativity come from the [precedence table](../../language/expressions.md#precedence) in the language specification. `get_precedence` and `is_right_associative` must match it.
- A unary operator takes one operand, and all other operators take two. `return` is not part of the list, because it takes the whole expression after it, see [step 1](#1-declaration-or-assignment).
- The conditional expression `? :` takes only its condition from the list. Both branches are complete expressions, which are parsed at the `?` and stored as arguments of the `conditional_expression` node. Operators around the conditional expression therefore do not affect the branches.
- As soon as an operator has its operands, the [type checker](../type-checker.md#operators) gives its type. Operands that need another type get a `conversion` node around them.
- Exactly one node must remain. If there are more, an operator or `,` is missing, as in `1 2`, and this is logged as an error.

`10 * 20 / 12` becomes the following tree. The operators have the same level, so they are grouped from left to right:

```text
operation "/"
├─ operation "*"
│  ├─ constant_value "10"
│  └─ constant_value "20"
└─ constant_value "12"
```
