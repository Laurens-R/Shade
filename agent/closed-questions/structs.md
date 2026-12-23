# Closed questions: structs and members

| # | Question | Answer | Date |
|---|---|---|---|
| Q24 | What is the syntax of a struct field, and can it have a default value? | Same as a variable declaration, with an optional default value: `i32 y = 5;` | 2026-12-19 |
| Q25 (part) | How is a struct value created? | With an initializer list that names the fields: `{ x = 1, y = 2 }`. Order does not matter, fields with a default can be left out. `point { ... }` when the context does not determine the type. | 2026-12-19 |
| Q25 (part) | Can a struct run its own code when a value is created or released? | Yes, structs can have both a constructor and a destructor. | 2026-12-19 |
| Q25 (part) | What is the syntax of constructors and destructors? | The keywords `constructor(...) { }` and `destructor() { }`, without `func`, name or return type. A constructor is called with the name of the struct: `file("a.txt")`. | 2026-12-19 |
| Q25 (part) | Can an initializer list be used for a struct with a constructor? | No, every value is created through the constructor. | 2026-12-19 |
| Q25 (part) | Can a struct with a destructor be copied? | No, it can only be moved with `<-`. | 2026-12-19 |
| Q26 (part) | How are fields and methods accessed? | With `.`, for values, `ref` and `ptr` alike. `::` is only for paths, `->` only for return types. | 2026-12-19 |
| Q26 (part) | Is there a name for the current value inside a method? | `this`, a `ref` to the current value. Optional: plain field names keep working. Members can be assigned to: `this.x = x;`. | 2026-12-19 |
| Q26 (part) | Are there static methods? | No. Functions that do not need a value belong in the module. Can be added later. | 2026-12-19 |
| Q27 | Can a struct or enum be defined inside a struct? | No. Types are defined in modules, where `private` can hide them. | 2026-12-19 |
| Q66 | Can `=` be used with a new value of a struct that cannot be copied? | Yes, a new value goes directly into the variable. `=` is only an error with an existing variable or field. | 2026-12-19 |
| Q102 | Can a struct contain itself as a value, directly or through another struct? | No, a compile error, because its size would be infinite. It can refer to itself with `ref`, `ptr` or a dynamic array. See [structs.md](../../docs/language/structs.md#defining-a-struct). | 2026-12-19 |
| Q110 | Which names can the default value of a field use? | Only constant expressions are allowed, the same as for parameters. See [structs.md](../../docs/language/structs.md#fields). | 2026-12-19 |
| Q113 | What does a method without parentheses mean, as in `p.sum`? | A compile error: a method can only be called. Use a lambda to pass it on. See [structs.md](../../docs/language/structs.md#accessing-members). | 2026-12-19 |
| Q118 | Can a method of `box<i32>` use the private members of a `box<i64>`? | No, they are different types. See [modules.md](../../docs/language/modules.md#visibility). | 2026-12-19 |
| Q145 | What happens when there is no memory left, or when calls are too deep? | `new` gives null. For arrays, strings and calls it is a runtime error. See [Objects with their own memory](../../docs/language/structs.md#objects-with-their-own-memory). | 2026-12-20 |
| Q158 | What do the fields contain when the body of a constructor starts? | Their default value, or otherwise their zero value. A field without a zero value must be assigned before it is used. See [Fields in a constructor](../../docs/language/structs.md#fields-in-a-constructor). | 2026-12-20 |
| Q159 | In which order are values released? | Variables and fields in reverse order; the body of a destructor runs before the fields are released. See [Order of release](../../docs/language/structs.md#order-of-release). | 2026-12-20 |
| Q160 | Does a constructor with only default values count as the one without parameters? | Yes, every constructor that can be called with `()` gives the zero value. See [Zero value](../../docs/language/variables.md#zero-value). | 2026-12-20 |
| Q174 | Can a constructor give a value to a `const` field? | Yes, at most once, with the operator that the declaration would need. This also replaces a default value. Whether it happens only once is checked by the later code-checking subsystem. See [Fields in a constructor](../../docs/language/structs.md#fields-in-a-constructor). | 2026-12-20 |
| Q176 | Is `new point()` allowed if `point` has no constructor? | Yes, it gives the zero value in its own memory, so `new T()` works for every struct with a zero value. See [Objects with their own memory](../../docs/language/structs.md#objects-with-their-own-memory). | 2026-12-20 |
| Q177 | Can an initializer list give a value to a `const` field? | Yes, also instead of a default value, as in a constructor (Q174). See [Creating a struct value](../../docs/language/structs.md#creating-a-struct-value). | 2026-12-20 |
| Q182 | What happens if the default value of a field needs itself again, as in `struct node { i32 v = 1; node[] next = { { } }; }`? | It is a compile error, because the value would be infinite. The last default value of the circle gives the error. See [Fields](../../docs/language/structs.md#fields). | 2026-12-20 |
| Q306 | When does the compiler see the use of a released object for certain? | Only directly after `return`: a local variable, an ordinary parameter, or a lambda that captured one by reference. See [Using a released object](../../docs/language/structs.md#using-a-released-object). | 2026-12-23 |
| Q308 | Does using `this` as a whole in a constructor count as using every field? | Yes, so it is only allowed after all fields without a zero value have been assigned. See [Fields in a constructor](../../docs/language/structs.md#fields-in-a-constructor). | 2026-12-23 |
