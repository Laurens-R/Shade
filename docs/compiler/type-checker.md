# Type checker

The type checker is the only place in the compiler that contains type rules. It is the class `type_checker` in `compiler/frontend/meta`. The parser asks it, and has no type rules of its own.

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
| `get_element_type` | Which type does `a[i]` have? | [Arrays](../language/types/arrays.md#arrays), [Strings](../language/types/primitive-types.md#strings), [Index on a pointer](../language/types/references.md#index-on-a-pointer) |
| `check_index` | Is an index an integer, and valid if its value is known? | [Using an array](../language/types/arrays.md#using-an-array) |
| `get_call_type` | Can this value be called, and which type does that give? | [Chains](../language/expressions.md#chains) |
| `can_access_private` | Can a private member be used in this function? | [Visibility](../language/modules.md#visibility) |
| `check_declaration_access` | Can the name of a struct, function or variable of a module be used in the code of this module? | [Visibility](../language/modules.md#visibility) |
| `can_be_constant_type` | Can a variable with this type be a constant? | [Constants](../language/variables.md#constants) |
| `check_assignment` | Does this operator fit the type of the target and the kind of value, in a declaration or an assignment? | [Assigning to references](../language/types/references.md#assigning-to-references), [Moving](../language/types/references.md#moving) |
| `changes_variable` | Does this operator give the variable or field itself a new value, and not only the value that it refers to? | [Assigning to references](../language/types/references.md#assigning-to-references) |
| `check_target` | Can this operator change the target? | [Assignment](../language/variables.md#assignment), [Modifiers](../language/types/type-expressions.md#modifiers) |
| `get_inferred_type` | Which type does a variable get that is declared with `var`? | [Inferred types](../language/types/type-expressions.md#inferred-types) |
| `has_valid_modifiers` | Is this combination of modifiers allowed? | [Modifiers](../language/types/type-expressions.md#modifiers) |
| `check_modifiers` | The same, but with `pointer_to_string` for a `ptr string` | [Modifiers](../language/types/type-expressions.md#modifiers) |
| `get_converted_type` | Which type does an explicit conversion give? Only `ptr(...)` can add a `const`. | [The bare address of a string or array](../language/types/references.md#the-bare-address-of-a-string-or-array) |
| `combine_modifiers` | Which type is `ref T` if `T` is a `const point`? | [Combining modifiers](../language/generics/arguments.md#combining-modifiers) |
| `derive_generic_arguments` | What are the generic arguments for this call? | [Calling a generic function](../language/generics/calls.md#calling-a-generic-function) |
| `choose_function` | Which of the functions with this name is called, and with which generic arguments? | [Overloading](../language/functions.md#overloading), [Overloading of generic functions](../language/generics/calls.md#overloading) |
| `choose_constructor` | Which constructor creates this value, and what are the generic arguments of the struct? | [Constructors](../language/structs.md#constructors-and-destructors), [Creating a generic struct](../language/generics/creating-structs.md#creating-a-generic-struct) |
| `choose_list_struct` | Which of the structs with this name does an initializer list create? | [Structs with the same name](../language/generics/creating-structs.md#structs-with-the-same-name) |
| `check_attribute_type` | Does the value of this argument have the type that the attribute needs, without a conversion? | [Attributes](../language/attributes.md) |
| `check_external_type` | Can a C function have this parameter or return type? | [Exchanging values with C](../language/functions.md#exchanging-values-with-c) |
| `get_c_value_count` | For how many of the values for a C function does this type count? | [Exchanging values with C](../language/functions.md#exchanging-values-with-c) |
| `get_variable_argument_type` | Which type does C receive for an argument for `...`? | [Variable arguments](../language/functions.md#variable-arguments) |
| `check_list_fields` | Can an initializer list with these fields create this struct? | [Creating a struct value](../language/structs.md#creating-a-struct-value) |
| `check_list_elements` | Can a list with this number of elements create this array? | [Arrays](../language/types/arrays.md#arrays) |
| `check_array_size` | Can a new array have this size? | [Arrays](../language/types/arrays.md#arrays) |
| `check_length` | Can `lengthof` be used for this value? | [Arrays](../language/types/arrays.md#arrays) |
| `check_byte_length`, `check_substring`, `check_text_position` | Can `byte_length` or `substring` be used for this value, and can this value be the start or count of a `substring`? | [Strings](../language/types/primitive-types.md#strings) |
| `is_character_literal` | Is this a character literal that has not become a number or a text? | [Types of literals](../language/types/conversions.md#types-of-literals) |
| `is_character_of_text` | Is this the character `s[i]` of a string, which is a value and not a place? | [Strings](../language/types/primitive-types.md#strings) |
| `is_simd_element` | Is this an element `v[i]` of a SIMD value, which has no address? | [SIMD](../language/types/simd.md#elements) |
| `get_known_element_count` | How many elements does this fixed array or SIMD value have? | [SIMD](../language/types/simd.md#elements) |
| `is_array_calculation` | Is this a calculation with arrays, and not an ordinary array? | [SIMD](../language/types/simd.md#calculating-with-arrays) |
| `check_array_calculation_place` | The error for a calculation with arrays in a place where it is not allowed | [SIMD](../language/types/simd.md#calculating-with-arrays) |
| `get_calculated_element_count` | How many elements does this array or calculation with arrays give, if the types contain that? | [SIMD](../language/types/simd.md#calculating-with-arrays) |
| `contains_simd` | Is there a SIMD type somewhere in this type, so that the host and C cannot use it? | [SIMD](../language/types/simd.md) |
| `get_increment_type` | Can `++` or `--` change this value, and which type does that give? | [Increment and decrement](../language/expressions.md#increment-and-decrement) |
| `get_measured_type` | Of which type does `sizeof` give the size for this value? | [Size of a type](../language/expressions.md#size-of-a-type) |
| `get_conditional_type` | Which type does a `? :` with these branches have? | [Conditional expression](../language/expressions.md#conditional-expression) |
| `get_foreach_type` | Which type do the elements have that a `foreach` goes through? | [foreach](../language/statements.md#foreach) |
| `derive_list_arguments` | Which generic arguments does a struct get from an initializer list? | [Creating a generic struct](../language/generics/creating-structs.md#creating-a-generic-struct) |
| `get_zero_value_constructors` | Does this type have a zero value, and which constructors give it? | [Zero value](../language/variables.md#zero-value) |
| `choose_function_value` | Which function is meant if its name is used without a call, and with which generic arguments? | [Functions as values](../language/functions.md#functions-as-values), [Generic functions as values](../language/generics/calls.md#generic-functions-as-values) |
| `get_captured_type` | Which type does a captured variable have in a lambda? See [Types of the fields](parser/lambdas.md#types-of-the-fields). | [Capturing a reference](../language/functions.md#capturing-a-reference) |
| `get_passing_operation` | With which operator does an argument or element get its value? | [Passing arguments](../language/functions.md#passing-arguments) |
| `get_parameter_types` | Which types must the arguments of this call have? | [Passing arguments](../language/functions.md#passing-arguments) |
| `check_argument_count` | Does this call have the right number of arguments? | [Functions](../language/functions.md#errors) |
| `check_has_type`, `check_null` | Can `null` be used here, and with this operator? | [Null](../language/types/references.md#null) |
| `check_moved_value` | Can this value be moved to this target? | [Moving](../language/types/references.md#moving) |
| `check_zero_value_after_move` | Does this variable, field or element have a zero value to leave behind? | [Moving](../language/types/references.md#moving) |
| `check_new_object`, `check_returned_object`, `check_new_array` | Does this new object or array get an owner? | [Owned references](../language/types/references.md#errors), [Arrays](../language/types/arrays.md#arrays) |
| `check_owned_argument` | Is a value with an owner moved to a parameter that becomes the owner? | [Passing arguments](../language/functions.md#passing-arguments) |
| `check_reference` | Can this reference refer to this value? | [References](../language/types/references.md#errors) |
| `check_released_value` | Does a returned value still exist after the function? | [Using a released object](../language/structs.md#using-a-released-object) |
| `can_be_copied`, `check_copy`, `check_returned_value` | Can this value be copied, or returned? | [Copying and moving](../language/structs.md#copying-and-moving), [return](../language/statements.md#errors) |
| `get_conversion` | To which type must this value be converted for its target, if that is possible? | [Automatic conversions](../language/types/conversions.md#automatic-conversions) |
| `has_same_parameters` | Do two functions with the same name have the same parameter types, so that they cannot exist together? | [Name conflicts](../language/modules.md#name-conflicts) |

For [SIMD types](../language/types/simd.md), `type_checker` asks `simd_rules`, see [SIMD in the parser](parser/simd.md#type-rules).

One question can use another, so each rule has one implementation. Whether two types are the same is decided by [`has_same_name`](parser/type-expressions.md#comparing-types).

The type checker does not check complete code. Whether every path returns, whether a variable is used after it was moved, and whether a value fits in every place where it is used, belong to the [code analysis](code-analysis.md). That subsystem uses the type checker for its type rules.

The type checker keeps no state, and never changes an AST or a definition. It does not look up names, create instances or calculate sizes: those stay in `program_structure`, `type_definition` and `type_expression`.

## Input and results

A question about a value receives its `ast_node`, because some rules depend on what the value is: a literal takes another type more easily than a variable, and `null` has no type. Its type is read from `related_type_expression`. Operators are passed as `ops_and_actions`, from `compiler/frontend/lang`.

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

## Assignments

`check_assignment` receives the operator, the type of the target, the value, and whether it is a declaration. This is the only place with the rule that `=` works on the value, and `:=` on the address:

| Operator | Target is a plain value | Target is a `ref` or `ptr` | Target is an `owned ref` |
|---|---|---|---|
| `=` in a declaration | allowed | `needs_reference_operator` | `needs_move_operator` |
| `=` or a compound operator in an assignment | allowed | allowed | allowed |
| `:=` | `target_without_address` | allowed, except for `new` | only `null` or `new`, otherwise `needs_move_operator` |
| `<-` | the value must be plain | the value must be the same kind | the value must be an `owned ref` |

- The messages of `needs_reference_operator` and `needs_move_operator` tell which operator to use. For an `owned ref`, the message names both: `:=` for `null` and `new`, and `<-` for every other value.
- An `alloc` node needs an owner. `can_convert` also accepts it for a `ref`, because a parameter can borrow the object during the call. If the target is not an `owned ref`, or if an assignment uses `=`, the `reason` is `new_without_owner`.
- If both sides of `<-` are not the same kind, the `reason` is `move_between_kinds`. `null` has no kind, so it is allowed for every target that can be null. A `zero_value` node has the kind of its type.
- The type of a function is always a reference, so it needs `:=`.
- If the type of the value is unknown, only the rules that do not need it are checked.
- In a template, a target or value of which the type is a generic parameter gives `depends_on_generic`. The answer follows in the instance. `ref T x = v` is an error in the template itself, because every `T` gives a reference.

Only the operator is checked here. Everything about the value that does not depend on it belongs to the checks of complete code, see [Scope](#scope): whether its type can be converted, whether a `ref` can refer to it, whether `const` is missing, and whether it can be moved. See [Values and their targets](#values-and-their-targets).

### Targets

`check_target` receives the target, the operator, and the function that contains the assignment. That function is empty for a module-level statement:

| What changes | Operators | Not allowed | `reason` |
|---|---|---|---|
| the value | `=` and the compound operators | A value that no longer exists after the statement, such as the result of a call, unless it is a `ref` or `ptr` that is not `owned` | `released_target` |
| | | A function | `function_has_no_value` |
| the variable itself | `:=` and `<-` | The result of a call, also if it is a reference. `this`. | `fixed_address` |
| | | In a lambda, a variable that it refers to, and that is not a reference itself. See [Types of the fields](parser/lambdas.md#types-of-the-fields). | `target_without_address` |
| | | A field or element of a value that no longer exists after the statement | `released_target` |

A target that is `const` is not allowed, for any operator: the `reason` is `constant_target`. The target is `const` if its type is, or if it is a part of something that is `const`. What a reference refers to is not a part of the constant that contains it. If `s` is a `const` struct with a field `ref i32 r`, `s.r = 5` is therefore allowed, and `s.r := x` is not. This is the same rule as for an argument, in `is_constant_variable`. `is_part_of_this` divides `this` into parts in the same way, also through a `? :` that gives a reference. `is_stored_in_this` tells whether the reference itself is stored in the struct. Both are for the [methods that change a `const`](code-analysis.md#methods-that-change-a-const).

There is one exception: the body of a constructor can give a value to a `const` field of its own struct, see [Fields in a constructor](../language/structs.md#fields-in-a-constructor). The target must then be the field itself, as `x` or `this.x`, and the operator one that its declaration could have: `=` or `<-` for a plain value, and `:=` or `<-` for a reference. If the type is a generic parameter, the operator is checked in the instance. Whether the field gets a value only once depends on the control flow, so that belongs to the checks of complete code.

### Inferred types

`get_inferred_type` receives the operator and the value:

| Operator | Type |
|---|---|
| `=` | The underlying type, as for a parameter of the type `T` in `derive_generic_arguments` |
| `:=` | `combine_modifiers` of `ref` and the complete type. For `new`, the `owned ref` that it gives. |
| `<-` | The complete type |

A literal has its default type, and is an error if it does not fit in that. A value without a type of its own gives the same `reason` as elsewhere: `null_without_type`, `address_without_type` or `no_value`.

### Initializer lists

`check_list_fields` receives the type and the node of the list. These are checked in this order, and the first problem is given:

| Rule | `reason` |
|---|---|
| The type is a struct, without modifiers or arrays | `list_for_other_type` |
| The struct has no constructor | `list_for_constructor` |
| Every field in the list exists | `unknown_field` |
| No field is in the list twice | `repeated_field` |
| Every field without a default value is in the list | `missing_field` |

`derive_list_arguments` uses `derive_generic_arguments` with the types of the fields in the list as the types of the parameters. The operator decides which type a value gives to a field of the type `T`, in the same way as for a [`var`](#inferred-types): `cell { value := x }` gives `T` a `ref`. Fields that are left out do not take part, the same as parameters that get their default value.

A list without a name has no type of its own, see [Initializer lists](parser/expressions.md#initializer-lists). Like `null`, it is skipped when generic arguments are derived. `can_convert` is true if `check_list_fields` has no objection to the underlying type of the target, so that it can take part in [choosing a function](#choosing-a-function), where it counts as exactly the same type. With `new` before it, the target must also be an `owned ref`. Every question that needs its type gives `list_without_type`.

### Array lists

`check_list_elements` receives the type and the node of the list. These are checked in this order:

| Rule | `reason` |
|---|---|
| The type is an array | `elements_for_other_type` |
| A fixed array has the same number of elements as the list | `wrong_element_count` |

`is_new_owned_value` tells whether an element is an `owned` value that is not stored anywhere yet, such as the result of a call.

An `array_list` has no type of its own either, see [Array lists](parser/expressions.md#array-lists), so it is also skipped when generic arguments are derived. `can_convert` is true if all of these hold:

- `check_list_elements` has no objection to the target. A new array can be passed to every dynamic array, and is moved to an owned one. An empty list without a name is an array if the target is one.
- Every element can be converted to the type of the elements.
- The target is a plain value or a `const ref`. The list is a temporary value that is not a struct, so no other reference can refer to it.

When a [function is chosen](#choosing-a-function), the list has the worst level of its elements, and the best level if it is empty. If the type of an element depends on a generic parameter, the function is only left out if the list cannot match for another reason. Every question that needs the type of the list gives `elements_without_type`.

### Lending an array

An array can be used for a dynamic array that is not owned if `can_lend` allows it:

- The elements are the same type, apart from `const` and `owned`. A fixed array can be used as well, because its first part does not have to be dynamic.
- If the value or its elements are `const`, the target is too.
- If something inside the array is owned, such as the nodes of an `owned ref node[]` or the rows of an `owned i32[][]`, the target is `const`.

The parser only uses this to choose between functions. For every other value, the [code analysis](code-analysis.md) asks `check_reference`.

`check_assignment` reports a new array or a list that goes to an array without an owner with `array_without_owner`. This does not hold for the default value of a parameter, which is released after the call.

### Pointers

`type_expression::pointer_count` is the number of times that `ptr` is written. The element of a `ptr` has the same type with one `ptr` less, and the same `const`. If at least one is left, only its address can be used:

| Question | `ptr ptr T` |
|---|---|
| a question that needs the value, such as `get_operation_type`, `get_member_owner`, and `get_inferred_type` with `=` | `pointer_without_index` |
| `check_target` with `=` or a compound operator | `pointer_without_index` |
| `:=`, `<-`, `:==`, `!==`, and a conversion to `bool` | the rules for every `ptr` |
| `can_convert` to a type with the same number of `ptr` | the rules for every `ptr` |
| `can_convert` of a type with one `ptr` less | allowed if the value is a variable, field or element that exists after the statement, and `const` is not lost |
| `:==` between types with a different number of `ptr` | `no_common_type` |

The two rows for `can_convert` also hold for `ptr T` with an ordinary `T`: it is the same rule, with zero and one `ptr`. `:==` between those two is allowed, because an ordinary value gives its own address.

If a generic parameter has `ptr` before it, what is left of the value is the argument: a `ptr ptr i32` for a `ptr T` gives `ptr i32` for `T`, and for a `ptr ptr T` it gives `i32`. The function with the most `ptr` that fits is therefore the most specific one.

`ptr(...)` with a string or array gives a raw address, as for an integer. It has `is_const` for every string and for a constant array, and then only fits a `const ptr`. Every other temporary value gives `address_of_temporary`.

A `ptr u8` where a `string` is needed gives `text_without_conversion` in every question that gives an error, except `check_explicit_conversion`. Whether an argument or returned value fits is checked by the [code analysis](code-analysis.md). For `choose_function`, `can_convert` is then false.

### New arrays

`check_array_size` receives the node of the size, and its place in the brackets. The size must be an integer, in the same way as an index in `check_index`:

- If the value is known, `constant_evaluator` calculates it, and gives the error if it is not an integer.
- Every other value must have an integer type, or refer to one, and otherwise gives `not_an_integer`. A type that depends on a generic parameter gives `depends_on_generic`, and is checked in the instance.
- A character literal takes the type `i64` before this check, so it is a number.

For the value, these rules hold:

| Place | Rule | `reason` |
|---|---|---|
| the first size | at least 0 | `negative_size` |
| every other size | at least 1, as in the type of a fixed array | `invalid_element_size` |
| after an empty `[]` | the value must be known | `unused_size` |

An `array_alloc` has a type of its own, so it follows the normal rules for every other question. It is an `owned` array without an owner yet, the same as an object from `new`.

### Elements in a foreach

`get_foreach_type` receives the node of the value after `in`:

| Value | Result |
|---|---|
| an array | The type of the element, the same as that of `get_element_type` |
| a `string` | `char` |
| every other value, including a `ptr` | `no_array` |
| a value of which the type depends on a generic parameter | `depends_on_generic` |

### Length

`check_length` accepts an array, a SIMD value and a `string`, also through a `ref`. Every other value gives `no_length`, including `null`. If the type is a generic parameter, it gives `depends_on_generic`.

`check_byte_length` and `check_substring` only accept a `string`, and otherwise give `no_byte_length` and `no_substring`. `check_text_position` accepts every integer type and a character literal, and otherwise gives `not_an_integer`.

### Characters of a string

`s[i]` is a `subscript` node with the type `char`, but it is a value. For every question about places it counts as a temporary value, and not as a part of the string:

| Use | `reason` |
|---|---|
| the target of an assignment operator, `++` or `--` | `text_changed` |
| the value of a `ref` that is not `const`, or of a `ptr` | `character_of_text_referenced` |

### Size of a type

`get_measured_type` gives the complete type of the value, with its modifiers. An address from `ptr(...)` has the type that it is stored as, so its size is that of every `ptr`.

| Value | `reason` |
|---|---|
| `null` | `null_without_type` |
| a list without a type | the same as for every other place that does not determine its type |
| a call that returns nothing | `no_value` |
| its type is not known until there is an instance, such as `x.y` if `x` is a `T` | `depends_on_generic` |

A variable that is declared as `T x` does have a known type: `T`. With `depends_on_generic`, the node has no `measured_type`. The size of an array with it is then a [calculation](parser/type-expressions.md#sizes-with-a-generic-parameter), in which the type is written as `sizeof(?)`, until the body is parsed for an instance.

### Moved values

A `move` node has the complete type of its value. It makes a difference in two places:

- `derive_generic_arguments` uses the complete type for a parameter of the type `T`, instead of the underlying type.
- `can_convert` to an `owned ref` is only true for a `move` node with that type, for `null`, and for a new value that is an `owned ref`, such as the result of a call or an `alloc` node. An `alloc` node cannot be converted to anything else. Every other value would need a `<-`. A `move` to a parameter of another kind is false, with the same rule as `move_between_kinds`.

For every other question, a `move` node is the same as the value in it. An ordinary parameter therefore accepts both, and a moved value has the same level when an [overload](#choosing-a-function) is chosen.

### Values and their targets

The code analysis asks whether a value fits the place that it [goes to](code-analysis.md#uses-of-a-value). Each question receives the operator, the value and the type of the target, and gives the most specific `reason`:

| Method | `reason` |
|---|---|
| `check_null` | `not_nullable`, or `array_set_to_null` for `=` on a dynamic array |
| `check_moved_value` | `moved_constant`, `move_between_kinds` |
| `check_zero_value_after_move` | `moved_without_zero_value` |
| `check_new_object`, `check_new_array` | `new_without_owner`, `array_without_owner` |
| `check_returned_object` | `result_without_owner`, for an `owned ref` that a call returns. `=` is allowed, because it copies the value. |
| `is_lent_to_parameter` | None: it tells whether a new object goes directly to a `ref` parameter, and is released after the call. `ownership_check` then skips the two questions about an object above. |
| `check_owned_argument` | `argument_not_moved` |
| `check_reference` | `character_of_text_referenced`, `constant_reference`, `temporary_reference`, `calculated_address`, `owned_elements_lent`, and otherwise `reference_to_other_type` |
| `check_released_value` | `released_value`. For a lambda, `released_lambda` if it has no owner, `released_capture`, or `released_owned_capture` if the captured variable owns the object. Only if it is certain: a `? :` needs an error in both branches, and a part that is reached through a reference that owns nothing is not a part of the variable. |
| `check_reference_in_loop` | `new_value_in_condition`, `new_value_in_update`, or `new_lambda_in_update` for a lambda: a stored `ref`, `ptr`, `T[]` or `ref func` would refer to a [new value](#new-values-in-a-loop) in a part of a loop that runs several times |
| `check_copy`, `check_returned_value` | `value_not_copyable`, or `result_not_copyable` for an `owned ref` that a call returns |
| `get_conversion` | `text_without_conversion`, `literal_with_fraction`, `number_overflow`, and otherwise `conversion_not_possible` |

- Whether a value fits is decided by `can_convert`, the same as for choosing a function. The methods only find out why it does not.
- `check_reference` accepts every value for a plain target and for a `const ref`, because such a value can be converted. `get_conversion` answers those.
- In a lambda, a variable that is captured by reference is a `ref` in the AST, but not in the source. `get_moved_type` gives the type in the source, also for a `? :` with only such variables. `check_assignment`, `check_moved_value`, `check_zero_value_after_move` and the emitter use it.
- `can_be_copied` is false for a struct with a destructor, or with an `owned` field at any depth, and for an array with such elements.

#### New values in a loop

A value to which a stored reference refers exists until the end of the block. In the [condition of a loop, or the update of a `for`](../language/statements.md#for), each pass would leave one behind. `check_reference_in_loop` gives an error for:

- a new struct value, or a part of one
- a lambda without an owner, also in a branch of a `? :`
- every other new value that must be released, such as an array of strings
- a new text, for a `const ref string`: the result of a call or an operation, and a value of another type that is converted, as in `{ s := 5 }`
- a `? :` with a type that contains a string, if one of the branches exists already: the result is a value, so that branch is copied

A `string` that is constant is not an error, because its text exists for the whole program and nothing is left behind. An argument that goes directly to a parameter is not stored: it is released at the end of the statement.

## Operators

`get_operation_type` gives three types: those that the left and the right operand must have, and that of the result.

| Operators | Operands | Result |
|---|---|---|
| `+` with a `string` | both a `string` | `string` |
| `+` `-` `*` `/` `%` | the common type | the common type |
| `&` `\|` `^` | the common type, an integer | the common type |
| `<<` `>>` | each keeps its own integer type; a `bool` gets the type of the other operand | the type of the left operand |
| `==` `!=` `<` `>` `<=` `>=` | the common type | `bool` |
| `:==` `!==` | addresses, not converted | `bool` |
| `&&` `\|\|` `!` | `bool` | `bool` |
| `-` before an operand | a signed integer or floating point | the same type |
| `~` | an integer | the same type |

If an operand is a `ref` or `ptr`, its underlying type counts, except for `:==` and `!==`. The part of the specification about [logical operators](../language/expressions.md#logical-operators) describes the exceptions for `bool`.

`:==` and `!==` need an address on both sides. A reference gives the address that it has, and a variable, field or element its own. Every other value gives `value_without_address`, except for an integer literal next to a `ptr`, which is a raw address. A character literal never is. The underlying types must be the same.

For a comparison with `null`, the operator decides what must be able to be null:

| Operators | The other operand must be | `reason` if it is not |
|---|---|---|
| `==` `!=` | a `string`, also through a reference | `not_nullable`. For a reference, including a dynamic array, the message tells to use `:==`. |
| `:==` `!==` | a `ref` or `ptr`, including a function and an address from `ptr(...)` | `address_not_nullable` |

The value at an address from `ptr(...)` has no type, so `ptr(a) == null` gives `address_without_type`.

### Increment and decrement

`get_increment_type` receives the operand. The first row that applies gives the `reason`:

| Operand | `reason` |
|---|---|
| does not start with a variable, `this` or a call, such as a literal, a calculation, a `? :` or the name of a function that is not called | `not_assignable` |
| cannot be changed with a compound operator, according to [`check_target`](#targets) | that of `check_target`, such as `constant_target` or `released_target` |
| its type depends on a generic parameter | `depends_on_generic` |
| its underlying type is not a number, such as a `bool` or `string` | `invalid_operand` |

The result is the underlying type of the operand, without `const`. The node is a temporary value: it has no address, and cannot be assigned to.

### Conditional expressions

`get_conditional_type` receives both branches. The condition is not a part of the question: it follows the rules of `!`. The first row that applies is used:

| Branches | Result | `reason` if it is not possible |
|---|---|---|
| one has no value | | `no_value` |
| the type of one depends on a generic parameter | | `depends_on_generic` |
| one is `null` | the complete type of the other, if its address can be null. Otherwise its value type, if that can be null. | `not_nullable` |
| the same kind of reference to the same type | that reference, `const` if one of them is | |
| two dynamic arrays with the same elements | that array, without an owner unless both have one, and `const` if one of them is | |
| two addresses from `ptr(...)` | such an address | |
| the same type, without references | that type | |
| one is a `string` | `string`, if the other is a number, `bool` or `char` | `no_common_type` |
| anything else | the common type | `no_common_type` |

- A `new` in a branch needs an owner, so any result that is not an `owned ref` gives `new_without_owner`.
- The question is not asked if neither branch has a type of its own.

A conditional expression is a value like the result of an operator, with these exceptions, which follow from its branches:

| Its branches are | It counts as |
|---|---|
| both a number literal, or a calculation with only literals | a literal, so it takes another type if both branches fit in it. It is not a constant: its value is not calculated during compilation. |
| both `null` | `null` |
| both without a type, and not both `null` | a list without a type. `can_convert` is true if it is for both branches. |
| `new`, or `new` and `null` | a `new` object. `:=` then gives an `owned ref` its value. |
| both a new value | a new value, to which a `ref` can refer if it is a struct |

A conditional expression that counts as a literal does so in a larger calculation as well. `(c ? 1 : 2) * 2` therefore takes another type as a whole, and gets its default type if nothing around it requires one.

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

The parser adds these nodes for operands, and the [code analysis](code-analysis.md#conversions) for every other value. Both use `value_converter`. For a condition, it also converts a `ptr bool`, which otherwise gives its [value](../language/types/conversions.md#automatic-conversions).

An explicit conversion gives a node in every case, see [Explicit conversions](parser/expressions.md#explicit-conversions). An address from `ptr(...)` has no type of its own. Like `null`, it is skipped when generic arguments are derived, and it fits every `ptr`. A question that needs the type of the value at the address gives `address_without_type`.

## Enums

An enum is a type of its own, see [Enums](../language/types/enums.md#enums). `is_enum` tells whether a type is one.

- **Automatic conversions**: there are none. `can_convert` gives `false` for an enum to a number and for a number to an enum, also for a literal. Where that is asked, as for the [value of an enum](parser/enums.md#names-and-values), the error is `conversion_not_possible`. An assignment such as `color c = 1;` is checked by the code analysis, see [Values and their targets](#values-and-their-targets).
- **Explicit conversions**: `check_explicit_conversion` allows a number to an enum, an enum to a number, and an enum to the same enum. A floating-point number is converted to the integer type of the enum first, as for `i32(1.5)`. Every other conversion, also between two enums, a `bool` and a `string`, gives `explicit_conversion_not_possible`.
- **A constant without a name**: `check_enum_value` calculates a [constant](#literals-and-constants) with an integer or enum type with `evaluate_conversion` in the integer type of the enum, and compares it with `enum_entries`. No name with that value gives `no_enum_name`: "No name of the enum `color` has the value 5." A literal that does not fit keeps its lowest bits, so `small(267)` in a `u8` enum is checked as 11. A floating-point value is checked by the generated code.
- **Operators**: `==` `!=` `<` `>` `<=` `>=` need two values of the same enum. `get_common_type` gives that enum, and every other combination, with a number or another enum, gives `no_common_type`. An arithmetic, bitwise or unary operator, `++` and `--` give `invalid_operand`, because an enum is not a number. `!`, `&&` and `||` give `conversion_not_possible` to `bool`.
- **Choosing a function**: an enum only fits a parameter of the same enum, as the same type.

## Literals and constants

A literal starts with its [default type](../language/types/conversions.md#types-of-literals). If the other operand requires another type, and the value fits, the node of the literal gets that type. There is no `conversion` node, because nothing is converted when the program runs. `x * 2` is therefore an `i32` if `x` is one. A calculation with only literals follows the same rule as a whole. So does a shift with a literal on its left, and a calculation with only literals and such shifts: the right operand of a shift keeps its own type. An operand that is converted automatically from a `bool` does not count either, because it follows the other operand. Its `conversion` node then gets the new type. The token tells it apart from an explicit conversion, which does have a type of its own. Only an explicit conversion does not give its type to these.

A character literal starts as a `char`. It becomes a number if the other operand or the target requires one, and in every calculation, where it follows the rules of an integer literal. Next to a string, it gets the type `string`, because it is joined as the character. Its `value` remains the number of the character.

A `char` follows the rules of an [enum](#enums) for operators and explicit conversions, with these differences: it is converted to a `string` automatically, every integer can be converted to it, and there is no conversion between a `char` and a floating-point type. See [Characters](../language/types/primitive-types.md#characters).

`constant_evaluator` calculates the value, to see whether it fits:

| Method | Result |
|---|---|
| `is_literal` | Whether the node is a literal, or a calculation with only literals. Only these can take another type. |
| `is_constant` | Whether the compiler can calculate the value of a node: a literal, a `sizeof` of a type without a generic parameter, or a calculation with only these. The size of a `ref`, `ptr`, function or dynamic array never depends on a generic parameter, so `sizeof(ref T)` is a constant as well. An `enum_value`, and an explicit `conversion` of an integer constant to an integer type, a `char` or an enum, such as `i32(color::blue)`, `u8(300)` or `char(233)`, are constants as well. So is that of a character literal or a constant `char` to an integer type or a `char`, such as `i32('a')`. The automatic conversion of a constant number or `bool` to a floating-point type is one too, as in `n * 0.5`. An explicit conversion from or to a floating-point type is not, because the language does not call it a [constant expression](../language/variables.md#constants). A `variable_reference` with `constant_value` is a constant as well, see [Constants](parser/constants.md#calculating). |
| `evaluate_conversion` | The value after an explicit conversion to an integer type, as the bits of that type: the value is calculated in its own type, or in `i64` for a literal without one, and keeps its lowest bits. An `enum_value` gives the value of its name, and a `char` its code point. A conversion to a `char` looks at all bits of the number, and gives U+FFFD if it is no character. |
| `get_next_value`, `get_integer_type` | The value after another one in an integer type, for the names of an enum without a value. The integer type in which a type is calculated: its own, or that of an enum. |
| `evaluate_bits` | The value of a constant in a given number type, as a `uint64_t` with the bits of that type. Used for the values of an [enum](parser/enums.md#names-and-values), because a `u64` does not fit in an `i64`. |
| `is_generic_constant` | The same, but a `sizeof` can depend on a generic parameter: the value is known as soon as the generic arguments are. Both use one function, so they always have the same rules. |
| `is_generic_size` | Whether `is_generic_constant` is true and `is_constant` is not, for an integer. Only such a value can be kept as the [size of an array](parser/type-expressions.md#sizes-with-a-generic-parameter). |
| `for_each_size` | Calls a function for every `sizeof` in a constant expression |
| `evaluate_integer` | The value as an `i64`, or an error, such as an overflow or a division by zero. A calculation is calculated in its own type, or in `i64` for a literal without one, so `~u8(250)` is 5. An `enum_value` gives the value of its name, and a conversion keeps the lowest bits of the target type, as in [Explicit conversions](../language/types/conversions.md#explicit-conversions). A `variable_reference` gives the value of its constant, or `value_not_constant` if it has none. |
| `evaluate_string` | The text of a constant `string`, see [Constant strings](#constant-strings) |
| `calculate_text_length` | The number of bytes of the text of a `+`, without making it, see [Constant strings](#constant-strings) |
| `evaluate_text` | The value of any constant as text, for an argument of an [attribute](parser/attributes.md#what-is-stored) |
| `check_fits` | Whether every step of the calculation fits in a given integer type, or every literal in a given floating-point type |
| `create_generic_calculation` | A copy of a calculation that depends on a generic parameter, in which the constants that do so too are replaced by their values, see [Generic code](parser/constants.md#generic-code) |

A `sizeof` is a constant with the fixed type `u64`. In `sizeof(p) * 2`, the 2 therefore becomes a `u64`, and every step must fit in a `u64`: `sizeof(p) - 100` is an overflow if `p` is smaller. An index and the size of an array are checked with `is_constant`, so `items[sizeof(p)]` is checked against the bounds.

### Calculations that do not fit

An integer calculation of which the compiler knows the result must [fit in its type](../language/expressions.md#overflow). There are two moments at which this is checked:

- **The type is final**: `type_checker::calculate_integer` is called for every operator with one or two operands and every compound assignment, after the operands have been converted. It gives `calculation_overflow` for the operator itself, as for `m + 1` with a constant `m`, `u8(255) + u8(1)` and `sizeof(p) - 100`. The value goes into `integer_bits` of the node, so that constants that each use the one before them are not calculated again. A mistake in an operand has already been reported at that operand.
- **The type can still change**: a calculation that counts as a literal is checked by `check_literal_fits`, where it takes a type. That includes a step with a known value next to one without, as in `(1 << n) + (200 << m)`.

`division_by_zero` is given at the same two moments, if the right operand of a `/` or `%` between integers is the literal `0`, also for `/=` and `%=`. Any other divisor that is 0 is a [runtime error](../language/expressions.md#division-by-zero), also if it is a constant.

A generic function is checked again for each instance, so `sizeof(T) - 4` is an error for a type that is too small.

A floating-point result is never too large, because it becomes infinity. A literal is: one that does not fit in an `f64` is an error in every place, and the parser reports it where it makes the node. For an `f32`, `check_literal_fits` looks at every literal of the calculation. `f32 a = 1e300;` is therefore an error, and `1e38 * 10` is infinity. A literal that does not fit in an `f32` does not match a parameter of that type, and `f32(1e300)` converts an `f64`.

`constant_evaluator` does not log either. The parser also uses it for the size of an array. `constant_expression_parser` only parses constant expressions.

### Constant strings

`evaluate_string` calculates the text of a node with the type `string`:

| Node | Text |
|---|---|
| a string literal | the literal |
| a `variable_reference` to a constant | the text of its `constant_value` |
| `+` with the type `string` | the text of the left operand, followed by that of the right one |

An operand of the `+` can also be an integer constant, written as a decimal number, a floating-point constant, a `bool` literal or constant, written as `true` or `false`, or a character literal, constant `char` or conversion like `char(233)`, joined as the character itself. The rules are those of [Strings](../language/types/primitive-types.md#strings), so `1 + 2 + "a"` gives `3a`, and a constant `u8` is always joined as a number.

- The text of a floating-point value is exactly the same as in the running program: `constant_evaluator` calculates with the same type, an `f32` or an `f64`, in the same steps, and `number_text` writes the result. With `const f32 a = 0.1;`, `"" + a` is therefore `0.1`. An explicit conversion like `f64(4)` gives `value_not_constant`.
- `null` is a constant without a text. The answer tells it apart from an empty text. In a `+`, it gives `value_not_constant`.
- Every other node gives `value_not_constant`, such as a comparison, a `? :` or an explicit conversion like `string(5)`.
- `is_constant` is also `true` for the automatic conversion of such an operand to a `string`, so `const string s = "a" + 5;` is a [constant](../language/variables.md#constants). An explicit conversion and an automatic one give the same node; the token of an automatic one is that of its value.
- The text is only calculated where it is needed: for the argument of an [attribute](parser/attributes.md), and in [code generation](code-generation/strings.md#joining).
- The parser asks `calculate_text_length` for every `+` with the type `string`, and stores the answer in `text_length` of the node. The length of a constant is therefore never calculated twice. More than [16 MiB](code-generation/limits.md) gives `constant_text_too_long`, and the node is then invalid. `evaluate_string` also checks this before it adds an operand, so a text beyond the limit is never made.

## Choosing a function

`choose_function` receives all functions that can be meant, the written generic arguments if there are any, and the nodes of the arguments. The caller looks up the functions, see [Functions with the same name](parser/definitions.md#functions-with-the-same-name). The answer is the function and its generic arguments, in the order of its parameters.

If there is only one function, there is nothing to choose. Its generic arguments are determined, and it is an error if their number is wrong. The number and types of the other arguments are not checked here: the [code analysis](code-analysis.md) does that. With several functions, the following steps are done:

1. **Written arguments**: if there are any, only functions with that number of generic parameters remain.
2. **Number of arguments**: a function remains if it has a parameter or a `...` for every argument, and every other parameter has a default value. The arguments for `...` play no part in the ranking. A function that needs its `...` is only considered if no other function remains after step 4. If it depends on a generic parameter whether another function remains, the choice is made in the instance. Of several functions that need their `...`, only the parameters that all of them have are compared.
3. **Generic arguments**: they are the written ones, or the result of `derive_generic_arguments`. They are filled in in the types of the parameters. A function for which this fails does not match.
4. **Conversions**: a function remains if `can_convert` is true for every argument.
5. **Character literals**: if a function remains for which every character literal is a `char` or `string`, those that need one as a number are left out.
6. **Default values**: if a function without missing arguments remains, those with missing arguments are left out.
7. **Ranking**: each argument gets the level of its conversion, from the [list in the specification](../language/functions.md#overloading). A function is better if it is at least as good for every argument, and better for at least one. The functions for which no other one is better remain.
8. **Equally good functions**: an ordinary function is chosen before a generic one. Of several generic functions, the most specific one is chosen. Of two methods of an instance, the one without a generic parameter in the parameters of its template is chosen.

Exactly one function must remain. Otherwise the `reason` is `no_matching_function` or `ambiguous_call`.

Function A is more specific than B if the generic arguments of B can be derived from the types of the parameters of A, but not the other way around. The generic parameters of A then count as ordinary types. This uses the same comparison of types as `derive_generic_arguments`.

If one of several functions has an error in its signature, it is not certain which function is meant. None is chosen then, also if another one matches: the `reason` is `depends_on_generic`, so the result of the call is unknown and there is no second error. If such a function is the only one, it is chosen, but a problem with its generic arguments is not reported. If two functions are left with the same parameters, the first one is used: the other one has already been reported.

If the type of an argument depends on a generic parameter, steps 2 and 4 only leave out a function if it is certain that it cannot match. If none remains, that is an error in the template itself. If several remain, the `reason` is `depends_on_generic`.

`choose_constructor` uses the same steps for the constructors of a struct. If the arguments of a generic struct are not written, the generic parameters of the struct take the place of those of the function. Without values, only constructors that can be called without them take part, also if there is just one: otherwise the struct has no zero value.

If several structs have the name, `choose_constructor` receives the constructors of all of them. A constructor of a struct without generic parameters then counts as an ordinary function, and every other one as a generic function with the parameters of its struct.

`choose_function_value` has no arguments to choose with. Written generic arguments leave out the functions with another number of generic parameters. It is an error if more than one function is left, or if a generic function has no written arguments.

Two kinds of functions can be called, but not be used as a value. These errors come after those above, also if the value is only compared:

- A function with `...`.
- A function with `@external_c` that has a parameter of the type `T[n]`: the `reason` is `external_fixed_array`. C would only change a copy of the array. The message contains the type `T[]` that the declaration can use. Neither a `T[n]` in a field of a struct nor one in a function of the host gives an error. See [Functions as values](../language/functions.md#functions-as-values).

For a `ref` or `ptr` parameter that is not `const`, `can_convert` is false for a constant or a part of one. For such a `ref`, and for every `ptr`, it is also false for a temporary value that is not a new struct value. The exception is an integer literal for a `ptr`, which is a raw address, whatever the type of the `ptr` is. A character literal is a temporary value here. A reference in a constant struct refers to something that is not a part of that constant. See [Passing arguments](../language/functions.md#passing-arguments).

`has_same_parameters` compares generic parameters by their position, not by their name: `f<T>(T x)` and `f<U>(U x)` have the same parameters. This includes the [calculation of a size](parser/type-expressions.md#sizes-with-a-generic-parameter).

`derive_generic_arguments` derives nothing from such a size. `T[sizeof(T)]` matches every fixed array, and gives `T` from the elements. After the arguments have been filled in, the size is known, and the type is compared like every other.

## Choosing a struct

`choose_list_struct` receives all structs with the name and the node of an initializer list. If there is only one struct, there is nothing to choose, and `check_list_fields` gives its errors. Otherwise a struct remains if `check_list_fields` has no objection and, for a generic struct, `derive_list_arguments` succeeds.

Steps 4 to 7 of [Choosing a function](#choosing-a-function) are then used with these structs. The named fields take the place of the parameters, each with the value for that name, and a field that is left out counts as a missing argument. If no struct remains, the `reason` is `no_matching_struct`, and if several are equally good, it is `ambiguous_struct`. These have their own messages, because a list does not call a function.

## Types of external functions

`check_external_type` receives the type and whether it is a return type. A type with a [SIMD value](../language/types/simd.md) in it is never allowed, also not behind a `ref`, in a field or in a function type. That is the only rule for `@external_host`, which can use every other type, as a function in Shade. The rest is only for `@external_c`. An `owned ref`, an `owned` array and a function type are not allowed. An array and a `string` are not allowed as a return type, also not with `ref`. An array of which an element is a `ref`, a `string`, a dynamic array or a function is not allowed as a parameter. A struct that [cannot be copied](../language/structs.md#copying-and-moving) is not allowed by value. The other properties of its fields are not checked: whether a struct matches its counterpart cannot be checked.

`get_variable_argument_type` receives the node of an argument for [`...`](../language/functions.md#variable-arguments), and gives the type that C receives. A literal gets its default type first. An `f32` gives `f64`, and a `bool` and an integer smaller than 32 bits give `i32`. An enum follows the rule for its integer type. A `ref` gives the type that it refers to, and an owned variable the type without its owner. A temporary owned value and a move of an owned value keep the owner, so that they are an error. Every other type stays the same, and must be allowed by `check_external_type` as a parameter. `null` and `ptr(...)` give a `ptr` without a type.

## Generic code

In a [template](parser/struct-instances.md#instances-of-generic-structs), the answer can depend on a generic parameter. The `reason` is then `depends_on_generic`, which the caller does not log. The node keeps an empty type, and so does an expression that uses it, except for an operator that always gives a `bool`. That is not so for a comparison of a `T` with another `T` or with a number: if `T` is a SIMD type, the result is a [mask](../language/types/simd.md#comparisons-and-masks). `:==`, `!==`, and a comparison with `null`, a `string` or a `bool` do always give one. If the parameter makes no difference to the answer, the question is answered normally.

When the body is parsed again for an instance, all types are known. The type checker does not know whether it is working on an instance.

`choose_function` and `derive_generic_arguments` only give the generic arguments. The parser finds or creates the [instance](parser/function-instances.md#instances-of-generic-functions) in `program_structure`.

## When it is used

The expression parser asks for the type of a node as soon as that node is complete, in step 4 of [pass 2](parser/definitions.md#pass-2-program-structure-and-ast). The types of everything inside it are known by then. A chain and deriving `T` both need the type of an expression before the rest can be parsed.

## Source files

| File in `compiler/frontend/meta` | Contents |
|---|---|
| `type_checker` | All type rules |
| `type_error` | The reason and the node of an error |
| `operation_types` | The types of the operands and the result of an operator |
| `simd_rules`, `simd_elements` | The tables for SIMD types, only for `type_checker` and `simd_function_table` |
| `simd_call_types` | The types of the values and the result of a built-in function for SIMD values |
| `chosen_function` | The function that a call refers to, and its generic arguments |
| `constant_evaluator` | The value of a constant expression |
| `value_converter` | Adds an automatic conversion to the AST, see [Conversions](#conversions) |
| `array_part` | One pair of brackets after a type, and the [calculation](parser/type-expressions.md#sizes-with-a-generic-parameter) of a size that depends on a generic parameter |

They do not depend on the parser.

## Tests

`tests/meta/type_checker_tests.cpp` and `tests/meta/constant_evaluator_tests.cpp` test the rules without the parser, with the combinations in the language specification. The parser tests check the types and the `conversion` nodes in the AST.
