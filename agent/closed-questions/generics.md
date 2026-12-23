# Closed questions: generics

| # | Question | Answer | Date |
|---|---|---|---|
| Q51 | Where do the generic parameters of a struct go? | After the name, as for functions: `struct box<T> { }`. | 2026-12-19 |
| Q52 (part) | How do you pass generic arguments in a function call? | They are derived from the arguments, or written after the name: `max<u8>(1, 2)`. | 2026-12-19 |
| Q52 (part) | Which type is derived if the arguments for one generic parameter have different types? | The common type, with the same rules as for operands. If there is none, it is a compile error. | 2026-12-19 |
| Q52 (part) | Are there constraints on generic parameters? | No, the compiler checks each type that is actually used, as in C++. Constraints can be added later. | 2026-12-19 |
| Q52 (part) | Can a generic parameter have a default value? | No. Can be added later. | 2026-12-19 |
| Q67 | What can have generic parameters of its own? | Only structs, functions and methods. | 2026-12-19 |
| Q68 | How many generic parameters are allowed? | One or more, without a maximum. An empty list `<>` is an error. | 2026-12-19 |
| Q69 (part) | Which types can be a generic argument? | Every type that a variable can have, including modifiers. Not `var`. | 2026-12-19 |
| Q69 (part) | What does `ref T` mean if `T` already has modifiers? | They are combined into one valid type: `ref` on a `ref` or `owned ref` is a `ref`, `const` on a `ref` is a `const ref`. Combinations without a meaning are an error. | 2026-12-19 |
| Q82 | How does generic code store a `T` of any type? | With `<-`, which transfers the complete value of every type. `=` and `:=` mean the same as outside generics. | 2026-12-19 |
| Q70 | Can a generic parameter be a value, as in `buffer<u8, 16>`? | No, only types. | 2026-12-19 |
| Q71 | Can the number of generic arguments vary? | No, it is fixed by the declaration. | 2026-12-19 |
| Q72 | Can a generic parameter reuse the name of a type or of another generic parameter? | No, never if that name is already visible as a type. | 2026-12-19 |
| Q73 (part) | Can a call write some generic arguments and have the rest derived? | No, all or nothing. | 2026-12-19 |
| Q73 (part) | Which type does `T` get if the argument is a `ref`, `owned ref` or `const`? | The same as for `var`: the underlying type, or the complete type if the argument is moved with `<-`. | 2026-12-19 |
| Q73 (part) | Is `T` derived if it is only a part of the type of a parameter? | Yes, by comparing the types. That part must match exactly. With `ref T`, a `const` becomes part of `T`. | 2026-12-19 |
| Q73 (part) | Are generic arguments derived from the required type? | No, only from the arguments of the call. | 2026-12-19 |
| Q73 (part) | Are the arguments of a generic struct derived when a value is created? | Yes, from the constructor call or the initializer list, with the same rules as a function call. The type in a declaration is always complete. | 2026-12-19 |
| Q83 | What is `T` in `add<T>(T[] items, T x)` if the arguments differ? | The exact part decides, and the other arguments are converted to it. Two different exact parts are an error. | 2026-12-19 |
| Q74 (part) | Which function is chosen if a generic and an ordinary one both match? | The normal ranking applies; the ordinary one wins a tie. With written generic arguments, only generic functions count. | 2026-12-19 |
| Q74 (part) | Which of two generic functions is chosen if both match equally well? | The most specific one. If neither is more specific, it is an error. | 2026-12-19 |
| Q74 (part) | Can a generic struct have several versions under the same name? | Yes, with a different number of generic parameters. Not a separate version for one type. | 2026-12-19 |
| Q75 (part) | What does the name of a generic struct mean without arguments, inside that struct? | The struct without generic parameters, as everywhere. A type always includes its arguments. | 2026-12-19 |
| Q75 (part) | What happens if a generic type keeps needing new types? | A compile error at more than 64 levels. | 2026-12-19 |
| Q76 (part) | Which errors are found in a generic function that is never used? | Everything that does not depend on a generic parameter. (Revised; the first answer was: only syntax.) | 2026-12-19 |
| Q76 (part) | Are all methods of a generic struct checked for each type? | Only the methods and constructors that are used. Fields and the destructor always. | 2026-12-19 |
| Q77 | What can be done with a generic parameter itself? | Everything that is possible with the actual type. In addition, `T()` gives the zero value of every type, also outside generics: `i32()` is 0. | 2026-12-19 |
| Q78 | Can `box<i32>` be converted to `box<i64>`? | No. Types with different arguments are unrelated. | 2026-12-19 |
| Q79 | Can a generic function be used as a value? | Yes, with its arguments written: `twice<i32>`. | 2026-12-19 |
| Q80 | How are generic arguments distinguished from comparisons? | By the symbol after `>`: one of `(` `)` `{` `[` `]` `,` `;` means generic arguments. The meaning of the names plays no part. | 2026-12-19 |
| Q81 | Where are names inside a generic function looked up? | Where it is defined. | 2026-12-19 |
| Q84 | What does `ptr T` mean if `T` is already a `ptr`, `ref` or `owned ref`? | A compile error for a `ref` and `owned ref`. Since Q283, `ptr T` with a `ptr` is a `ptr ptr`. | 2026-12-19 |
| Q85 | Can a private type be a generic argument in another module? | Yes, wherever its name can be used. Its private members remain out of reach for the generic code. | 2026-12-19 |
| Q86 | What is `T` if an argument has no type of its own, such as `null` or `{ 1, 2, 3 }`? | Such an argument is skipped. If no other argument gives `T`, it is an error. | 2026-12-19 |
| Q117 | Where, and how often, is an error reported that depends on a generic parameter? | At the first place where it is used, with the place in the generic code in the message. Once for each type. See [generics/using-parameters.md](../../docs/language/generics/using-parameters.md#when-errors-are-found). | 2026-12-19 |
| Q135 | Which method is called if `set(T x)` and `set(i32 x)` become the same in `box<i32>`? | The one that is written without `T`. See [generics/calls.md](../../docs/language/generics/calls.md#overloading). | 2026-12-19 |
| Q200 | Can the size of a fixed array depend on a generic parameter, as in `u8[sizeof(T)]`? | Yes, everywhere, also in fields, parameters and return types. The agent worked out the rules for when two such types are the same, and that `T` is never derived from a size. See [generics/using-parameters.md](../../docs/language/generics/using-parameters.md#sizes-that-depend-on-a-generic-parameter). | 2026-12-20 |
| Q238 | Which struct is `result<i32>` in a module with `struct result`, if a module around it has `struct result<T>`? | The outer one: the number of generic arguments is part of the match. See [Name lookup](../../docs/language/modules.md#name-lookup). | 2026-12-22 |
| Q239 | How is one of several structs with the same name chosen for a list without written arguments? | A struct fits by its fields, and the normal ranking of overloading decides. See [Structs with the same name](../../docs/language/generics/creating-structs.md#structs-with-the-same-name). | 2026-12-22 |
| Q244 | Which structs are considered if the arguments are derived? (Follows from Q238) | Only those in the nearest module that has the name. See [Structs with the same name](../../docs/language/generics/creating-structs.md#structs-with-the-same-name). | 2026-12-22 |
| Q248 | Which struct does a list create if one fits completely and another needs a default value? | The complete one, as for a call. See [Structs with the same name](../../docs/language/generics/creating-structs.md#structs-with-the-same-name). | 2026-12-22 |
| Q253 | Is an empty list in a type an error, as in `a<> x;`? | Yes, the same as in a call. See [What can be generic](../../docs/language/generics/declarations.md#what-can-be-generic). | 2026-12-22 |
| Q254 | Which error does a list give if no struct fits, or several fit equally well? | Its own text about structs, not the one about functions. A constructor call such as `result(5)` keeps the text about functions. See [Creating a generic struct](../../docs/language/generics/creating-structs.md#errors). | 2026-12-22 |
| Q264 | What is a `T[]` if `T` is `owned ref node`? | `const ref node[]`: without `owned`, an array in generic code never owns anything. See [Combining modifiers](../../docs/language/generics/arguments.md#combining-modifiers). | 2026-12-22 |
