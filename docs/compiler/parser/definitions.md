# Pass 2: program structure and AST

`second_parsing_pass` walks through the code map and fills the program structure. The order matters, because each step uses the results of the previous one:

1. **Register** all modules, types and functions under their full path, throughout the whole code map, and the names of the [constants of modules](constants.md#constants-of-a-module).
2. **Parse the types**: first the generic parameters of all structs, then the names and values of all [enums](enums.md#names-and-values), and then the fields of all structs. Every generic struct that is used with complete arguments gets an [instance](struct-instances.md#instances-of-generic-structs).
3. **Parse the declarations**: first the [variable declarations of modules](#variables-of-a-module), so that code can refer to them, and then the generic parameters, parameters and return types of functions. The variables come first, because a function cannot have the name of a variable of its module. The [default values with a list](#default-values-with-a-list) are last.
4. **Parse the executable parts**: the [module-level statements](#module-level-statements) of all modules, and then the bodies of functions. The statements come first, because a variable that is declared with `var` only gets its type there, and every function can use it.

The first three steps only change the program structure. Only step 4 creates AST nodes for code that is executed. Every name that is used in an expression can then be resolved and checked, wherever it is defined.

## Registering definitions

| Construct | Registered with | Path |
|---|---|---|
| Module | `add_module_definition` | path of the enclosing module, `::`, name |
| Struct | `add_type_definition` | path of the module, `::`, name |
| Enum | `add_type_definition`, see [Enums](enums.md#registering) | path of the module, `::`, name |
| Function in a module | `add_function_to_module` | path of the module, `::`, name |
| External function | `add_function_to_module`, see [External functions](attributes.md#external-functions) | path of the module, `::`, name |
| Method | `add_function_to_type` | path of the struct, `::`, name |
| Constructor, destructor | `add_function_to_type` | path of the struct, `::constructor` or `::destructor` |

- A module that is opened again is not registered twice: its contents are added to the existing module.
- A module, struct or function with the path of a definition of another kind is reported at the later one. It is still registered, so that code that uses it gives no further errors. See [Name conflicts](../../language/modules.md#name-conflicts). For variables, see [Variables of a module](#variables-of-a-module).
- The path of the global module is empty. Names in the global module have no prefix: `d`, not `::d`.
- The primitive types and `string` are registered in the global module when the program structure is created.
- Each definition keeps a pointer to its part of the code map in `related_token_capture`.
- `private` before a module, struct, enum, function or variable is stored in `is_private` of its definition. For a module that is opened again, every part is compared with the first one, and a part that differs is an error. The module is then not private, so that using it gives no further errors. An instance of a generic struct or function has the same `is_private` as its template.
- Module-level statements, including conditionals and loops, are collected in source order in `module_statements` of the module. They are parsed in steps 3 and 4.
- A statement in a struct is a field, which is parsed in step 2. Every other construct that is not a method is an error.

`program_structure` is the only place that stores definitions and looks them up. Methods that start with `get_` expect a full path. Methods that start with `find_` expect a path as it is written in the source, and the path of the module in which it is used. The order of the search is defined in [Name lookup](../../language/modules.md#name-lookup).

### Positions of definitions

Each definition stores its place in the source, so that errors and the [language server](../../integrations/lsp.md) can use it without the tokens:

| Definition | `name_position` | Range |
|---|---|---|
| module | the name in its first part | `ranges`, one for each part |
| struct, enum | the name | `range` |
| function, method | the name. For a constructor or destructor, that keyword. | `range` |
| lambda | none | `range` of its method |
| parameter, field, local variable, variable of a module, name of an enum | the name | none |

- A `source_range` has the position of the first and of the last token. It includes the attributes in front of the definition.
- `definition_parser` sets the ranges in one place, after everything has been registered: `definitions.all` has the first and last token of each definition, and of each part of a module. `lambda_parser` sets that of a lambda.
- The code that makes a definition sets its `name_position`.
- A `source_position` with line 0 means that there is none, as for the primitive types, the global module and a parameter without a valid name.
- An instance has the same positions as its template.
- `end_of_body` of a function stays next to `range`. A generated function without a body in the source has one too, and it is only known when the body is parsed.

### Dividing a path

`path_utils` is the only place that divides a path:

- `split` gives the parts as views of the path, without making new texts. The path must therefore exist for as long as the parts are used, see [Texts that are referred to](../texts.md#texts-that-are-referred-to).
- `get_object_from_path` and `get_parent_namespace_from_path` only look for the last `::`, from the end of the path. A path with `:::` or with a `>` without a `<` comes from wrong source text. It is divided by `split`, so that the error has the right name and position.
- A `::` between `<` and `>` does not divide a path. The `>` of a `->` does not end such a part.
- An empty part, as at the start of `::d`, is left out.

The tables of paths in `program_structure` can be searched with a view, so that a path is not copied to look it up.

### Finding a name

Every list of definitions in which a name is looked up has a `name_table`. Without it, the parser would go through the complete list for every name, so that each line of a large program would take longer than the same line of a small one.

| Owner | Lists with a table |
|---|---|
| `module_definition` | child modules, types, functions, variables |
| `type_definition` | fields, methods, names of an enum |
| `function_definition` | local variables |

- A `name_table` gives the positions of all definitions with a name, in the order of the list. The owner then chooses, for example the type with the right number of generic parameters. The result of a lookup is always the same as that of going through the list.
- It contains positions and no pointers, so it is still right in a copy of the owner.
- A list of at most `limits::names_without_table` definitions is searched one by one, because that is faster for a short list. Its table is empty.
- The table is filled in when a name is looked up: it then adds everything that was added to the list since the last time. A definition never gets another name after it has been added. If a list is emptied, its owner empties the table as well.
- `hide_variables_from` removes the variables from the table. Many blocks in one function can declare the same name, so the hidden ones must not be visited.
- `find_variable_at` looks up the name of the token, and then compares the position.
- Parameters, constructors and generic parameters have no table. Their lists are short, or all of them are needed.

### Functions with the same name

Functions can have the same path if their parameter types differ. All of them are ordinary definitions: `module_definition` keeps all its functions, and `type_definition` all its methods. The table of paths in `program_structure` therefore refers to a list of functions for each path.

- A lookup by name gives all functions with that name from the first struct or module that has one. Functions from different places are never combined, because the first match is used.
- The expression parser passes this list to `choose_function` of the [type checker](../type-checker.md#choosing-a-function), after the arguments of the call have been parsed. Whether a private method can be used is checked for the method that is chosen.
- Whether the parameter types differ is checked with `has_same_parameters`, when the signatures of all functions are known. If they do not, the later function gives the error, and calls use the first one.
- `has_same_parameters` compares the results of `get_parameter_key`: one text with the types of all parameters, in which the generic parameters of the function have a number instead of a name. `definition_parser` makes this text once for each function with a path that is used more than once, and looks it up between those of the earlier functions. It does not compare every pair of functions.

### Structs with the same name

Structs can have the same path if they have a [different number of generic parameters](../../language/generics/creating-structs.md#structs-with-the-same-name). As for functions, the table of paths in `program_structure` refers to a list of types for each path. All of them have the same `full_path`, such as `m::result`.

- `generic_parameter_count` of the `type_definition` is set in step 1, by counting the parts between the `<` and `>` in the source. The parameters themselves are only parsed in step 2, but the path must be registered before that. An enum, a primitive type and an instance have 0.
- A second struct with the same path and the same count is an error, and is not registered.
- `get_type_definition` and `find_type_definition` receive the count, which is 0 if it is left out. `find_type_definition` skips a type with another count, and continues in the next enclosing module.
- `find_type_definitions` gives all structs with a name from the nearest module that has one. It is used if the generic arguments are not written but [derived](expressions.md#constructors-of-structs-with-the-same-name).
- If no type has the right count, but the name exists, the error is that the number of generic arguments is wrong, and not that the type is unknown.
- An instance has its arguments in its path, such as `m::result<i32>`, so its path always belongs to one type.

A method does not have a unique path either: `m::result::get` can belong to several structs. The struct of a method is therefore always found through `related_type`, never through `parent_path`, and `add_function_to_type` receives the `type_definition` itself. `has_same_parameters` is only asked for two methods of the same struct.

### Private declarations

`is_private` plays no part in a lookup: the first match is used, also if it is private. The parser then asks the type checker with [`check_declaration_access`](../type-checker.md#private-declarations) whether the name can be used, and logs the error at the start of the path:

| Name | Checked by |
|---|---|
| A struct in a type, also as a generic argument or in a function type | `type_expression_parser`. The type is then invalid. |
| A struct in `m::box(5)`, of which the generic arguments are derived from the values | `expression_parser`, for the struct that is chosen, because there is no complete type to parse |
| A function that is called or used as a value | `expression_parser`, for the function that is chosen |
| A variable of a module that is read or assigned to | `expression_parser` |

The module of the code decides. For generic code, that is the module of the template, also in an instance: `related_module` is the same. The generic arguments of an instance are types, not names, so they are not checked again.

## Fields

`struct_parser::parse_fields` adds the fields of a struct to its `type_definition`. This is done for all structs after their generic parameters, and before the first signature. Each statement in the struct must be a type, a name and an optional default value. The default value is a [constant expression](type-expressions.md#constant-expressions), and its AST node is stored in `variable_expression`. The operator is not stored, because it follows from the type: a `ref` or `ptr` gets an address, and every other type a value. `is_private` tells whether the field is private. A `function_definition` has the same flag.

`check_default_value` asks the type checker with `check_assignment` whether the field can be declared with this operator and default value, just as for a [variable](expressions.md#checking-the-operator). If not, the error is logged at the operator. The field remains, with an invalid node as its default value. For a field such as `T x = 5`, this is done again in every [instance](struct-instances.md#fields-and-signatures), unless the template already has the error. The same check is done for the default value of a parameter.

A field with an error stays in the struct if it has a valid name, so that using it gives no further errors, and its name can still conflict with another one:

- If its type is wrong, the type becomes unknown: `is_valid` is `false`, and there is no `type`. It takes no space in the struct. This includes a field that would make the struct contain itself, which is found with `contains_by_value`: the last field of the circle gives the error.
- If its default value is wrong, `variable_expression` is an invalid node.
- A field without a valid name, or with the name of an earlier field, is left out.

A struct can be used as the type of a field before its own fields are known. `struct_parser::finish_layout` therefore calculates the offsets again when the fields of all structs are known. It also reports fields and structs that are too large. Sizes never overflow: they stop at `largest_size`.

### Sizes that are needed early

The type of a field can contain the size of another struct, as in `u8[sizeof(header)]`. That size must be known while the fields are still being parsed. `struct_parser::complete_layout` therefore determines the layout of one struct earlier than the others. `layout_state` of the `type_definition` is `unknown`, `in_progress` or `known`:

1. If the state is `known`, nothing is left to do. If it is `in_progress`, the size depends on itself, and the answer is `false`.
2. `complete_fields` parses the fields, if `are_fields_known` is not set yet, and then the [original type](aliases.md#the-original-type) of an alias. The state is `in_progress` while it does, so a `sizeof` of the struct in one of its own fields gives `false`. For an [instance](struct-instances.md#fields-and-signatures), the fields of the template are completed first, and then filled in. The errors in an instance are reported at the place where it is used, also if it is completed early.
3. The state becomes `in_progress`.
4. The same is done for the struct of every field that is stored in place, also in a fixed array. If one of them gives `false`, the state becomes `unknown` again, and the answer is `false`.
5. `finish_layout` calculates the offsets, and the state becomes `known`.

- `constant_expression_parser` calls it for every `sizeof` in the size of an array, and only if the size of the struct plays a part. `sizeof(ref s)` and `sizeof(s[])` do not need the layout of `s`, so they are allowed in `s` itself. Outside the fields, the layout is nearly always known already. Only a new instance can still need it.
- If the answer is `false`, the error that the size depends on itself is logged at the `sizeof`. The type of that field is then unknown, as for every other wrong type, so the layout can still be determined afterwards.
- Pass 2 calls `complete_fields` for every struct in the normal order, and then `complete_layout`. Both skip what has already been done, so every error is still reported once.
- If a field of the struct, at any depth, has a type with an error, or if the struct is too large, the size is not known: `type_expression::has_valid_size` is `false`. The array then has an unknown type, without a second error.


### Stored sizes

A struct contains the fields of the structs in it. Without stored answers, a struct with two fields of a type that has two fields itself, and so on, would take twice as long with every level.

- When `layout` becomes `known`, `type_definition` stores the size and alignment of the struct, whether it contains a string or a fixed array, and whether every field in it has a valid size. `get_size`, `get_alignment`, `contains_string`, `contains_fixed_array` and `has_valid_size` use these answers from then on. Before that, they calculate them.
- The fields and their types never change after `layout` is `known`.
- `declare_field` adds a field without an offset. The parser uses it, because `finish_layout` calculates all offsets. `add_field` also calculates the offset of the new field, for a struct that is made without the parser.
- The contents of a struct are known if its own fields are known, and those of every struct in it as well. This is stored once it is the case. Such a struct cannot contain a struct of which the fields are still being parsed, so `contains_by_value` then answers at once. Otherwise it visits every struct once.

### Default values with a list

A default value that contains a `{`, such as `{ 1, 2 }` or `{ x = 1 }`, a new array, such as `point[5]`, or a `sizeof`, can need the fields, sizes and constructors of any struct. One with a SIMD type, such as `simd128<f32>(1)`, is treated in the same way, because only `parse_default_value` accepts the name of a type. So is every name before a `(`, because it can be an [alias](aliases.md#the-type-rules). Steps 2 and 3 therefore only store an empty node for it, which shows that there is a default value. When the fields and signatures of all definitions and instances are known, `parse_default_lists` of `struct_parser` and `function_parser` replace the contents of that node:

1. `constant_expression_parser::parse_default_value` checks the names. Besides literals, it accepts the name of a field before an assignment operator in a list, the name of a struct before a `{`, and the name of a type before a `[`. The elements of a new array cannot need a constructor, so `get_zero_value_constructors` must give none.
2. The type of the field or parameter determines the type of the list, see [Initializer lists](expressions.md#initializer-lists) and [Array lists](expressions.md#array-lists).
3. `check_default_value` checks the operator.

Names are looked up in the module of the struct or function. In a `sizeof`, the parameters of the function and the fields of the struct can be used as well, because only their types count. A list in a default value of a struct can use the private fields of that struct.

An instance parses such a default value again from the same tokens, because the type of the list can contain a generic parameter. For a struct this is done when the default values of all templates are known, and for a function before its body is parsed. An error in the template is not repeated.

After each default value of a field, `struct_parser` checks whether it needs itself again. Every `initializer_list` in it needs the default values of the fields that are left out, and those can contain lists as well. Every `array_alloc` that creates elements needs the default values of all fields of their struct. A field without one needs those of its own type, if that is a struct or a fixed array of structs. If one of the sizes is 0, no elements are created. A default value that has not been parsed yet needs nothing. The last one of a circle therefore gives the error, at the start of its value, and becomes an invalid node, so each circle is reported once. A default value of a parameter can never be part of a circle.

## Variables of a module

Step 3 adds each variable that is declared directly in a module to `variables` of its `module_definition`, with its name, type, `is_private` and `related_module`. The initial value is only parsed in step 4, because it can use everything in the program. `declaration_end_token_index` stores where the declaration ends.

A declaration that starts with `const` and has an `=` is already in `variables`, because step 1 adds it. Step 3 finds it by the position of its name, and completes it instead of adding it again, see [Constants of a module](constants.md#constants-of-a-module). After all variables, step 3 determines which of them are constants.

A variable that is declared with `var` is added in the same way, but with an unknown type and `is_type_inferred`. Its name is therefore known as early as every other one. Its type follows in step 4, when its statement is parsed, see [Inferred types](expressions.md#inferred-types). This always works:

- The type of the result of a call is written in the function, so a body is never needed.
- A statement can only use a variable that is declared before it. The statements are parsed in that order, so the type of that variable is known, and two variables can never need each other.
- All types are known when the first body of a function is parsed. A function can therefore use the variable wherever it is declared.

If step 3 has already reported the variable, for example because its name is in use, its type remains unknown. The offsets of the variables of a module are calculated after its statements have been parsed, because they depend on the types before them.

Only the variables of the module itself are added here. A variable that is declared inside a module-level statement, such as a loop variable, is added in step 4 with `is_in_block`, see [Bodies](bodies.md#variables-in-a-block).

Each error is logged once:

- Step 3 reports an invalid type, a name that another variable of the module has, and a name that a module or struct has. Step 4 finds the variable by the position of its name, and does not parse the type again.
- A function with the name of a variable is always reported at the function, by `function_parser`. Every other conflict is reported at the variable, also if the variable comes first in the source.
- A variable with one of these errors is still added, but its type is invalid. Code that uses it gets a value of an unknown type, and gives no further errors.
- If the type itself is unknown, it is not certain that the statement is a declaration: `a b;` can also be an expression without an operator. The variable is then added without a type, after all other ones, and only if nothing else has its name. Step 4 reports the statement.
- Everything else that can be wrong with a declaration is reported in step 4, in the same way as in a function.

## Module-level statements

Step 4 converts `module_statements` with `body_parser` into a list of AST nodes, stored in `ast` of the module. The [host](bodies.md#host) is the module. The nodes are in source order.

The statements of all modules are parsed in the order of the source, so not module by module: a statement after a nested module can use the variables of that module, and the other way around. `definition_parser` sorts them by the position of their first token. Constructs of the same module with nothing of another module between them are passed to `body_parser` together, so that an `else` stays with its `if`.

- `private` can only be used for a declaration of the module itself. It is an error before any other statement, also before a declaration in a block.
- A statement that directly uses a variable of a module before the end of its declaration is an error, because the variable has no value yet. This also holds for a variable of another module, and for the initial value of the variable itself. For a local variable, only the last one applies, see [Expressions](expressions.md#1-declaration-or-assignment). All modules are in the same list of tokens, so the position of a token tells which of two statements runs first.
- A function that uses such a variable is not checked here. That belongs to the checks of complete code, see [Type checker](../type-checker.md#scope).
- An `import` has already been performed by the [`source_loader`](../source-loading.md).

Each module has its own list, although the statements of all modules [run in the order of the source](../../language/modules.md#program-start). That order follows from the position of `token`, which every node of a statement has, except an `empty` one. A later step that needs the order of the whole program, such as generating code, combines the lists and sorts the statements by that position. The order is not stored separately.

## Functions

`function_parser::parse` fills a registered `function_definition`. Parsing the same function again replaces the earlier result:

1. **Name**: it must be a valid identifier. A method cannot have the name of a field of its struct, and a function cannot have the name of a variable of its module.
2. **Generic parameters**: see [Generic parameters](#generic-parameters). They can be used in the rest of the signature and in the body.
3. **Parameters**: the range between the parentheses is divided at each `,` that separates two parameters. Each part consists of a type, a name and an optional default value. A `<` before the `=` belongs to the type, and after it to the default value, where it is a comparison or a shift.
4. **Return type**: without a `->`, `has_return_type` is `false` and `return_type.is_void()` is `true`.
5. **Body**: `body_parser` converts `child_results` into a list of AST nodes, stored in `ast`.

`parse_signature` does steps 1 to 4, and `parse_body` does step 5. Pass 2 first parses the signatures of all functions and then the bodies, so a body can call any function. `parse` does both for a single function.

An error in the signature is logged once, and `is_signature_valid` becomes `false`. What is known is still stored, so that the rest of the function can be checked and calls give no further errors:

- A wrong type of a parameter, or a wrong return type, becomes unknown, as for a [field](#fields). A wrong default value is an invalid node.
- Every parameter keeps its position, also without a valid name. Its name is then empty.
- The other parameters, the return type and the body are still parsed.
- `check_main` reports a `main` in the global module that has parameters, generic parameters or a return type, at its name. See [Program start](../../language/modules.md#program-start). A `main` elsewhere is an ordinary function.
- Only an invalid function name or an error in the generic parameters ends the function: it has no parameters and no body then, and a written return type is unknown. `parse_signature` returns `false` in that case. Without the generic parameters, every use of them would be an error as well.

How a call to such a function is handled is described in [Choosing a function](../type-checker.md#choosing-a-function). The body is not parsed again for [instances](struct-instances.md#method-bodies).

A default value is a [constant expression](type-expressions.md#constant-expressions). Its AST node is stored in `default_value` of the parameter, which is empty if there is none. Without a list, a new array, a `sizeof` or a SIMD type, it is parsed when the declaration is, with a `declaration_scope` of its module as host, so that the path of an enum value is found from there, as in `func f(color c = color::red)`. The operator is checked in the same way as for a [field](#fields). The parser does not check whether the value fits the type of the parameter; that belongs to the checks of complete code, see [Type checker](../type-checker.md#scope).

## Constructors and destructors

A constructor or destructor is a method with another `function_kind` in `kind`. It is stored in `methods` of its struct, and goes through the same steps as every other function: `parse_signature`, `parse_body`, the check for equal parameters, and the [instances](struct-instances.md) of a generic struct. The differences are:

- Its name is the keyword `constructor` or `destructor`. That is not a valid identifier, so it cannot conflict with another name. `find_methods` only gives ordinary methods, so that it cannot be called by that name. `find_constructors` and `find_destructor` give the others.
- It has no generic parameters and no return type. A destructor has no parameters either.
- The [zero values](expressions.md#zero-values) of the fields are needed before the body of a constructor runs. `parse_body` therefore marks the constructors that give them as used. A field without a zero value must be assigned in the body. That is not checked here; it belongs to the checks of complete code, see [Type checker](../type-checker.md#scope).

A constructor does not store that its result is a value of the struct: `has_return_type` is `false`, so that `return` cannot have a value in its body. The type of the result is in the node of the call.

## Generic parameters

`generic_parameter_parser::parse` handles the list between `<` and `>` after the name of a struct or function. Each parameter becomes a placeholder: a `type_definition` with only a name, in which `is_generic_type` is `true`. The struct or function owns its placeholders, in `generic_parameters`. They are not registered in the program structure, because they only exist inside that struct or function.

- The name must be a valid identifier that is not visible as a type yet, see [Generics](../../language/generics/declarations.md#what-can-be-generic). The generic parameters of all structs are parsed after all types are registered, so declaration order does not matter for this check.
- `generic_scope` finds a placeholder by name: first in the function, then in the struct that the function belongs to. It is passed to the type expression parser together with the path of the module.
