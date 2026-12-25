# Chains

`parse_chain` handles every `.`, `[ ]` and `( )` after a value, from left to right. Each part takes the node before it as child 0, so the result is a single operand in the list. A chain therefore binds more tightly than every operator, without a precedence of its own. A chain of more than 128 parts is an error. A chain inside an index or argument is counted separately.

```text
p.x           member_access "x"
              └─ variable_reference "p"

p.sum(1)      function_call "sum"
              ├─ argument: constant_value "1"
              └─ child:    variable_reference "p"

a.b[0].c      member_access "c"
              └─ subscript
                 ├─ argument: constant_value "0"
                 └─ child:    member_access "b"
                              └─ variable_reference "a"

p.action(1)   function_call ""
              ├─ argument: constant_value "1"
              └─ child:    member_access "action"
                           └─ variable_reference "p"
```

Every node in a chain has the type of its own result, which the next part uses. The [type checker](../type-checker.md) determines it, and decides whether a member, index or call is allowed:

| Part | Type of the result |
|---|---|
| field | the type of the field |
| method call | the return type of the method |
| `[ ]` on an array | the type of the array without its first `[ ]` or `[n]`. The modifiers belong to the elements, see [Arrays](type-expressions.md#arrays). |
| `[ ]` on a string | `char`, a value without an address |
| `[ ]` on a `ptr` | the type with one `ptr` less. A `const ptr` gives a `const` value. |
| `( )` on a value | the return type in its function type |

The members of an [instance](struct-instances.md#instances-of-generic-structs) already have their final types: the field `value` of a `box<point>` has the type `point`. In generic code, a value can have a type such as `box<T[]>`. `type_definition::fill_in_generics` then fills in the arguments of that value.

- The type of the value decides where the name is looked up. A `ref` and a `ptr` give the members of the struct they refer to. Numbers, strings, enums, arrays, functions and the result of an operator have no members.
- If that type is a generic parameter of the surrounding struct or function, the members are not known yet. The node then has no `related_type`, `related_type_expression` or `related_function_definition`, and neither has every member after it. The name can only be checked when the type is known, see [Generics](../../language/generics/using-parameters.md#when-errors-are-found). The same holds for indexing and calling such a value.
- A private field or method is an error outside the methods of its struct. Two instances of a generic struct are different structs. In a template, a private member of a `box<i32>` in a method of `box<T>` depends on `T`, so it is only checked for an instance.
- A method without parentheses is an error. So is a call to a method by its path, such as `m::c::f()`, outside that struct: there is no value that it works on.
- An index must be an integer. If it consists of constants, it must also be within the bounds if the array has a fixed size, and it cannot be negative. For a `ptr`, only the first of these holds. If the type of the index depends on a generic parameter, it is checked in the instance.
- The target of an assignment is a chain that starts with a name or `this`. If it contains a call, there must be a `ref` or `ptr` that is not `owned` in the result of that call or after it, see [Assignment](../../language/variables.md#assignment). For `:=` and `<-`, the call cannot be the last part of the chain, see [Targets](../type-checker.md#targets). If the type is not known yet, this can only be checked after monomorphizing.
