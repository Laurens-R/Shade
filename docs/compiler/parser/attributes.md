# Attributes and external functions

How the parser handles [attributes](../../language/attributes.md) and [external functions](../../language/functions.md#external-functions).

**Each attribute has a class of its own, in its own `.cpp` and `.hpp` file.** Everything that the parser knows about one attribute is in that file, and no file contains two attributes. This is the same division as for the [checks of the code analysis](../code-analysis.md).

| Part | Knows |
|---|---|
| [`attribute_parser`](#steps) | How every attribute is written, stored and checked. It never names an attribute, an argument or a platform, except for the example in the error for an argument without a name. |
| [one class for each attribute](#the-attributes-that-exist) | The rules of that attribute |
| `all_attributes.hpp` | The list of those classes, and nothing else |
| later steps, such as the emitter | What an attribute means. They only ask for its `kind`. |

That a declaration has an attribute says nothing by itself. In particular, it does not make a function external.

## What is stored

`type_definition`, `function_definition` and `variable_definition` each have `attributes`: a list of `attribute_instance`, in the order of the source. It exists for every kind of declaration that can have attributes, also where no existing attribute fits yet.

| Field of an `attribute_instance` | Contents |
|---|---|
| `kind` | Which attribute it is, as an `attribute_kind`. `unknown` if there is none with this name. |
| `name` | The name after the `@`, such as `external_c`. Only for errors: all other code uses `kind`. |
| `arguments` | A list of `attribute_argument`, in the order of the source. An argument that the parser fills in comes last. |
| `token_index` | The position of the `@`, which `error_marker` needs |
| `type` | The [type between the parentheses](#a-type-as-the-argument). Empty if the attribute has none, or if it is wrong. |
| `is_valid` | Whether it exists, fits the declaration and can be combined with the attributes before it. Step 1 decides this once, and step 3 only reads it. |

| Field of an `attribute_argument` | Contents |
|---|---|
| `name` | The name before the `=`, such as `library`. Empty if it is missing. |
| `value` | The value as text. For a string, the text without quotes. For an integer, `bool` or enum value, the result of the calculation. Empty if the value could not be determined. |
| `type` | The type that the value has by itself, such as `string`, `bool`, `i64` or `f64`. Empty if it is not known. |

`find_argument` of an `attribute_instance` gives the argument with a name, or nothing.

## The attributes that exist

| Attribute | Class in `compiler/frontend/parser/parsing/attributes` | Can be used for | Where its meaning is used |
|---|---|---|---|
| `@external_host` | `external_host_attribute` | `function` | `external_function_emitter` |
| `@external_c` | `external_c_attribute` | `function` | `function_parser` and `type_checker` for the types of C, and `external_function_emitter` |
| `@macro` | `macro_attribute` | `function`, `method`, `constructor` | `macro_circle_check` for a [macro that calls itself](../code-analysis.md#macros-that-call-themselves), and `bytecode_emitter`, which copies it to a [property of the function](../code-generation/bytecode.md#functions) |
| `@preserve` | `preserve_attribute` | `function`, `struct_type` | `preserved_definitions`, which [passes it on](../code-generation/code-organisation.md#preserved-definitions) to everything that is used. `bytecode_emitter` copies the result to a [property of the function](../code-generation/bytecode.md#functions), and `type_list_emitter` to the [description of the struct](../code-generation/objects-and-ownership.md#in-the-bytecode). |
| `@test` | `test_attribute` | `function` | `test_use_check` for a [test that is used](../code-analysis.md#checks-in-the-first-version), and `bytecode_emitter` for the [list of tests](../code-generation/bytecode.md#parts-of-a-program) |
| `@alias` | `alias_attribute` | `struct_type` | see [Aliases](aliases.md) |

| Other files in that folder | Contents |
|---|---|
| `all_attributes.hpp` | `using all_attributes = std::tuple<external_host_attribute, external_c_attribute, macro_attribute, preserve_attribute, test_attribute, alias_attribute>;` |
| `attribute_properties.hpp` | The [properties](#properties) that each class has |
| `attribute_target.hpp` | The [targets](#targets) |
| `attribute_context.hpp` | What a [function of a class](#functions) gets: the tokens, the ranges, the attributes of the declaration, the function that is declared, and the `compile_context` for errors |
| `external_declaration` | What `@external_host` and `@external_c` have in common, see [External functions](#external-functions) |

The `excluded_kinds` of `macro_attribute` are `external_host` and `external_c`. Its `check_declaration` reports `main` in the global module, because no call in the source could be replaced by its code. The parser never puts the body of a macro anywhere else: that is done by the [optimizer](../optimizer.md#macros).

`preserve_attribute` has the same `excluded_kinds`, and no functions of its own. It is therefore only a `.hpp` file. `main` can have it. It always stays, but [what it uses](../../language/attributes.md#what-is-preserved-with-it) is then preserved too.

The `excluded_kinds` of `test_attribute` are `external_host`, `external_c`, `macro` and `preserve`. Its `check_declaration` reports a function that [cannot be a test](../../language/attributes.md#tests): one with parameters, generic parameters or a return type, and `main` in the global module.

`attribute_kind` is in `compiler/frontend/meta/attribute_kind.hpp`, because it is stored and later steps need it. The classes are only used by the parser.

### Properties

Each class has a constant `properties`, which `attribute_parser` uses for the rules that every attribute has:

| Property | Contents |
|---|---|
| `kind`, `name` | The attribute, and its name in the source |
| `targets` | The kinds of declarations that can have it, as a set of `attribute_target` |
| `arguments` | For each argument: its name, the type that the value must have, and whether it is required |
| `excluded_kinds` | The attributes that the same declaration cannot have. It is enough if one of the two names the other, so that a new attribute does not change the file of an existing one. |
| `can_be_repeated` | Whether a declaration can have it more than once. The class then decides itself what must be different. |
| `needs_type` | Whether it has a type between the parentheses instead of arguments |

A `static_assert` in `all_attributes.hpp` checks that each `attribute_kind` except `unknown` has exactly one class, in the same order, and that no two have the same name.

An argument can never be an empty text or null. An attribute that needs that gets a property for it when it is added.

### Functions

A rule that only one attribute has is a function of its class. A class only has the functions that it needs. `attribute_parser` finds them during compilation of the compiler, so there are no empty or virtual functions.

| Function | When it is called | Used by |
|---|---|---|
| `check_declaration` | In step 1, after all attributes of the declaration are known. Only once for an attribute that is repeated. | `external_host_attribute` and `external_c_attribute`: [the declaration of an external function](#external-functions). `macro_attribute`: the function is not `main`. `test_attribute`: the function can be a test. |
| `check_argument` | In step 3, for each argument that exists, and has a value of the right type that is not empty | `external_c_attribute`: the `platform` is one of the names in [`shared/platform.hpp`](../code-generation/external-functions.md#platforms) |
| `complete` | In step 3, after all arguments of the attribute, if each of them has a name | `external_c_attribute`: adds the `name`, and compares the platform with the attributes before it |
| `complete_struct` | In step 2, after the fields of the struct and the type between the parentheses | `alias_attribute`: the [original type](aliases.md#the-original-type) |
| `check_methods` | In step 3, when the signatures of all functions are known | `alias_attribute`: the constructors and the destructor |

They are only called for an attribute that `is_valid`.

If `name` of `@external_c` is left out, it is added with the name of the function in Shade, without the path of its module. A later step therefore always finds the `library` and the `name`.

### Targets

`definition_parser` knows what it registers, and passes the `attribute_target`. `attribute_parser` does not look at the definition itself.

| `attribute_target` | Declaration |
|---|---|
| `function` | a function in a module, with or without a body |
| `method`, `constructor`, `destructor` | the same in a struct |
| `struct_type`, `enum_type` | a struct or enum |
| `field` | a field of a struct |
| `module_variable` | a variable or constant of a module |
| `module` | a module. The [language](../../language/attributes.md) does not allow an attribute there, so no attribute has it as a target. It only exists for the error. |

Each target also has its text for the errors, such as `a function in a module`. An attribute with several targets gives all of them, as in "can only be used for a function in a module or a method".

### Adding an attribute

1. **Specification**: describe it in [Attributes](../../language/attributes.md), with its errors.
2. **Name**: add it, and the names of its arguments, to `spelling::attributes`.
3. **Kind**: add it to `attribute_kind`.
4. **Class**: add its own `.cpp` and `.hpp` file in `compiler/frontend/parser/parsing/attributes`, with its `properties` and the functions that it needs, and add the class to `all_attributes`. If it has no functions, the `.hpp` file is enough, as for every struct that only holds data.
5. **Meaning**: the step that uses the attribute asks for its `kind`. A rule that needs the bodies of functions belongs in the [code analysis](../code-analysis.md), in a check of its own.
6. **Tests**: add its own file in `tests/parser/attributes`.

`attribute_parser` and the files of the other attributes do not change.

## Steps

The code map contains the attributes [before their declaration](code-map.md#constructs-per-scope), in the same list. `attribute_parser` works in two of the steps of [pass 2](definitions.md#pass-2-program-structure-and-ast):

1. **Step 1, registering**: all attributes directly before a declaration are connected to it. For each one, the first of these that is wrong gives an error: the name exists, it is not given twice, it fits the target, and it does not exclude an attribute before it, or the other way around. The result is stored in `kind` and `is_valid`. An attribute that can be repeated is not checked for being given twice here. After that, `check_declaration` is called.
2. **Step 3, declarations**: the arguments are parsed, after the constants of modules are known and before the signatures of functions. They are compared with the properties if the attribute is valid, followed by `check_argument`, and are otherwise only stored. After that, required arguments that are missing are reported, and `complete` is called.

The content between the parentheses is divided at each `,` outside brackets. Each part is a name, a `=` and a value. The value is parsed as a [constant expression](type-expressions.md#constant-expressions), in the module that contains the declaration. The value of a `string` argument is calculated with [`evaluate_string`](../type-checker.md#constant-strings). A number or `bool` alone is not converted to a `string` here: the argument then has the wrong type. A [constant](constants.md) can be declared anywhere in its module, as for a default value.

- An attribute with an error is still stored, with what is known of it.
- Two `@external_c` attributes are only compared if the platform is certain in both: every argument has a name, and the platform exists. Without a `platform` in both, they are also the same.
- An error in an attribute marks the declaration after it with `has_errors`, although its position is before that declaration. Without a declaration, it marks the definition around it, as described in [Definitions with an error](ast.md#definitions-with-an-error).
- An instance of a generic struct or function has the attributes of its template. They are not parsed again.

### A type as the argument

An attribute with the property `needs_type` has one type between the parentheses, as in `@alias(u32[4])`. `attribute_parser::complete_struct` parses it, and stores it in `type` of the `attribute_instance`.

- This is done in step 2, by `struct_parser::complete_fields`, because the type can determine the layout of the struct. The names of the attributes are therefore already in `type_definition` after step 1. Only a struct can have such an attribute.
- The tokens between the parentheses must be exactly one type. `type_expression_parser::parse_complete` gives the errors, as for every other type.
- Step 3 skips the attribute, also if it is not valid. The type is no value, so parsing it as one would give a second error.

## External functions

An external function is an ordinary `function_definition` with `is_external`, and is registered with `add_function_to_module`. `function_parser::parse_signature` parses it as every other function. Overloading, default values, `private`, name conflicts and [use as a value](../function-values.md) therefore need no rules of their own.

The declaration must fit the attribute. Each rule is in the file that it belongs to:

| Rule | File |
|---|---|
| It has no body, and is not `main` | `external_declaration`, which both classes use |
| A function without a body has one of the two attributes | `external_declaration`, called by `definition_parser`, because no attribute is there to check it |
| It is declared with `func`, without `ref` | `external_host_attribute` |
| It is declared with `ref func` | `external_c_attribute` |

Only the first rule that is broken gives an error: first `main`, then the body, then the `ref`.

- It has no body: `ast` is empty, and `parse_body` is not called. A later step finds the implementation through `attributes`.
- `is_external` is `true` for every function without a body, also if its attribute is missing or wrong, so that calls give no further errors.
- For `external_c`, the type checker checks each parameter and the return type with [`check_external_type`](../type-checker.md#types-of-external-functions).
- Generic parameters do not match the rule for an external function in the code map, so they give a general error.
- `...` is a token of its own. `parse_signature` accepts it as the last part between the parentheses, and sets `has_variable_arguments`. It is not in the list of parameters.
- An argument for `...` is parsed as every other one. The parser then asks [`get_variable_argument_type`](../type-checker.md#types-of-external-functions) for its type, and adds a `conversion` node if that is another type. Later steps therefore need no rule for it.

A function with a body and `external_host` or `external_c` is an ordinary function with an error. Its signature and body are still parsed.

## Errors

| Error state in the specification | Found by | Logged at |
|---|---|---|
| Unknown attribute, Attribute is given twice, Attributes do not fit together, Attribute does not fit the declaration | step 1 | the name of the attribute; for two attributes, the later one |
| Attribute is given twice, for the same platform | step 3, because the arguments must be known | the name of the later attribute |
| Unknown platform | step 3 | the argument |
| Wrong place of `...` | step 3, with the signature | the `...` |
| Too many values for C | step 3 for the parameters, and at the call for the arguments | the first one that is too many |
| Argument for `...` without a type, Argument for `...` cannot be exchanged | the call | the argument |
| Function with `...` as a value, C function with a `T[n]` as a value | the use | the name of the function |
| Attribute in the wrong place | step 1, if no declaration follows in the same scope | the `@` |
| Argument without a name, Argument is given twice, Argument is not constant, Wrong arguments, Empty argument | step 3 | the argument, or the name of the attribute if an argument is missing |
| Missing type | step 2 | the name of the attribute |
| Missing body | step 1, for a function without a body and without one of the two attributes | the name of the function |
| External function with a body | step 1 | the name of the function |
| Wrong declaration of an external function | step 1 | the `ref`, or the `func` if the `ref` is missing |
| External `main` | step 1 | the name of the function |
| Macro `main` | step 1 | the name of the function |
| Macro calls itself | the [code analysis](../code-analysis.md#macros-that-call-themselves) | the call in the macro |
| Array or string from C, Array without the layout of C, Type cannot be exchanged | step 3, with the signature | the type |

## Tests

`tests/parser/attributes` has a file for what all attributes have in common, and one for each attribute after the first two. `macro_attribute_tests.cpp` tests:

- `@macro` before a function, method, constructor, `private` function, generic function and a `main` outside the global module, and in an instance
- the error for `main` in the global module
- the error before a destructor, struct, enum, field and variable of a module
- the error together with `@external_host` and `@external_c`, in both orders. For a function without a body, that is the only error.
- the error for an argument, and for `@macro` twice
- a function without a body that only has `@macro`, which misses its body

`preserve_attribute_tests.cpp` tests:

- `@preserve` before a function, `private` function and generic function with its instances, and together with `@macro` in both orders
- `@preserve` before a struct, a generic struct with its instances, and a struct with `@alias` in both orders.
- the error before a method, constructor, destructor, enum, field and variable of a module. For a method, also in a struct that has `@preserve` itself.
- the error together with `@external_host` and `@external_c`, in both orders
- the error for an argument, and for `@preserve` twice
