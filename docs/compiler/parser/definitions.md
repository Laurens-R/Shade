# Pass 2: program structure and AST

`second_parsing_pass` walks through the code map and fills the program structure. The order matters, because each step uses the results of the previous one:

1. **Register** all modules, types and functions under their full path, throughout the whole code map.
2. **Parse the types**: first the generic parameters of all structs, and then the fields of structs and their types, and the generic parameters, parameters and return types of functions. Every generic struct that is used with complete arguments gets an [instance](struct-instances.md#instances-of-generic-structs).
3. **Parse the variable declarations** of modules, so that code can refer to them.
4. **Parse the executable parts**: function bodies and module-level statements.

The first three steps only change the program structure. Only step 4 creates AST nodes. Every name that is used in an expression can then be resolved and checked, wherever it is defined.

## Registering definitions

| Construct | Registered with | Path |
|---|---|---|
| Module | `add_module_definition` | path of the enclosing module, `::`, name |
| Struct | `add_type_definition` | path of the module, `::`, name |
| Function in a module | `add_function_to_module` | path of the module, `::`, name |
| Method | `add_function_to_type` | path of the struct, `::`, name |
| Constructor, destructor | `add_function_to_type` | path of the struct, `::constructor` or `::destructor` |

- A module that is opened again is not registered twice: its contents are added to the existing module.
- A module, struct or function with the path of a definition of another kind is reported at the later one. It is still registered, so that code that uses it gives no further errors. See [Name conflicts](../../language/modules.md#name-conflicts).
- The path of the global module is empty. Names in the global module have no prefix: `d`, not `::d`.
- The primitive types and `string` are registered in the global module when the program structure is created.
- Each definition keeps a pointer to its part of the code map in `related_token_capture`.
- Module-level statements, including conditionals and loops, are collected in source order in `module_statements` of the module.
- A statement in a struct is a field, which is parsed in step 2. Every other construct that is not a method is an error.

`program_structure` is the only place that stores definitions and looks them up. Methods that start with `get_` expect a full path. Methods that start with `find_` expect a path as it is written in the source, and the path of the module in which it is used. The order of the search is defined in [Name lookup](../../language/modules.md#name-lookup).

### Functions with the same name

Functions can have the same path if their parameter types differ. All of them are ordinary definitions: `module_definition` keeps all its functions, and `type_definition` all its methods. The table of paths in `program_structure` therefore refers to a list of functions for each path.

- A lookup by name gives all functions with that name from the first struct or module that has one. Functions from different places are never combined, because the first match is used.
- The expression parser passes this list to `choose_function` of the [type checker](../type-checker.md#choosing-a-function), after the arguments of the call have been parsed. Whether a private method can be used is checked for the method that is chosen.
- Whether the parameter types differ is checked with `has_same_parameters`, when the signatures of all functions are known. If they do not, the later function gives the error, and calls use the first one.

## Fields

`struct_parser::parse_fields` adds the fields of a struct to its `type_definition`. This is done for all structs after their generic parameters, and before the first signature. Each statement in the struct must be a type, a name and an optional default value. The default value is a [constant expression](type-expressions.md#constant-expressions), and its AST node is stored in `variable_expression`. `is_private` tells whether the field is private. A `function_definition` has the same flag.

A field that cannot be used is reported and left out. This includes a field that would make the struct contain itself, which is found with `contains_by_value`: the last field of the circle gives the error.

A struct can be used as the type of a field before its own fields are known. `struct_parser::finish_layout` therefore calculates the offsets again when the fields of all structs are known. It also reports fields and structs that are too large. Sizes never overflow: they stop at `largest_size`.

## Functions

`function_parser::parse` fills a registered `function_definition`. Parsing the same function again replaces the earlier result:

1. **Name**: it must be a valid identifier. A method cannot have the name of a field of its struct, and a function cannot have the name of a variable of its module.
2. **Generic parameters**: see [Generic parameters](#generic-parameters). They can be used in the rest of the signature and in the body.
3. **Parameters**: the range between the parentheses is divided at each `,` that separates two parameters. Each part consists of a type, a name and an optional default value. A `<` before the `=` belongs to the type, and after it to the default value, where it is a comparison or a shift.
4. **Return type**: without a `->`, `has_return_type` is `false` and `return_type.is_void()` is `true`.
5. **Body**: `body_parser` converts `child_results` into a list of AST nodes, stored in `ast`.

`parse_signature` does steps 1 to 4, and `parse_body` does step 5. Pass 2 first parses the signatures of all functions and then the bodies, so a body can call any function. `parse` does both for a single function.

`parse_signature` and `parse` return `false` if the name, a parameter or the return type is invalid. The error has then already been logged, and the body is not parsed.

A default value is a [constant expression](type-expressions.md#constant-expressions). Its AST node is stored in `default_value` of the parameter, which is empty if there is none. The parser does not check whether the value fits the type of the parameter; that belongs to the checks of complete code, see [Type checker](../type-checker.md#scope).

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
