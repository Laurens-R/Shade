# Expressions

`expression_parser::parse` converts a range of tokens into one AST node. It works in three steps.

## 1. Declaration or assignment

This step is skipped for a sub-expression.

A statement that starts with `return` becomes a `return_statement`. Everything after the keyword is parsed as a sub-expression, and stored as its operand. It is an error outside a function, without a value in a function with a return type, and with a value in a function without one. The parser does not check whether every path of a function ends with `return`, or whether the value fits the return type.

A statement that starts with `exit` becomes an `exit_statement` in the same way, with the exit code as its operand, if there is one. It is allowed in every function and in a module-level statement. As the update of a `for`, it is an error, as `return` is. Whether the code can be converted to an `i32` belongs to the checks of complete code.

For every other statement, the parser searches the statement for an assignment operator, outside brackets, and checks whether it starts with a type or `var`. The operators are `=`, `:=`, `<-` and the [compound](../../language/expressions.md#assignment-operators) ones, such as `+=`. All of them follow the same path:

| The statement | Meaning |
|---|---|
| starts with a type and a name | A declaration: the variable is added to the function or module. The initial value is optional. |
| starts with `var` and a name | A declaration of which the type [follows from the value](#inferred-types). The initial value is required. |
| has an assignment operator, but does not start with a type or `var`, and a name | An assignment to an existing variable or field; an error if it does not exist |
| has neither | An ordinary expression |
| has more than one assignment operator | An error. An `=` inside an initializer list belongs to that list, and does not count. |

If there is an assignment operator, a node for the variable and a node for the operator are placed at the start of the list of step 2. Parsing continues after the operator.

The name in a declaration, and the token after it, are checked by `typed_declaration_parser::check_name`. Fields and parameters use the same check, so a wrong declaration gives the same error everywhere. After the name, a variable or field can have `=`, `:=` or `<-`, and a parameter `=` or `:=`. A compound operator is an error in every declaration, because there is no value yet that it could change. Only the value is parsed separately: it can be any expression for a variable, but only a [constant expression](type-expressions.md#constant-expressions) for a field or parameter.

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

r := a;       assignment ":="
              ├─ variable_reference "r"
              └─ variable_reference "a"
```

There is one node type for all assignment operators. `value` contains the operator, and tells a later step whether the value or the address of the target changes, or whether the value is moved.

A `variable_definition` without a child gives the variable its [zero value](../../language/variables.md#zero-value), every time the statement is executed. The only exception is the variable of a [`foreach`](bodies.md#foreach).

The variable already exists while its initial value is parsed, because it hides other variables with the same name there. It has no value yet, so using it there is an error. `declaration_end_token_index` of the variable tells where its declaration ends. A variable with an invalid type gives no second error.

### Checking the operator

After the value has been parsed, the parser asks the type checker two questions. They are the same for a declaration, a field, a parameter and an assignment to something that exists:

1. `check_target`: can this operator change the target? Not asked for a declaration.
2. `check_assignment`: does the operator fit the type of the target and the kind of value? See [Assignments](../type-checker.md#assignments).

If not, as in `ref i32 r = x;`, the error is logged at the operator, and the node is marked as invalid. A declared variable still exists, so using it gives no further errors. Whether the value itself fits, such as its type, belongs to the checks of complete code.

### Compound operators

`a += b` is one `assignment` node with the value `+=`. It is not replaced by `a = a + b`, because the target would then be executed twice: `items[next()] += 1` calls `next` once.

`get_assigned_operation` in `ops_and_actions` gives the calculation, such as `add` for `+=`. The type checker handles that like every other [operator](../type-checker.md#operators), with the target as its left operand:

- The right operand gets a `conversion` node if it needs another type.
- The type of the `assignment` node is that of the calculation. The target has no `conversion` node, because it is read and written. A later step converts its value to the type of the node, calculates, and converts the result back to the type of the target.
- That conversion must be possible automatically, as for the value of a `=`. `type_checker::get_conversion` is asked for it, with the `assignment` node as the value. An `i32` with `+=` and an `i64` is therefore an error at the operator, see Q344.

```text
i32 a;  f64 b;

a += b;       assignment "+="                  f64
              ├─ variable_reference "a"        i32
              └─ variable_reference "b"        f64
```

The `assignment` nodes of `=`, `:=` and `<-` have no type, because an assignment has no value.

### Inferred types

`var` is not a type, so `type_expression_parser` does not know it, and every other place where it is written gives an error. The expression parser handles it in this order:

1. The variable is added with an unknown type and `is_type_inferred`, so that its name already hides other variables. Using it in its own initial value is an error, as for every variable. This check must also be done while the type is unknown, unlike for a variable with a wrong type.
2. The value is parsed.
3. The type checker gives the type with `get_inferred_type`, from the operator and the value. The variable gets that type, after which its offset is calculated.
4. The operator is checked in the same way as for a written type.

If the type cannot be inferred, the error is logged at the value. The type of the variable remains unknown, so using it gives no further errors.

In a template, the type can depend on a generic parameter. It then remains unknown without an error, and is inferred again in each instance. For a variable of a module, see [Variables of a module](definitions.md#variables-of-a-module).

### Assignments inside an expression

An assignment operator in a sub-expression is an error. If it is a `<-` with a number after it, as in `if (x<-1)`, the message also tells to write a space for a comparison with a negative number. The only exception is a `<-` at the start of an [argument](#moved-arguments).

## 2. From tokens to a flat list of nodes

The parser goes through the tokens from left to right. For each token, the first case that applies is used:

1. **String literal**: a token of the kind `string` becomes a constant. The `"` tokens around it are skipped.
2. **Number or `bool`**: becomes a constant.
3. **`null`**: becomes a `null_value`. It is not a constant, because it has no type of its own.
4. **Operator**: becomes an operation.
5. **`++` or `--`**: after an operand, it takes that operand from the list and replaces it. Otherwise it is an operator before the operand that follows. See [Increment and decrement](#increment-and-decrement).
6. **`.`, `[` or `(` directly after an operand**: takes that operand from the list, and replaces it by the whole chain that starts there, see [Chains](chains.md#chains).
7. **`this`**: becomes a `this_reference`. It is an error outside a method.
8. **Name of a primitive type, `ptr` or an enum, with a `(` after it**: becomes an explicit conversion, see [Explicit conversions](#explicit-conversions). For an enum, the name is a path, and found as a type.
9. **`lengthof`, `byte_length` or `substring` with a `(` after it**: becomes a `length_of_statement`, `byte_length` or `substring`, see [Length](#length).
10. **`sizeof` with a `(` after it**: becomes a `sizeof_statement`, see [Size of a type](#size-of-a-type).
11. **`?`**: takes everything before it as its condition, see [Conditional expressions](#conditional-expressions).
12. **Variable**: becomes a reference to the variable that is found. A reference to a [constant](constants.md#using-a-constant) has its value in `constant_value`. A path that is not a variable, and of which the part before the last `::` is an enum, becomes an `enum_value` instead, see [Enum values](#enum-values).
13. **Function**: becomes a call. Each argument is parsed as a sub-expression, and can be [moved](#moved-arguments). If there are [several functions](definitions.md#functions-with-the-same-name) with the name, the type checker then chooses one. Without a `(` after it, the function itself is the value. The node then has `is_function_value`, and the type of the function instead of its return type. It is an error if there is more than one function, or if the function is generic and has no [written arguments](#written-generic-arguments).
14. **Name of another type, with a `(` after it**: creates a value, see [Creating a value](#creating-a-value).
15. **Name of a type, with a `[` after it**: creates an array, see [New arrays](#new-arrays). This includes the primitive types.
16. **`{`, or the name of a type with a `{` after it**: becomes an `initializer_list`, see [Initializer lists](#initializer-lists), or an `array_list`, see [Array lists](#array-lists).
17. **`new`**: becomes an `alloc` around the struct value after it, see [Objects with their own memory](#objects-with-their-own-memory).
18. **`(`**: the range up to the matching `)` is parsed as a sub-expression, which gives one node.
19. **`;`**: ends the expression.
20. Anything else is an error.

Before a `{` and after `new`, only a type makes sense. The name is then only looked up as a type, so `owned ref node node := new node(5);` is valid.

A name is looked up as a variable first, then as a generic parameter, and then as a function or struct. Of those two, the nearest one is used: `find_functions_by_relative_path` stops at a module that has a struct with the name.

A variable, function or struct of a module that is found can be private. Using its name outside that module is an error, see [Private declarations](definitions.md#private-declarations).

A variable of a module can be further away than another definition with the same name, which then hides it:

- `find_variable_by_relative_path` stops at a module that has a function or struct with the name.
- With a `(` after the name, a generic parameter and a method of the same struct come before the variables of modules.

### Moved arguments

An argument that starts with `<-`, as in `store(<- b)`, becomes a `move` node. The rest of the argument is parsed as a sub-expression, and stored as child 0:

```text
store(<- b)   function_call "store"
              └─ argument: move                owned ref node
                           └─ variable_reference "b"
```

The type of the node is the complete type of the value, with its modifiers. This is done where arguments are parsed, so it holds for every function, method, constructor and value with a function type. An explicit conversion such as `i32(<- a)` is not a call, so a `<-` is an error there. For `T(<- a)`, this is only known in an instance, so the error is given there if `T` is a primitive type.

### Explicit conversions

`parse_conversion` handles `i16(a)` and `ptr(a + 8)`. There must be exactly one value between the parentheses, which is parsed as a sub-expression. The type checker decides with `check_explicit_conversion` whether the conversion exists.

The result is a `conversion` node, the same as for an automatic conversion, but its `token` is the name of the type. An explicit conversion always gives a node, also if the type stays the same: the value inside it is then no longer a literal that can take another type. A literal inside it gets the target type itself if it fits, so that `f64(1 / 2)` is 0.5.

`ptr(...)` gives a type with only a `pointer_count` of 1, and `is_const` for the address of something constant, for which `type_expression::is_raw_address` is `true`.

For an enum, such as `color(1)`, the node has the enum as its type. Without a value, `color()` is a `zero_value`, see [Creating a value](#creating-a-value). If the value is [constant](../type-checker.md#literals-and-constants), `check_explicit_conversion` checks that a name has that value. Otherwise the generated code checks it, which the node does not need to mark: every `conversion` to an enum of a value that is not constant needs that check.

### Enum values

`color::red` becomes an `enum_value` node, with `red` as its `value` and the enum `color` as its type. The enum is found with `find_type_definition`, with the part before the last `::` as the path, after the path was not found as a variable. No other definition can have that path: a module or struct with the path of the enum is a [name conflict](enums.md#registering), and a field or method needs a struct.

- A name that is not in `enum_entries` gives "The enum `color` has no name `purple`." at the last name of the path. The node is then invalid.
- An enum that is private is checked with `check_declaration_access`, as for a struct in a type.
- If the entries of the enum are not known yet, `enum_parser::complete_entries` is called first. This only happens in the type of a field or in the value of another enum, see [Names and values](enums.md#names-and-values).
- The name of an enum without `::` and a name after it is a type, and not a value. Using it as a value is the same error as for a struct.
- The node is a [constant](../type-checker.md#literals-and-constants), but not a literal: it never takes another type.

### Length

`parse_length` handles `lengthof(items)`. As for an explicit conversion, there must be exactly one value between the parentheses, which is parsed as a sub-expression, and a `<-` is an error there:

```text
lengthof(items)   length_of_statement "lengthof"    u64
                  └─ variable_reference "items"     i32[]
```

- The type is always `u64`, also in a template and for a fixed array. The type checker only decides with [`check_length`](../type-checker.md#length) whether the value has a length. An error is logged at the first token of the value.
- `lengthof` is a keyword, so a variable or function cannot hide it. Without a `(` after it, it is an unexpected token.
- It is not a constant, also if the value is a fixed array: `i32[n][lengthof(row)]` is an `i32[][]`. The [specification](../../language/types/arrays.md#arrays) only allows literals, `sizeof` and `const` variables in a size that is known during compilation.
- The value is always calculated, also if its type already gives the length. A later step can leave that out if it makes no difference.

`parse_length` also handles `byte_length(s)`, with the same rules and [`check_byte_length`](../type-checker.md#length). `parse_substring` handles `substring(s, start, count)`. It needs exactly three values, and gives a `string`. A character literal for the start or count becomes an `i64`.

### Increment and decrement

Both operators give an `increment` node with the operator as its `value`. Child 0 is what changes, and `is_postfix` tells whether the operator comes after it:

```text
-i++          operation "-"                        i32
              └─ increment "++" (postfix)          i32
                 └─ variable_reference "i"         i32
```

- After an operand, `parse_nodes` replaces that operand by the complete node, as for a [chain](chains.md). The postfix form therefore binds more tightly than every operator, and a chain before it is a part of the operand: `p.x++` changes `x`.
- In every other place, the node goes into the list without a child, as a unary operator. [Step 3](#3-from-a-flat-list-to-a-tree) gives it its operand.
- The type checker decides with [`get_increment_type`](../type-checker.md#increment-and-decrement) whether the operand can change, and gives the type of the node. An error is logged at the operator.
- It is not replaced by an assignment such as `i += 1`: that has no value, and the node contains the operand only once, so `items[next()]++` calls `next` once.
- It is never a constant, and a `++` in a constant expression is an error.
- Parentheses leave no trace in the tree, so `(i)++` is the same as `i++`.

### Size of a type

`parse_sizeof` handles `sizeof(point)` and `sizeof(p)`. The parentheses are handled in the same way as for [`lengthof`](#length). What is between them is the first of these that applies:

| Between the parentheses | Meaning |
|---|---|
| starts with the name of a variable that is visible | an expression |
| is a complete type according to `type_expression_parser::find_end`, and its name is not that of a function | a type, parsed by [`type_expression_parser`](type-expressions.md#type-expressions) |
| anything else | an expression |

The result is a `sizeof_statement` of the type `u64`, with the type of which the size is asked in `measured_type`:

```text
sizeof(ref point)   sizeof_statement "sizeof"      u64
                    measured_type: ref point

sizeof(p.x)         sizeof_statement "sizeof"      u64
                    measured_type: i32
```

- The expression is parsed completely, so every error in it is reported. Its node is then left out, because it is not executed. `measured_type` is the answer of [`get_measured_type`](../type-checker.md#size-of-a-type).
- The node does not contain the size itself: `measured_type.get_size()` gives it. The type can depend on a generic parameter. The size is then only known in an instance.
- `i32[n]` is a complete type, so an `n` that is not constant gives the error of the type, and never a new array.
- If `measured_type` is not valid, the error has already been logged, and the node is marked as invalid.
- Between the parentheses, `name_scope::is_measured` is set. In the default value of a field, `find_variable` then also finds the fields of the struct, because only their types are used.
- In a constant expression, `name_scope::is_constant` is set by `constant_expression_parser`. A constant of a module can then be used before its declaration, see [Using a constant](constants.md#using-a-constant).
- In the type of a field, parameter, return value or module variable, the host is a `declaration_scope` with only the module and the generic parameters. Variables and functions are not looked up there, and an expression gives the error "Only a type can be used in this `sizeof`. The types of variables are not all known here, so an expression is not supported yet."

The node is a [constant](../type-checker.md#literals-and-constants), but not a literal.

### Conditional expressions

`parse_conditional` handles the `?`. Nothing binds less tightly than `? :`, so all nodes that are already in the list form the condition, except for the target and operator of an [assignment](#1-declaration-or-assignment), and everything after the `:` belongs to the second branch:

```text
a > b ? a : 0   conditional_expression "?"           i32
                ├─ argument: operation ">"           bool
                ├─ argument: variable_reference "a"  i32
                └─ argument: constant_value "0"      i32
```

1. The `:` is found outside brackets. Each other `?` before it needs a `:` of its own, so `a ? b ? c : d : e` has `b ? c : d` as its first branch. It is an error if there is no `:`.
2. `build_expression_tree` makes the condition from the list, and both branches are parsed as a sub-expression. `a ? b : c ? d : e` therefore has `c ? d : e` as its second branch, without a rule for associativity.
3. The condition gets the type `bool` in the same way as the operand of `!`.
4. A list in one branch gets its type from the other branch, if that has one, see [Initializer lists](#initializer-lists).
5. The type checker gives the type of the result with [`get_conditional_type`](../type-checker.md#conditional-expressions). If that is a value, a branch with another type gets a `conversion` node, or the literals in it get the type. If it is a reference, the branches stay as they are.

If neither branch has a type of its own, the node has none either. It then behaves like its branches: two `null`s are used as `null`, and anything else as a list without a name. `apply_expected_type` passes the type of the place to the lists in both branches, and then repeats step 5.

### Creating a value

The name of a type with `(…)` after it creates a value. `parse_conversion` handles the primitive types and enums, and `parse_new_value` every other type, such as `file("a.txt")`, `m::point()`, `box<i32>(5)` and `T(5)`. The result depends on the type:

| Type | Without values | With values |
|---|---|---|
| struct with constructors | `function_call` to a constructor | `function_call` to a constructor |
| struct without constructors | `zero_value` | an error |
| generic parameter, in a template | `zero_value` | `function_call` without a function |
| enum | `zero_value`: the first name | `conversion` |
| primitive type, as the argument of an instance | `zero_value` | `conversion` |
| every other type, as the argument of an instance | `zero_value` | an error |

The `function_call` has the name of the struct as its `value`, the constructor in `related_function_definition`, and the struct as its type. The type checker chooses the constructor with `choose_constructor`. If the arguments of a generic struct are not written, it derives them as well, after which the parser creates the [instance](struct-instances.md).

### Zero values

A `zero_value` node has no children: its type says everything. In an instance, `T()` gets the type of the argument, including its modifiers. The zero value of a `ref point` is therefore null.

A zero value can need constructors: for the fields of a struct, or for the elements of an array. This also holds for a `variable_definition` without a child. These calls are not in the AST: a later step finds the constructors with `get_zero_value_constructors` of the type checker. The parser asks the same question, to report a type without a zero value, and to mark the constructors of an instance as used.

### Constructors of structs with the same name

If the generic arguments are not written, several [structs with the same name](definitions.md#structs-with-the-same-name) can be meant:

1. `find_type_definitions` gives the structs. If there is one, nothing changes.
2. The arguments, or the values in the list, are parsed.
3. For `result(5)`, the type checker chooses with `choose_constructor` from the constructors of all these structs. For a list, it chooses the struct with [`choose_list_struct`](../type-checker.md#choosing-a-struct).
4. From then on, everything is done as for the only struct with the name, including the check whether it is private.

`result()` without values is always the struct without generic parameters, because nothing can be derived.

### Initializer lists

`parse_list` handles `point { x = 1, y = 2 }` and `{ x = 1, y = 2 }`. The content is divided at each `,` in the same way as the arguments of a call. Each part is the name of a field, one of `=`, `:=` and `<-`, and a value that is parsed as a sub-expression:

```text
point { x = 1 }     initializer_list "point"            point
                    └─ argument: assignment "="
                                 ├─ variable_reference "x"    i32
                                 └─ constant_value "1"
```

`apply_list` then fills in what depends on the struct, in this order:

1. The type checker checks the names with [`check_list_fields`](../type-checker.md#initializer-lists).
2. If the arguments of a generic struct are not written, the type checker derives them with `derive_list_arguments`, after which the parser creates the [instance](struct-instances.md).
3. Each field gets its type. A private field outside its struct is an error, and the operator is checked as in a [declaration](#checking-the-operator).

Whether a value fits the type of its field belongs to the checks of complete code, as for every other value.

A list without a name has no type when it is parsed. Its node then has an empty `value`, and no type. `apply_expected_type` does the steps above as soon as the place where the list is used determines the type:

| Place | Type |
|---|---|
| initial value, or the value of an assignment | that of the variable, field or element |
| argument | that of the parameter, after the function or constructor has been chosen |
| `return` | the return type of the function |
| `exit` | an `i32` |
| field in another list | that of the field |
| element in an array list | that of the element |
| after the `in` of a [`foreach`](bodies.md#foreach) | a dynamic array with the type of the variable, without its modifiers |

- Modifiers of that type play no part: for a `const ref point`, the list is a `point`.
- If that type is unknown, because it depends on a generic parameter or has an error, the list stays without a type, and there is no error.
- Every other place does not determine the type, such as an operand, a condition, an index, a statement of its own, the value of a `var`, and a `foreach` with a `var`. The type checker then gives the `reason` `list_without_type`.
- In a template, `T { x = 1 }` gives a node with the type `T`, of which the fields have no type. The fields are checked in the instance.

### Array lists

A list without a name is the content of an array if its first part contains no assignment operator, or starts with a `<-`. `parse_list` then gives an `array_list`, of which every part is a value that is parsed as an argument of a call, so that it can start with `<-`:

```text
i32[3] a = { 1, 2, x }      array_list                  i32[3]
                            ├─ argument: constant_value "1"
                            ├─ argument: constant_value "2"
                            └─ argument: variable_reference "x"
```

An `array_list` has no type when it is parsed, and its `value` is always empty. `apply_expected_type` gives it one in the same places as an [initializer list without a name](#initializer-lists). `apply_array_list` then does the following:

1. The type checker checks the type and the number of elements with [`check_list_elements`](../type-checker.md#array-lists). An element that [`is_new_owned_value`](../type-checker.md#array-lists) counts as moved, because there is no variable that has to be marked with `<-`.
2. Each element that is a list without a type gets the type of the elements. Lists can therefore contain each other, as in `{ { 1, 2 }, { 3, 4 } }` and `{ { x = 1 }, { x = 2 } }`.
3. Each element is checked as an argument for a parameter with the type of the elements. An `owned ref` element therefore needs `new`, `null` or a `<-`, and a plain element cannot be a `new`.

- `{ }` is an `initializer_list` when it is parsed. It becomes an `array_list` if the type is an array.
- If nothing determines the type, the type checker gives the `reason` `elements_without_type`.
- Whether an element can be converted to the type of the elements belongs to the checks of complete code, as for every other value.

### New arrays

`parse_new_array` handles `i32[n]`, `m::point[5]`, `box<i32>[n]` and `T[n]`. Every `[…]` directly after the type contains a size, which is parsed as a sub-expression, and only the first one is required:

```text
i32[n][m]     array_alloc "i32"                     i32[][]
              ├─ argument: variable_reference "n"
              └─ argument: variable_reference "m"

i32[n][][4]   array_alloc "i32"                     i32[][][4]
              └─ argument: variable_reference "n"
```

The first size gives a `[]` in the type of the node. After it, a size of which the value is known gives a `[4]`, and every other size or an empty `[]` gives a `[]`. The arguments are the sizes before the first empty `[]`. What follows it is only stored in the type, and a size of which the value is not known is an error there.

- The normal order for looking up a name decides between an index and a new array: `items[n]` is an index if `items` is a variable.
- The node contains each size once, so it is also calculated once, however many rows there are.
- The type checker checks every size with [`check_array_size`](../type-checker.md#new-arrays). An error is logged at the size.
- The elements get their [zero value](#zero-values). The parser asks `get_zero_value_constructors` for the type before the first `[`, and an error is logged at that type. This is not needed if there is an empty `[]`, because those elements are null. The calls are not in the AST, the same as for a `zero_value`.
- It is an error if the first brackets are empty.
- It can be a [default value](definitions.md#default-values-with-a-list).
- The modifiers of the elements can come before the type, as in `owned ref node[n]`. The new array is always an `owned` one, also if its elements are not.
- A `.` or `(` after the last size starts a [chain](chains.md), in which both are an error for an array. `(i32[n])[4]` is an index, because the new array is a sub-expression there.
- `new i32[n]` is an error, see [Objects with their own memory](#objects-with-their-own-memory).

### Objects with their own memory

`parse_allocation` handles `new`. What follows is parsed in the same way as without `new`, and becomes the child of an `alloc` node:

```text
new node(5)         alloc "new"                         owned ref node
                    └─ function_call "node"             node
                       └─ argument: constant_value "5"
```

- The type of the node is an `owned ref` to the type of the child. It is unknown if that of the child is, also for `new { x = 1 }` until the list gets its type.
- It is an error if the type after `new` is not a struct, or if no `(` or `{` follows it. A list with the elements of an array is an error too, and so is `new { }` for an array. For `new T(5)`, this is only known in an instance.
- The `alloc` is the first value of a [chain](chains.md#chains), so `new node(5).value` uses the new object, and not `new` for the member.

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
- A unary operator takes one operand, and all other operators take two. A `++` or `--` before its operand has the same level as the other unary operators, and stores the operand as child 0. `return` and `exit` are not part of the list, because each takes the whole expression after it, see [step 1](#1-declaration-or-assignment).
- The conditional expression `? :` is not an operator in this algorithm. It takes the condition from the list, and both branches are complete expressions, see [Conditional expressions](#conditional-expressions). Operators around it therefore do not affect the branches.
- As soon as an operator has its operands, the [type checker](../type-checker.md#operators) gives its type. Operands that need another type get a `conversion` node around them.
- An expression of one node, such as `5` or `x`, is already a tree, so it is returned at once.
- Nodes are large, so they stay in the flat list until they become an operand. The algorithm orders their positions in the list.
- An operand that already has the right type is not touched. `value_converter::has_type` tells whether that is the case.
- Exactly one node must remain. If there are more, an operator or `,` is missing, as in `1 2`, and this is logged as an error.

`10 * 20 / 12` becomes the following tree. The operators have the same level, so they are grouped from left to right:

```text
operation "/"
├─ operation "*"
│  ├─ constant_value "10"
│  └─ constant_value "20"
└─ constant_value "12"
```
