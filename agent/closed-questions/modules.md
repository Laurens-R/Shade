# Closed questions: modules, imports and program start

| # | Question | Answer | Date |
|---|---|---|---|
| Q23 (part) | Where does a program start? | With the module-level statements. If the global module has a `main` function, it is called after them. `main` is optional. | 2026-12-19 |
| Q23 (part) | In which order do module-level statements in a file run? | In source order, top to bottom. Using a variable further down before it has its value is a compile error. | 2026-12-19 |
| Q23 (part) | Which parameters and return type can `main` have? | None. `func main() { }` is the only form. An exit code is set with a library function. | 2026-12-19 |
| Q19 | Can a module be opened again? | Yes, in the same file or in another one. All parts form one module. | 2026-12-19 |
| Q20 | Is `module a::b { }` allowed? | No, the name of a module is a single identifier. | 2026-12-19 |
| Q21 | How does name lookup work, and what does a leading `::` mean? | From the current module outwards to the global module; the first match is used. A leading `::` starts at the global module. | 2026-12-19 |
| Q22 (part) | How is another file imported? | `import "geometry.shade";`. Each file is loaded once. Cyclic imports must be possible: the compiler keeps track of files that are loaded or being loaded, and an import of such a file has no effect. | 2026-12-19 |
| Q22 (part) | When are imports performed? | Before any code is compiled. All files together form one big source, which is compiled after all imports have completed. | 2026-12-19 |
| Q22 (part) | Where can an import be placed, and where does the content end up? | Anywhere in a file, but not inside a module, struct or function. The content replaces the import. | 2026-12-19 |
| Q22 (part) | How is the path of an imported file resolved? | First relative to the importing file, then to the project folder, then to the search folders given to the compiler. | 2026-12-19 |
| Q22 (part) | What is the project folder? | The folder of the main file, which is the file that is given to the compiler. | 2026-12-19 |
| Q22 (part) | Can declarations be private? | Yes, with `private`; everything else is public. A private member is available inside its struct, a private declaration inside its module. | 2026-12-19 |
| Q137 | Which names cannot be used twice, besides those of structs, functions, fields, generic parameters and local variables? | None of them: names in an enum, module variables, fields in an initializer list, captured variables, attributes on one declaration, destructors, and declarations of a different kind with the same path. Two names in an enum can have the same value. See [Name conflicts](../../docs/language/modules.md#name-conflicts). | 2026-12-20 |
| Q148 | What happens if a function uses a module variable before it has its value? | A compile error if the compiler can see it for certain. Otherwise the variable has the zero value of its type. See [Program start](../../docs/language/modules.md#program-start). | 2026-12-20 |
| Q149 | And if that type has no zero value? (Follows from Q148) | A runtime error, only for these types. See [Program start](../../docs/language/modules.md#program-start). | 2026-12-20 |
| Q164 | Does "Variable has no value yet" also hold for `i32 a = a;`, and for `a = 1; i32 a;` in a module? | Yes, both are errors. `i32 a = a;` is also an error for a local variable. See [Program start](../../docs/language/modules.md#program-start) and [Scope](../../docs/language/variables.md#scope). | 2026-12-20 |
| Q166 | What does `private` mean for a module that is opened again, if only some of its parts are marked with it? | An error: all parts must have the same visibility. See [Defining a module](../../docs/language/modules.md#defining-a-module). | 2026-12-20 |
| Q251 | Is an exit code set with `exit` or by a library function? | With `exit`. See [Program start](../../docs/language/modules.md#program-start). | 2026-12-22 |
| Q307 | When does the compiler see for certain that a function uses a module variable without a value (Q148)? | If every path reaches the use, directly or through functions that it always calls. Assigning counts as a use. See [Program start](../../docs/language/modules.md#program-start). | 2026-12-23 |
| Q367 | What if a function uses a module variable before its declaration, and its zero value needs a constructor? | A runtime error, as for a type without a zero value. The constructor only runs at the declaration. See [Program start](../../docs/language/modules.md#program-start). | 2026-12-23 |
