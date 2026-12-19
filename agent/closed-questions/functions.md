# Closed questions: functions, overloading, lambdas, external functions and attributes

| # | Question | Answer | Date |
|---|---|---|---|
| Q29 (part) | Is overloading supported? | Yes, for functions, methods and constructors, if the parameter types differ. | 2026-12-19 |
| Q29 (part) | Which overload is chosen? | An exact match first, where a literal counts as its default type. Otherwise the only overload that matches through automatic conversion. Several or no matches is a compile error. | 2026-12-19 |
| Q28 | Is `func a() -> { }`, with an arrow but no type, an inferred return type or an error? | An error. The lexer test that contains it only checks tokens and stays valid. | 2026-12-19 |
| Q30 (part) | How is an argument passed to an ordinary parameter, and can the parameter be modified? | As a copy, as with `=`. The function can change its copy. The compiler can leave out a copy if this makes no visible difference. | 2026-12-19 |
| Q30 (part) | How are arguments passed to `ref` and `owned ref` parameters? | `ref` without notation: `change(a)`. A move is marked: `store(<- b)`. `<-` also works for ordinary parameters, to avoid a copy. | 2026-12-19 |
| Q30 (part) | Can parameters have default values? | Yes, the last ones. If an overload without missing arguments also matches, that one is chosen. | 2026-12-19 |
| Q31 (part) | Can a variable be moved into a lambda? | No, only references and copies can be captured. Can be added later. | 2026-12-19 |
| Q31 (part) | How long does a lambda exist? | Until the end of the block that creates it. An `owned ref func` keeps it longer, with the normal ownership rules. | 2026-12-19 |
| Q31 (part) | How does a lambda capture variables? | By default everything that is used is captured by reference, and `[]` can be left out. With a capture list, everything must be spelled out: `ref a` for a reference, `a` for a copy. | 2026-12-19 |
| Q31 (part) | Can a function be used as a value, and are there lambdas? | Yes to both: `(i32 x) -> i32 { ... }`. They are always passed as a `ref`, which is part of the type: `ref func(i32) -> i32`. Internally, a lambda refers to a struct with a predefined interface that also owns the captured variables. | 2026-12-19 |
| Q32 (part) | Can arrays be passed to C? | Yes, C receives a pointer to the first element. The length is passed separately. C cannot return an array. | 2026-12-19 |
| Q32 (part) | How does C know where a Shade string ends? | One extra null character is always stored after the text. It does not count in `length` and is not visible in Shade. | 2026-12-19 |
| Q32 (part) | Which types can be exchanged with C? | All C types. A string argument gives C the `char *` where the Shade string is stored. Structs are copied or passed as a pointer, depending on the C function. A `ref` is passed as a pointer. A returned struct is copied, and a returned struct pointer becomes a `ptr`; both need a Shade struct with an identical layout. A returned string becomes a new string with the whole text (revised; the first answer was "only the part that fits"). | 2026-12-19 |
| Q32 (part) | How are the C library and the name of the function in it given? | `@external_c("libm", "cos")`. The name can be left out if it is the same as in Shade. The compiler adds the file extension of the platform. | 2026-12-19 |
| Q32 (part) | How are host functions and C functions declared? | With the attributes `@external_host` and `@external_c`, without a body. A C function is declared as `ref func`, because it is stored in a function pointer internally. | 2026-12-19 |
| Q33 | Is it an error if a function with a return type can end without `return`? | Yes, a compile error. Every path must end with `return`. The parser test `func f2 () -> i32 { }` needs a `return`. | 2026-12-19 |
| Q53 (part) | On which declarations can an attribute be placed? | Directly before every declaration, one or more. Each attribute determines where it can be used. | 2026-12-19 |
| Q53 (part) | What can be used as an argument of an attribute? | A constant expression, the same as for a fixed array size. | 2026-12-19 |
| Q53 (part) | Are there other attributes, and can a program define its own? | No to both. An unknown name is a compile error. | 2026-12-19 |
| Q62 | How is an overload chosen if an argument can convert to several types? Replaces the rule of Q29. | The best conversion wins: exact type, number type in which it always fits, other conversions between numbers and `bool`, `string`. An error if several are equally good. | 2026-12-19 |
| Q64g | Can a function be defined inside another function? | No, use a lambda. | 2026-12-19 |
| Q65 | Which overload does a floating-point literal choose, and how do several arguments count? (Correction to Q62) | `print(1.5)` chooses `string` over `i32`, because such a literal never becomes an integer. With several arguments, an overload must be at least as good for every argument and better for at least one. | 2026-12-19 |
| Q109 | Which names can the default value of a parameter use? | Only constant expressions are allowed, the same as for attributes. See [functions.md](../../docs/language/functions.md#default-values). | 2026-12-19 |
| Q134 | Which function is meant if an overloaded function is used as a value? | None, it is a compile error. See [functions.md](../../docs/language/functions.md#functions-as-values). | 2026-12-19 |
| Q136 | Can an argument be converted for a reference parameter, such as an `i32` for `ref i64`? | Only for `const ref`, which then refers to a temporary value. See [functions.md](../../docs/language/functions.md#passing-arguments). | 2026-12-19 |
| Q144 | When is it reported that an external function or its library does not exist? | As a runtime error at the first call. See [External functions](../../docs/language/functions.md#external-functions). | 2026-12-20 |
| Q151 | How good is an integer literal as a raw address for a `ptr` parameter when an overload is chosen? | The last choice, after a conversion to `string`. See [Overloading](../../docs/language/functions.md#overloading). | 2026-12-20 |
