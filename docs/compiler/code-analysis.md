# Code analysis

The code analysis checks a complete program after the parser: whether it is correct, and whether it is safe. It walks once through the program structure and the AST of each body, and runs all checks during that one walk.

The rules themselves are in the [language specification](../language/readme.md). This document describes how the compiler checks them.

## Scope

| Subsystem | Question | Example |
|---|---|---|
| Parser | Is this written correctly, and what does each name mean? | a missing `;`, an unknown name |
| [Type checker](type-checker.md) | What does a type rule say about these types? It never logs and never walks through code. | can an `i32` be converted to a `string`? |
| Code analysis | Is this complete program valid? | does every path return, does this value fit the variable that it goes to |

- The code analysis has no type rules of its own. It decides *where* a rule must hold, and asks the type checker *what* the rule is.
- An error that the parser already reports stays in the parser, and is not checked again.
- The first version only gives errors that the specification describes. The code analysis gives no warnings. The only one is for a [macro of which a call stays](optimizer.md#macros).

## Place in the compiler

```text
tokens ──> parser ──> program structure + AST ──> code analysis ──> code generation
                                                       │
                                                       └──> errors in compile_context
```

`compiler::compile_from_source` runs it after `second_parsing_pass`, also if the parser has logged errors: everything without `has_errors` can still be checked, so the user sees more errors at once. Code generation only starts if there are no errors at all.

## Overview

| Part | Responsibility |
|---|---|
| `code_analyzer` | The entry point. Contains the list of checks, and decides which definitions are analyzed, in which order. |
| `code_walker` | The only code that walks through an AST. Knows the order in which code is executed, and tells the checks what happens. |
| `flow_tracker` | Keeps what may be true at the current point in the code, over all branches and loops. |
| `analysis_context` | What all checks share: the current definition, the type checker, the flow tracker, and logging. |
| The checks | One class for each kind of check, in its own `.cpp` and `.hpp` file. |

A check never walks through the AST itself. This keeps the number of walks at one, whatever the number of checks is.

## Checks

A check is a class that handles one or more *events*. It only has the methods for the events that it needs:

```cpp
/// Every path of a function with a return type must end with `return` or `exit`. See /docs/language/functions.md#return-type.
class return_path_check {
    private:
        analysis_context &p_context;

    public:
        explicit return_path_check(analysis_context &context);

        void on_function_end(const function_definition &function);
};
```

### Events

| Event | When | Receives |
|---|---|---|
| `on_module_statements_start` | Before the module-level statements of all modules together | the modules |
| `on_function_start` | Before the body of a function | the function |
| `on_function_exit` | At each `return`, and at the end of the body if it can be reached. Not at an `exit`. | the function and the place |
| `on_function_end` | After the complete body | the function |
| `on_node` | At a node with one of the types in `node_types` of the check | the node |
| `on_value_use` | When a value goes somewhere, see [Uses of a value](#uses-of-a-value). Returns whether the check reported an error. | a `value_use` |
| `on_variable_use` | When a variable, parameter or field of `this` is read, assigned, moved or declared, see [Uses of a variable](#uses-of-a-variable) | a `variable_use` |
| `on_moved_target_part` | When the value of an assignment moves a field or element that the target uses, such as `x.next` in `x.next.value = take(<- x.next);` | the node that is moved |
| `on_this_use` | When `this` is used as a whole: `this` itself, but not `this.x`, and a call to a method of `this` by its name only | the node |
| `on_remembered_use` | At the end of a loop, for a use of a fact that an earlier pass may have set, see [Loops](#loops) | a `remembered_use`: the fact and the node |
| `on_program_end` | After all code | |

`on_value_use` and `on_variable_use` exist because most checks do not need nodes, but what those nodes mean. The walker determines that once. Otherwise every check would have to find out by itself that a declaration, an argument and a `return` all give a value to something.

An event is added to the walker together with the first check that needs it.

### Uses of a value

A `value_use` contains:

| Field | Contents |
|---|---|
| `value` | The node of the value itself, without the `move` node around it |
| `node` | The node that a conversion must be added to: `value`, or the `move` node around it |
| `type` | The type that is required. Empty if the value goes nowhere, or if the type is only known in an instance. |
| `operation` | The operator |
| `place` | The kind of place, as a `value_place` |

The type and the operator depend on the place:

| Place | Required type | Operator |
|---|---|---|
| declaration, assignment | the type of the target | as written. The value of a compound operator is an operand, because the parser has checked its type. |
| field in an initializer list | the type of the field | as written |
| argument | the type of the parameter | `<-` for a `move` node, and otherwise that of [Passing arguments](../language/functions.md#passing-arguments) |
| element of an array list | the type of the elements | as for an argument |
| default value of a parameter or field | the type of the parameter or field | as for an argument. The parser has checked the operator that is written. |
| `return` | the return type | as for an argument. `move_source_check`, `value_copy_check` and `reference_target_check` know that a local variable is moved. |
| exit code | `i32` | `=` |
| variable of a `foreach` | the type of the variable | `=` or `:=`, see [foreach](parser/bodies.md#foreach) |
| captured variable of a lambda | the type of the field | as in the AST |
| value that goes nowhere, such as a statement or an operand. An operand of a [calculation with arrays](parser/simd.md#calculating-with-arrays) has a place of its own, `array_operand`. | none | none |

The checks for a `value_use` run in a fixed order. The first one that reports an error stops the others for that value, so that `i32 a = null;` gives one error and not two. `on_value_use` returns whether it reported one.

- The variable of a `foreach` gets an element, which has no node in the AST. The walker makes a temporary `subscript` node for it. The elements of a temporary array are those of a variable, because the array [exists until the loop ends](../language/statements.md#foreach).
- The type of a captured variable follows from the variable, so only whether it can be copied is checked.
- An argument without a parameter goes nowhere. `call_argument_check` reports it.

### Uses of a variable

A `variable_use` contains the action and the node. The node has the [identity](parser/ast.md#ast-nodes) of the variable.

| Action | When |
|---|---|
| `read` | The variable is used in any other way. Also if only the value that a reference refers to changes. |
| `moved` | It is the value after `<-`, or in either branch of a `? :` there. This includes reading it. |
| `assigned` | The variable itself gets a new value |
| `declared` | It is declared, with or without an initial value, or as the variable of a `foreach` |

| Code | Uses, in this order |
|---|---|
| `a = b;` for a plain value, `a := b;` | `b` read, `a` assigned |
| `a = b;` for a `ref`, `ptr` or dynamic array | `b` read, `a` read |
| `a += b;` | `a` read, `b` read, and then `a` assigned, or read again if it is a reference |
| `a++` | `a` read, and then assigned if it is not a reference |
| `a.x = b;`, `a[0] = b;` | `a` read, `b` read |
| `i32 a <- b;` | `b` moved, `a` declared |

- `type_checker::changes_variable` tells whether an operator changes the variable itself. For a type `T`, that is only known in an instance. In the template, it counts as a plain value, so that there is no error that may not hold for every type.
- The assignment itself comes after the value, so a reference that is moved in the value cannot be used to store it: `a = f(<- a);` is an error for an `owned ref`.
- While the walker walks through the value of an assignment, it remembers which variables were read in the target. A `moved` use of one of them has `is_used_in_target`. If the target is a complete variable, it is not such a use.
- It also remembers the fields and elements that were read in the target. If the value moves one of them, that is `on_moved_target_part`. `written_place` compares them as they are written, so another path to the same object is not found.
- `this.x` is a use of the field `x`, the same as `x`. In `other.x`, only `other` is used.
- The fields in an initializer list, and those of a lambda, belong to a new value. They are not a use.
- Everything that a lambda captures is used at the `lambda` node. An error has the position of the first use in the lambda, or of the name in the capture list.

### Checks in the first version

| Check | Error states in the specification | Uses |
|---|---|---|
| `return_path_check` | Missing `return`, reported at the `}` of the function | flow |
| `moved_variable_check` | Use of a moved variable, move of a variable, field or element in the target | flow, moved part of a target |
| `constructor_field_check` | Field without a value | flow |
| `constant_field_check` | `const` field is given twice | flow |
| `null_value_check` | `null` without a type, `null` for a type that cannot be null | value |
| `move_source_check` | Move of a `const`, move between different kinds, move without a zero value | value, variable, program |
| `ownership_check` | New object without an owner, returned array without an owner, argument is not moved | value |
| `reference_target_check` | `ref` to a temporary value, reference to another type, reference to a `const` without `const` | value |
| `value_copy_check` | Struct or array cannot be copied, returned value cannot be copied, copy in a capture list | value |
| `value_type_check` | No automatic conversion, argument does not convert, returned value has another type, invalid exit code, invalid variable of a `foreach` | value |
| `call_argument_check` | Wrong number of arguments | node |
| `released_object_check` | Use of a released object, only for the value after [`return`](../language/structs.md#using-a-released-object) | value |
| `module_variable_check` | Function uses a variable without a value, if it is certain | flow, node, variable, program |
| `macro_circle_check` | Macro calls itself | node, value, program |
| `array_calculation_check`, added for [SIMD](parser/simd.md#calculating-with-arrays) | Calculation with arrays in another place. It runs before `null_value_check`. A branch of a `? :` is no use of a value, so that needs the node. | value, node |
| `constant_method_check` | Method changes a `const` | node, value, variable, program |
| `test_use_check`, added for [tests](../runtime/testing.md) | Test is used, at each call and each use as a value | node |

The checks for a value are in the order in which they run.

### Adding a check

1. Verify that the error state is in the specification.
2. If it needs a new type rule, add that to the type checker, with its tests.
3. Add the class to `compiler/frontend/analysis/checks`, with a comment that refers to the rule.
4. Add it to the list in `code_analyzer.cpp`, and the files to `CMakeLists.txt`.
5. Add its tests to `tests/analysis`.

The walker does not change, unless the check needs an event that does not exist yet.

## The walk

### From event to check

The list of checks is known at compile time:

```cpp
using all_checks = std::tuple<return_path_check, moved_variable_check, /* ... */ module_variable_check>;
```

`code_walker` is a template with this list. For each event, it calls the checks that have a method for it, selected with `if constexpr`. For `on_node`, it also compares the type of the node with `node_types` at compile time, because the walker has a separate case for each node type.

- There are no virtual calls and no lists of listeners. A check costs nothing for an event that it does not handle.
- The checks are ordinary classes with their code in a `.cpp` file. Only the walker is a template, and it is instantiated once, in `code_analyzer.cpp`.
- A `static_assert` verifies that every check handles at least one event.

### Order

The walker follows the order in which the program runs, and not the order of the lists in the AST:

| Construct | Order |
|---|---|
| operator, call, subscript | from left to right, as in [Order of evaluation](../language/expressions.md#order-of-evaluation) |
| assignment | the parts of the target, the value, and then the assignment itself |
| `&&`, `\|\|` | the left operand; the right one is a branch that may be skipped |
| `? :` | the condition, and then two branches |
| `if` with its `else if` and `else` | each condition, with a branch for its body |
| `while` | condition, body, back to the condition |
| `for` | initializer, condition, body, update, back to the condition |
| `foreach` | the array, the variable, body, back to the variable. If the array is a variable, it is read again before each pass, because its [length](../language/statements.md#foreach) is. A string is only read once. |

- The nodes of an `else if` and `else` follow the `if` in the same list, see [AST nodes](parser/ast.md#ast-nodes). The walker handles them together.
- A `sizeof` is never executed, so nothing in it counts as a use.
- The body of a [lambda](parser/lambdas.md) is a function of its own. At the `lambda` node, only the captured variables are used.

### Which code

| Order | Code |
|---|---|
| 1 | Default values of fields and parameters |
| 2 | Module-level statements of all modules together, in the [order of the source](parser/definitions.md#module-level-statements) |
| 3 | Functions and methods that are not an instance, including templates and generated functions |
| 4 | Instances of functions, and the used methods of instances |

The default values are also analyzed in that order: first those of templates and ordinary definitions, and then those of instances. An instance shares its default values with the template, but `T a = 5;` needs another conversion for each type. `code_analyzer` therefore gives each instance a copy first. An error marks the field or parameter, and its struct or function. The default values of an instance of a function are only analyzed if it is used.

Skipped: everything with `has_errors`, and the body of an external function, which has none.

A template is analyzed too, because an error that does not depend on a generic parameter must be [reported at the declaration](../language/generics/using-parameters.md#when-errors-are-found), also if the template is never used. The type checker answers `depends_on_generic` for the rest, which is not logged. If a template has an error, its instances take over `has_errors` and are skipped, so the same error is not repeated for each type. A function that was [generated](generated-definitions.md) in an instance, such as a lambda, belongs to that instance, and takes over `has_errors` from the function around it.

## Control flow

Some checks depend on the path that the program takes. Shade has no `goto`, so the AST itself already has the structure of all paths. A separate control flow graph is not needed.

### Facts

`flow_tracker` keeps a set of *facts*, each a single bit that means "this may be true here":

| Check | One fact for each | Set | Cleared | Error |
|---|---|---|---|---|
| `moved_variable_check` | parameter and local variable, and in module-level statements, variable of a module | when it is moved | when it gets a value, or is declared | a use while it is set |
| `constructor_field_check` | field without a zero value | at the start of the constructor | when it is assigned | a use of the field or of [`this` as a whole](../language/structs.md#fields-in-a-constructor), or the end of the constructor, while it is set |
| `constant_field_check` | `const` field | when it is assigned | never | an assignment while it is set |

An error about `this` as a whole, or about the end of the constructor, names all fields that miss a value there. Each `return` with fields that miss a value is an error.

A variable of a module that is moved in a function, and a captured variable that is moved in a lambda, get their [zero value](../language/types/references.md#moving) and have no fact. `move_source_check` verifies that their type has one.

A `const` field or variable has no such move at all: `move_source_check` reports it. A field that misses its value in a constructor is only reported by `constructor_field_check`, also if it is moved and its type has no zero value.

A variable that has a fact also gets its zero value if [other code can still reach it](../language/types/references.md#moving). If its type has none, `move_source_check` remembers the move. It reports it at `on_function_end` if a lambda in that function captures the variable by reference and it is not a reference itself, and at `on_program_end` if a function uses the variable of the module. Only then is all code that could reach it known. A local variable or parameter after [`return`](../language/statements.md#return), or in a branch of a `? :` there, is such a move too.

A check asks for its facts at the start of a function. The facts of all checks are next to each other in one array of bits, so combining two paths is a single `or` over that array, whatever the number of checks is.

`flow_tracker` also keeps whether the current point can be reached at all. `return_path_check` only needs that: it is an error if the end of a function with a return type can be reached.

For `module_variable_check`, it also tells whether *every* path comes to the current point (`is_always_reached`). That is not so inside a branch, in the body of a loop that may be skipped or left before that point, or after a `return`, an `exit` or an endless loop that a path before it can come to.

### Branches

| Moment | What happens |
|---|---|
| Start of a branch | The facts are saved |
| End of all branches | The facts of every branch that reaches its end are combined with `or`. If there is no `else`, the path without a branch counts as well. |
| `return`, `exit`, `break`, `continue` | The rest of the block cannot be reached. `break` and `continue` first add their facts to those of the end and the next pass of the loop. |

Code that cannot be reached is still walked, because its types must be correct. It gives no errors about facts.

### Loops

What happens at the end of a loop is also true at the start of the next pass:

```shade
while (has_more()) {
    print(a.value);     // error: a may have been moved in the previous pass
    b <- a;
}
```

The usual solution is to walk through the body again until nothing changes. That multiplies for loops in loops. It is not needed here, because a fact can only be set, be cleared, or stay the same. For each loop around the current point, the tracker therefore keeps a second bit for each fact: whether the value from the start of the pass may still be unchanged here.

1. At the start of the loop, all these bits are on. Setting or clearing a fact turns its bit off. Branches combine them with `or`.
2. If a fact is used while its bit is on, the use is remembered with the loop.
3. At the end of the body, together with every `continue`, the facts are known that go to the next pass. The first remembered use of each of them is an error, and is passed to the checks with `on_remembered_use`.
4. After the loop, a fact is set if it was set at an exit, or if it goes to the next pass and its bit was on at that exit.

The result is the same as with repeated walks, but every node is visited once.

- `while (true)` only ends through a `break`. Without one, the code after it cannot be reached. This is the only condition of which the value counts.
- The body of every other loop may run zero times.

## The complete program

`module_variable_check` needs to know what a called function does. It must not walk through that function for each call. While a function is walked, the check stores the module variables that it uses at points that [every path reaches](../language/modules.md#program-start), and all its calls, in the order in which they run. Of the module-level statements, it stores the calls, and between which calls each variable is declared. No AST is read again.

At `on_program_end`:

1. It finds the functions that *may not return*: those with an `exit` or an endless loop, and those that call such a function. In each function, everything after a call to one is not certain, and is removed.
2. Each function gets the variable with the last declaration of all variables that it certainly uses, directly or through the functions that it always calls. The variables are handled from the last declaration to the first, and passed on from a function to its callers. Each function gets a variable once, so recursion needs no special care.
3. A call in a module-level statement is an error if the variable of the called function is declared after that call. One call gives one error, at the call.

| Code | What the check does |
|---|---|
| Call to a function value or a lambda | Not followed, because it is not certain which function it is. It may not return either. |
| Creating a lambda | Not a call. A module variable that it captures as a copy is used. |
| Zero value of a struct with a constructor | A call to that constructor, also for the fields of a struct |
| Call to a destructor | Not in the source, so its uses are not reported. If any destructor of the program may not return, nothing is certain, and the check reports nothing. |
| External function | Uses no variables, and returns |
| Function with errors | Not certain, as a function value |
| Module-level call in a branch or loop | Checked: when it runs, the use is certain. A direct use of the variable there is an error as well. |
| Module-level call that cannot be reached | Not checked. This is so after an `exit`, or after a call to a function that never returns. |
| [Constant](parser/constants.md) | Has its value before the program runs, so it is not a use |
| `main` | Runs after all module-level statements, so its calls are not checked |

### Macros that call themselves

`macro_circle_check` finds each [macro](../language/attributes.md#macros) that calls itself, directly or through other functions. While a function is walked, it stores the called function and the position of each `function_call` node. A node with `is_function_value` is not a call, and neither is one without a known function. The constructors for a zero value are calls as well, because the language calls them [as if `()` was written](../language/variables.md#zero-value). `get_zero_value_constructors` of the type checker gives them.

It does not use the calls of `module_variable_check`. Those leave out what cannot be reached, and are removed if they are not certain. This rule is about every call that is in the code.

At `on_program_end`, if the program has a macro:

1. It divides the functions into groups that call each other in a circle. `circle_finder` in `shared/utils` does this, for a list of numbers that each lead to others. The `call_order` of the [optimizer](optimizer.md#files) uses the same class.
2. A group with a macro is an error. It is reported once, also if the group has several macros: at the first call that stays in the group, in the first of its macros that was analyzed. The error names the functions of the shortest way back: ``The macro `a` cannot call itself. It does so through `b`.``

| Code | What the check does |
|---|---|
| Call that cannot be reached | Counts, because it is in the source |
| Call to a constructor by the name of its struct | Counts, as every other call |
| Constructor that runs for a zero value | Counts: for a variable without a value, `T()`, a field at the start of a constructor, and the elements of a new array if `creates_elements` is true. The call is at the variable, the expression or the declaration of the field. |
| Constructor that runs for the zero value that a [move](../language/types/references.md#moving) leaves behind | Counts, at the value that is moved: for a field, an array element, a variable of a module in a function, and a captured variable in a lambda. For a local variable or parameter only if a lambda captures it by reference, which is known at `on_function_end`. These are the moves for which `move_source_check` requires a zero value, through `on_value_use`. Both checks use the same code to find them. |
| Destructor | Does not count, because it is not called in the source. The [optimizer](optimizer.md#macros) sees no circle either. |
| Call to a function value or a lambda, and creating a lambda | Does not count. The calls in a lambda belong to the lambda, and not to the function around it. |
| Default value | [Cannot contain a call](../language/functions.md#default-values) |
| Generic code | A template and each instance are functions of their own. An instance is not reported if its template already is. A circle that only exists for some types is reported at the place of use. |
| Function with errors | Has not been walked, so it has no calls |

### Methods that change a `const`

`constant_method_check` finds each call to a [method that changes its struct](../language/structs.md#methods-on-a-const-value) on a value that is `const`. The parser cannot do this: the body of the method may not have been parsed yet, and it can call other methods.

While a function is walked, the check stores:

- for a method: whether something in its own body changes the struct, and the methods that it calls on `this` or on a part of it
- for all code: each call to a method on a value that is `const`, with the position of the name of the method

No AST is read again. The type checker answers both questions about a value:

| Question | Method of the type checker |
|---|---|
| Is this value `const`, or a part of something that is? | `is_constant_variable`, which `check_target` and `check_reference` use as well |
| Is this value `this`, or a part of it? | `is_part_of_this`. It follows the same path as `is_constant_variable`: it stops at a `ref`, `ptr` or dynamic array, so both always have the same idea of a part. |

A method changes its struct in its own body if one of these is `this` or a part of it:

| Event | What is checked |
|---|---|
| `on_variable_use`: a field is assigned | The field. The first value of something new is not such a use, so a field in an initializer list does not count. |
| `on_node`: an assignment, a compound operator, `++` or `--` | The target, if it is not only the name of a variable. For `:=` and `<-`, the reference itself is a part too, as in `check_target`: `is_stored_in_this` tells this. |
| `on_node`: a `simd_store` | The array that it writes to, if that is a fixed one. The elements behind a `T[]` or `ptr` are no part of the struct. |
| `on_value_use` with `<-` | The value that is moved, also in a branch of a `? :` |
| `on_value_use` with a type that is a `ref`, `ptr` or `T[]` without `const` | The value, also in a branch of a `? :`, and the array in a `ptr(...)`. A string in a `ptr(...)` always gives a `const`. For a `ptr ptr`, a field with a `ptr` is a part as well. |
| `on_node`: a `foreach` | An element of the array, in the same way, if the variable is a `ref` or `ptr` without `const`. The element in the `value_use` does not show what it belongs to. |
| `on_value_use` for a captured variable | A field that is captured with `ref`. `this` itself does not count: what the lambda does with it does. |

At `on_program_end`:

1. "Changes its struct" is passed on from each method to the methods that call it on `this` or on a part. Each method gets it once, so recursion needs no special care. Each method remembers through which call it got it. The methods are handled in order of their distance to the change, so this is the shortest way.
2. Each stored call on a `const` to a method that changes its struct is an error, at the call: ``The method `move_by` changes the value that it is called on, and this is `const`.`` If the change is in another method, the error also names those in between: ``It does so through `move_by`.``

| Code | What the check does |
|---|---|
| Code that cannot be reached | Counts, because it is in the source |
| Lambda | Everything that it does with `this` belongs to `get_source_function`, the method around it. In its body, `this` is a `this_reference` as well, see [Lambdas](parser/lambdas.md#this). |
| Constructor or destructor | Is never called on a value, so it is not marked. Its own calls on a `const` field are checked. |
| Call to a function value | Is not a method. A lambda that changes `this` has marked the method that creates it. |
| `sizeof` | Is never executed, so nothing in it counts |
| Generic code | A template and each instance are methods of their own. Something in a template with a type that is not known does not count there: the instance decides. An instance is not reported if its template already is. An error that only exists for some types is reported at the place of use. |
| Method with errors | Counts as one that changes nothing, so that one mistake does not give a second error |

The errors belong to a function or module-level statement that has already been walked, as those of `macro_circle_check`.

## Results

### Errors

- A check reports through `analysis_context`, which sets `has_errors` on the definition that is analyzed. An error in an instance only marks the instance, and not the code that uses it, unlike an error of the [parser](parser/ast.md#definitions-with-an-error): that code has already been analyzed, and no code is generated after any error.
- An error in a module-level statement marks the module that contains the statement. The errors of all modules are logged together, in the order of the source.
- An error of `macro_circle_check` belongs to a function, but is only known at `on_program_end`. `analysis_context` therefore also remembers the function of such an error. It is then logged, and marks that function, as every other error in it.
- An error in a generated function also marks the function or module around it, see [Generated definitions](generated-definitions.md).
- The errors of a definition are collected, and logged in the order of the source. An error of a loop is only known at its end, and would otherwise come too late. The same error at the same place, found by a loop and by a loop around it, is logged once.
- One problem gives one error. After an error about a fact, that fact is cleared, so that not every following use of a moved variable is reported. `constant_field_check` is the exception: every assignment too many has to be removed, so each one is an error.
- An error in an instance is reported at the [place of use](parser/struct-instances.md#errors-in-an-instance), with the same `generic_use_scope` as in the parser.

### Conversions

If a value needs an automatic conversion, the AST must get a `conversion` node, or a literal must get the required type, see [Conversions](type-checker.md#conversions). The walk itself does not change the AST, because other checks are still looking at it. `value_type_check` therefore stores each conversion with its node, and `code_analyzer` applies them after the walk through that definition. If the definition has an error, they are not applied. For module-level statements, that holds for each module separately.

- `type_checker::get_conversion` gives the type after the conversion, and `value_converter` changes the AST. The parser uses the same class for operands.
- A conversion of a moved value goes around the `move` node. A literal in a `move` node gets the type itself, and so does that node.
- Before a literal gets another type, it is copied, because its parts can be shared with the value of a constant.
- The variable of a `foreach` gets no `conversion` node, because its element is not in the AST. Code generation compares the type of the variable with that of the elements, and converts each element if they differ.

## Changes to existing code

| Code | Change | Reason |
|---|---|---|
| `ast_node` | `variable`: the kind of variable and its index in the list of its owner, for a `variable_reference`, `variable_definition` and `member_access`. See [AST nodes](parser/ast.md#ast-nodes). | A node only had the name of its variable. An index can be used as a fact directly, without a lookup. |
| `function_definition` | `first_use`, for a function in an instance or an instance itself | An error is reported there. The queue of the instances had this position before, but is empty after the parser. |
| `function_definition` | `end_of_body`: the position of the closing `}` | A missing `return` is reported there. A generated function has no `related_token_capture`. |
| `generic_use_scope` | From `compiler/frontend/parser/parsing` to `compiler/frontend`. Its `create_use` also accepts a function. | The code analysis must not depend on the parser |
| `expression_parser` | Adding a conversion moved to `value_converter` in `compiler/frontend/meta` | The code analysis adds conversions too, and must not depend on the parser |
| `ast_node` | `set_type`: gives a node a type of its own | Used by the parser and by `value_converter` |
| `function_definition` | `get_source_function`: the function in the source, or its instance, that a generated function belongs to | An error in a lambda in an instance is reported where that instance is used |
| `variable_definition` | `name_position`, for a field in the source | A constructor that runs for the zero value of a field is reported there |
| `compiler` | Runs `code_analyzer` after the parser | |

## Source files

| File in `compiler/frontend/analysis` | Contents |
|---|---|
| `code_analyzer` | The list of checks, and the order of the definitions |
| `code_walker.hpp` | The walk. A template, so it has no `.cpp` file. |
| `flow_tracker` | Facts, branches and loops |
| `analysis_context` | What the checks share |
| `value_use.hpp`, `variable_use.hpp` | The data of the events |
| `created_zero_values` | Which nodes create a zero value. Shared by `module_variable_check` and `macro_circle_check`. |
| `left_zero_values` | Which moves leave a zero value behind. Shared by `move_source_check` and `macro_circle_check`. |
| `written_place` | Whether two variables, fields or elements are written in the same way, and their text for an error |
| `all_checks.hpp` | The list of checks, in the order in which they run |
| `checks/` | One `.cpp` and `.hpp` for each check, with the name of its class |

`compiler/frontend/analysis` uses `ast`, `lang` and `meta`. Nothing in those folders, or in `parser`, uses `compiler/frontend/analysis`.

## Performance

- Each AST node is visited once, whatever the number of checks and loops is. An extra check only adds the work for the events that it handles.
- The facts are bits in one array, which is reused for every function.
- Shared information, such as the variable and the required type, is determined once by the walker.

The [`benchmark` project](benchmarks.md) shows whether this is still the case, with the same large source:

| Measurement | Guideline | Measured on 2026-12-23 |
|---|---|---|
| all checks in one walk, compared with a separate walk for each check | at most half the time | 34% to 35% |
| all checks in one walk, compared with a walk without checks | at most 8 times as long | 6.4 to 6.6 times |
| loops nested 8 deep, compared with 1 deep and the same number of nodes | at most 25% longer | 21% to 23% |
| a source that is 10 times as large | at most 11 times as long | 10.6 to 10.7 times |

- The source is generated: about 50,000 lines without errors, with structs, methods, loops, lambdas, generics and calls.
- It is measured in a release build. The benchmark only shows numbers and never fails, because timings differ for each computer.
- The numbers are [guidelines](benchmarks.md#guidelines), and no strict limits. They are relative, so they can be compared between computers.

## Tests

The tests are in `tests/analysis`, with a file for each check, and `flow_tracker_tests.cpp` for the tracker without an AST. `analyzed_source` extends `parsed_source`, and also runs the code analysis.

- Every row in the table of error states has a test with the exact message and position, and one for valid code that is close to it.
- Each flow check is tested with `if`, `else if`, `else`, `? :`, `&&`, all loops, `break`, `continue`, `return`, `exit`, and loops in loops.
- An error in a template is reported once, also if there are several instances. An error that depends on `T` is reported at the place of use.
- One problem gives one error, also if several checks could report it.
- `macro_circle_check` is tested with each row of [its table](#macros-that-call-themselves), with a circle of one, two and three functions, with methods and constructors, with each kind of move that leaves a zero value behind and one that does not, with several macros in one circle, and with a circle without a macro, which is allowed. `circle_finder` has tests of its own.
- `constant_method_check` is tested with each row of the table in [Methods on a `const` value](../language/structs.md#methods-on-a-const-value), and each row of [its own](#methods-that-change-a-const). The value is a `const` variable, a `const ref`, a `const ptr`, a field of a `const`, an element of a fixed and of a dynamic `const` array, and the result of a call. The change is in the method itself, and one, two and three methods away, also with methods that call each other in a circle.

## Order of building

Each step is complete and tested before the next one:

1. The changes to `ast_node` and `function_definition`, with parser tests.
2. `code_walker`, `flow_tracker` and `code_analyzer`, with `return_path_check`.
3. The other flow checks.
4. The value checks and `call_argument_check`, and then the conversions.
5. `module_variable_check` and `released_object_check`.
6. The benchmark.
7. `constant_method_check`: first `is_constant_variable` and `is_part_of_this` in the type checker with their tests, then the check. After that, the existing programs in `tests/programs` that call such a method on a `const` are corrected, because they are not valid anymore.
