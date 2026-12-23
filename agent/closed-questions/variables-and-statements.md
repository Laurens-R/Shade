# Closed questions: variables and statements

| # | Question | Answer | Date |
|---|---|---|---|
| Q36 | Can a member or an array element be assigned to? | Yes. Follows from the answers to Q13, Q14 and Q26; not asked separately. | 2026-12-19 |
| Q34 | Where is a variable visible, and can a name be declared again? | In its own block. A name that is still visible cannot be declared again inside the same function; after the block it can. | 2026-12-19 |
| Q35 (part) | What is the zero value of an enum? | The first name in the list, whatever its value. | 2026-12-19 |
| Q35 (part) | What is the zero value of a struct with a constructor? | The constructor without parameters is called, also for every element of an array. If there is none, it is a compile error. | 2026-12-19 |
| Q35 (part) | What is the value of a variable without an initial value? | The zero value of its type: 0, `false`, null for what can be null, and structs with every field at its default or zero value. | 2026-12-19 |
| Q45 | Is any number of `else if` branches allowed? | Yes. | 2026-12-19 |
| Q46 | Can parts of the `for` header be empty? | No, all three parts are required. Any other loop is written with `while`. | 2026-12-19 |
| Q47 (part) | What is the syntax of `foreach`? | `foreach (i32 x in items) { }`. The type decides: a plain type gets a copy, a `ref` refers to the element. `in` becomes a keyword. | 2026-12-19 |
| Q47 (part) | Over which types does `foreach` work? | Only arrays, `T[]` and `T[n]`. Not strings or structs. | 2026-12-19 |
| Q47 (part) | What does `var` mean in a `foreach`? | A `ref` to the element. | 2026-12-19 |
| Q47 (part) | How do you get the index in a `foreach`? | Not possible, use a `for`. Can be added later. | 2026-12-19 |
| Q48 (part) | Do `break` and `continue` exist? | Yes, both, as keywords. They apply to the innermost loop; no labels. An error outside a loop. | 2026-12-19 |
| Q48 (part) | How are objects created for an `owned ref` and a regular `ref`, and who releases them? | `new` creates an object in its own memory, only for an `owned ref`. A regular `ref` owns nothing; it refers to an owned object, a variable, or a local value created without `new`. There is no `free`. | 2026-12-19 |
| Q48 (part) | How does a program end itself early? | The keyword `exit`, with an optional exit code: `exit 1;`. No `return` is needed after it. | 2026-12-19 |
| Q61 | Do destructors still run after `exit`? | No, the program stops at once, as in C++, Go and Rust. | 2026-12-19 |
| Q48 (part) | Can a program ask for the size of a type? | Yes, `sizeof(type)` or `sizeof(expression)`, as in C. A `u64` that is known at compile time. | 2026-12-19 |
| Q49 | Are a separate block, an empty statement and a `;` after a closing brace allowed? | Yes, all three. | 2026-12-19 |
| Q50 | Is `return;` allowed in a function without a return type? | Yes. `return` with a value is an error there, and `return;` is an error in a function with a return type. | 2026-12-19 |
| Q54 | Does `return` copy or move a local variable? | It is moved automatically, without `<-`. | 2026-12-19 |
| Q64d | Is a comma allowed after the last item of a list? | No, nowhere. | 2026-12-19 |
| Q64e | Can one declaration create several variables? | No, one variable or field per declaration. | 2026-12-19 |
| Q64f | Is `a = b = 1;` allowed? | No, an assignment is a statement without a value. `if (a = 5)` is an error too. | 2026-12-19 |
| Q64i | Can a field and a method, or a variable and a function, share a name? | No. | 2026-12-19 |
| Q115 | Can something be assigned through a call, as in `list.get(0).x = 1;`? | Yes, if the call returns a `ref` or `ptr`. See [variables.md](../../docs/language/variables.md#assignment). | 2026-12-19 |
| Q143 | Which type does the code after `exit` have? | An `i32`, with the normal conversion rules. What the operating system keeps of it is not defined by Shade. See [Ending the program](../../docs/language/statements.md#ending-the-program). | 2026-12-20 |
| Q163 | Can a variable in a block of a module-level statement have the name of a variable of the same module that is declared before it? | No, that is an error, as for an inner block in a function. A variable of a module around it can be hidden. See [Scope](../../docs/language/variables.md#scope). | 2026-12-20 |
| Q185 | Can a `foreach` with a `ref` or `var` go through a temporary array, as in `foreach (var x in make())`? | Yes, the array exists until the loop ends. See [foreach](../../docs/language/statements.md#foreach). | 2026-12-20 |
| Q186 | Does `foreach (i32 x in { 1, 2, 3 })` work? | Yes, the list gets its type from the variable. With `var` it is an error. See [foreach](../../docs/language/statements.md#foreach). | 2026-12-20 |
| Q187 | What happens if the body of a `foreach` replaces the array? | The expression after `in` is calculated once, but the length is read again before each pass, so the loop continues in the new array. See [foreach](../../docs/language/statements.md#foreach). | 2026-12-20 |
| Q188 | Can `ptr` be used in a `foreach`? | Yes, as the type of the variable, with the rules of `:=`, and for the array. See [foreach](../../docs/language/statements.md#foreach). | 2026-12-20 |
| Q205 | Which `const` variables can be used in a constant expression? | A `const` of a number type, `bool`, `string` or an enum, without `ref`, `ptr` or `owned`, whose initial value with `=` is itself a constant expression. Integer constants can be sizes and enum values, all of them default values. See [Constants](../../docs/language/variables.md#constants). | 2026-12-20 |
| Q206 | Can a constant of a module be used in a type, enum value or default value before its declaration? | Yes, wherever it is declared, as a type. A statement still cannot use a variable of a module before its declaration, which includes the initial value of another constant. See [Constants](../../docs/language/variables.md#constants). | 2026-12-20 |
| Q249 | Can `exit` be the update of a `for`? | No, the same as `return`. See [Ending the program](../../docs/language/statements.md#ending-the-program). | 2026-12-22 |
| Q316 | Does `return` also move a parameter, and a local variable in a branch of a `? :`? | Yes, nothing can use them afterwards. See [return](../../docs/language/statements.md#return). | 2026-12-23 |
