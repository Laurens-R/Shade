# Open questions: language specification

Raised on 2026-12-19, while writing the first draft of `/docs/language`.

The specification contains no status markers: whatever it states is defined. Undecided points are only listed here, never in `/docs/language`.

When a question is answered: update the chapter in `/docs/language`, and move the question with its answer to [Closed](#closed). Numbers are never reused.

The proposals are suggestions from the agent, not decisions.

The user deferred Q96 and Q104 on 2026-12-19; do not raise them again until the user does.

| # | Question | Proposal |
|---|---|---|
| Q96 | Which part of the compiler handles `import`: a step before the parser, that puts the tokens of all files together, or pass 1 of the parser? `/docs/compiler` does not describe it. | A step before the parser. The specification says that the content replaces the import, so the parser then never sees one. |
| Q103 | What is the internal name of a monomorphized type? It is now `box$i32`, with the names of the arguments without their modules, so `box<a::x>` and `box<b::x>` get the same name. Adding the second one throws an exception. | Use the full path of each argument, with another separator than `::`. |
| Q104 | How do you write an array of references? Since Q101, `owned ref node[]` is one owned reference to an array. The example `owned ref node a <- items[i];` in [types.md](../docs/language/types.md#assigning-to-references) needs an array of references, which is now only possible through a generic `T[]`. | Parentheses: `(owned ref node)[]`. |
| Q106 | What does `ref func()[5]` mean? The grammar allows it, but `ref` applies to the array as a whole, and a function type is always written with `ref`. The parser now gives an error. | An error for now; decide it together with Q104. |

## Closed

| # | Question | Answer | Date |
|---|---|---|---|
| Q11 (part) | Which type does a number literal get? | The type required by its context, if the value fits. Otherwise it is a compile error. | 2026-12-19 |
| Q11 (part) | Which default type does a number literal get when no type is required? | `i64` for integers, `f64` for floating point. | 2026-12-19 |
| Q11 (part) | Which conversions between number types are implicit? | Conversions in which every value fits exactly in the target type. Extended by Q40: an integer becomes floating point in a mixed calculation, and a floating-point value assigned to an integer is rounded. | 2026-12-19 |
| Q11 (part) | What is the syntax of an explicit conversion? | The type name used like a function: `i16(a)`. | 2026-12-19 |
| Q11 (part) | What is the result of an explicit conversion when the value does not fit? | Integers keep their lowest bits. Floating-point values outside the range go to the nearest limit. | 2026-12-19 |
| Q24 | What is the syntax of a struct field, and can it have a default value? | Same as a variable declaration, with an optional default value: `i32 y = 5;` | 2026-12-19 |
| Q25 (part) | How is a struct value created? | With an initializer list that names the fields: `{ x = 1, y = 2 }`. Order does not matter, fields with a default can be left out. `point { ... }` when the context does not determine the type. | 2026-12-19 |
| Q25 (part) | Can a struct run its own code when a value is created or released? | Yes, structs can have both a constructor and a destructor. | 2026-12-19 |
| Q25 (part) | What is the syntax of constructors and destructors? | The keywords `constructor(...) { }` and `destructor() { }`, without `func`, name or return type. A constructor is called with the name of the struct: `file("a.txt")`. | 2026-12-19 |
| Q25 (part) | Can an initializer list be used for a struct with a constructor? | No, every value is created through the constructor. | 2026-12-19 |
| Q29 (part) | Is overloading supported? | Yes, for functions, methods and constructors, if the parameter types differ. | 2026-12-19 |
| Q29 (part) | Which overload is chosen? | An exact match first, where a literal counts as its default type. Otherwise the only overload that matches through automatic conversion. Several or no matches is a compile error. | 2026-12-19 |
| Q25 (part) | Can a struct with a destructor be copied? | No, it can only be moved with `<-`. | 2026-12-19 |
| Q26 (part) | How are fields and methods accessed? | With `.`, for values, `ref` and `ptr` alike. `::` is only for paths, `->` only for return types. | 2026-12-19 |
| Q26 (part) | Is there a name for the current value inside a method? | `this`, a `ref` to the current value. Optional: plain field names keep working. Members can be assigned to: `this.x = x;`. | 2026-12-19 |
| Q26 (part) | Are there static methods? | No. Functions that do not need a value belong in the module. Can be added later. | 2026-12-19 |
| Q51 | Where do the generic parameters of a struct go? | After the name, as for functions: `struct box<T> { }`. | 2026-12-19 |
| Q39 | How is `>>` read, as a shift or as the end of nested generics? | The lexer produces separate tokens. The parser combines two adjacent ones into a shift inside an expression and keeps them separate in a type. | 2026-12-19 |
| Q38 (part) | How do `++` and `--` work? | As in C: prefix and postfix, usable inside expressions. The prefix form gives the new value, the postfix form the old one. | 2026-12-19 |
| Q38 (part) | Which compound assignment operators exist? | `+=` `-=` `*=` `/=` `%=` `&=` `\|=` `^=` `<<=` `>>=`. Like `=`, they are only allowed in a statement and give no value. | 2026-12-19 |
| Q23 (part) | Where does a program start? | With the module-level statements. If the global module has a `main` function, it is called after them. `main` is optional. | 2026-12-19 |
| Q23 (part) | In which order do module-level statements in a file run? | In source order, top to bottom. Using a variable further down before it has its value is a compile error. | 2026-12-19 |
| Q23 (part) | Which parameters and return type can `main` have? | None. `func main() { }` is the only form. An exit code is set with a library function. | 2026-12-19 |
| Q1 | What is the source encoding, and which characters can an identifier contain? | UTF-8. Identifiers use ASCII letters, digits and `_`, and do not start with a digit. | 2026-12-19 |
| Q2 | Can `_` be used in decimal and floating-point literals? | Yes, in every number literal, but only between two digits. | 2026-12-19 |
| Q3 | Are only `true` and `false` boolean literals? | No, any casing is valid: `true`, `True` and `TRUE` mean the same. | 2026-12-19 |
| Q4 | What is the type of a character literal, and how are characters outside ASCII handled? | It behaves like an integer literal. The value is the Unicode code point, the type adapts to the context, and the default is `i64`. | 2026-12-19 |
| Q5 | Is an unknown escape sequence such as `\q` an error? Are `\x` or `\u` forms needed? | An error. `\x41` (two hex digits, ASCII) and `\u{20AC}` (any Unicode character) are added. | 2026-12-19 |
| Q6 | Are an unclosed string and an unclosed block comment errors? | Yes, both, reported at the place where they start. | 2026-12-19 |
| Q7 | Is a newline inside a string literal dropped from the value? | Yes, as the compiler does now. Use `\n` for a newline in the value. | 2026-12-19 |
| Q8 | Is `<-` the move operator, and how is `x<-1` read? | Yes (see Q12). `x<-1` is read as a move, because the longest token wins. A comparison needs a space: `x < -1`. | 2026-12-19 |
| Q9 | Are spaces required around `:`, and allowed around `::`? | Both are separate tokens, so spaces around them are optional. | 2026-12-19 |
| Q10 (part) | What is `#label` for? | `#` followed by a name is a compiler directive. | 2026-12-19 |
| Q10 (part) | Which compiler directives exist? | None yet. The form is reserved, and using a directive is a compile error. | 2026-12-19 |
| Q13 (part) | How are arrays indexed, and are bounds checked? | `items[i]`, starting at 0. Always checked: a compile error if visible to the compiler, otherwise a runtime error. Access through a `ptr` is unchecked. | 2026-12-19 |
| Q13 (part) | What is a dynamic array? | An array whose size is chosen at runtime, when it is created. The size cannot change afterwards. | 2026-12-19 |
| Q13 (part) | How is an array value created? | With a list, `{ 1, 2, 3 }`, or with `i32[n]` for `n` zeros. A list for a fixed array must have exactly the right number of elements. | 2026-12-19 |
| Q13 (part) | How is an array copied and released? | `=` copies all elements of fixed and dynamic arrays, `<-` moves. An array is released automatically when it goes out of scope. | 2026-12-19 |
| Q13 (part) | How is the length of an array obtained? | `length(items)`, a `u64`. `length` is a reserved name. | 2026-12-19 |
| Q13 (part) | Can an array have more than one dimension? | Yes, as arrays of arrays, with any number and combination of `[]` and `[n]`. Indexes follow the order of the brackets. | 2026-12-19 |
| Q13 (part) | What can be the size of a fixed array? | Any integer value of at least 1 that is known during compilation, including calculations with literals and `const` variables. | 2026-12-19 |
| Q13 (part) | How does `T[n]` create an array of arrays? | All brackets directly after the type name are sizes: `i32[n][m]`. Indexing a new array directly needs parentheses. | 2026-12-19 |
| Q14 (part) | How is `string` represented, and can it be modified? | UTF-8 bytes that can be changed in place, like a dynamic array of bytes. `=` copies the whole text. | 2026-12-19 |
| Q14 (part) | What do indexing and `length` count in a string? | Bytes. `s[i]` is a `u8`. Whole characters are left to library functions. | 2026-12-19 |
| Q14 (part) | Which operators does `string` support? | `+` and `+=` join, `==` and `!=` compare the text, `<` `>` `<=` `>=` compare byte by byte. `+` converts a number or `bool` to text if the other side is a string. | 2026-12-19 |
| Q14 (part) | What is the result of `"a" + 'b'`? | `"ab"`. A character literal directly next to a string is joined as the character. A variable is joined as a number. | 2026-12-19 |
| Q14 (part) | How are floating-point numbers written as text? | With the fewest digits that give the same value when read back, always with a decimal point or an exponent. | 2026-12-19 |
| Q15 (part) | Which types can be `null`? | `ref`, `ptr`, `string` and dynamic arrays. A `ref` must be able to be null, because data structures are hard to implement otherwise. | 2026-12-19 |
| Q15 (part) | What happens when a value that is null is used? | A runtime error for `ref`, `string` and dynamic arrays. A `ptr` is not checked. The compiler can combine checks, for example one check for several fields of the same object. | 2026-12-19 |
| Q15 (part) | How does assigning to a `ref` work? | `a = b` assigns the underlying value of `b` to the underlying value of `a`. `a := b` makes `a` refer to `b`, or to the same thing as `b` if `b` is a reference. `a = null` makes `a` refer to nothing. This applies to regular references only: an `owned ref` can only be reseated by moving with `<-`, and the value it owned is destroyed before the other reference is moved in. | 2026-12-19 |
| Q15 (part) | Which operator is used in the declaration of a `ref`? | `:=`. `=` is only allowed with `null`. | 2026-12-19 |
| Q15 (part) | How does assigning to a `ptr` work? | With the same rules as for `ref`. In addition, `:=` can assign a raw address. | 2026-12-19 |
| Q15 (part) | If `a` is a `u64`, what does `p := a` mean? | The address of `a`. A literal is a raw address. `ptr(a)` uses the number in `a` as raw address. | 2026-12-19 |
| Q15 (part) | Can an `owned ref` be set to null? | Yes, with `a = null`. This destroys the value. Every other assignment to an `owned ref` needs `<-`. | 2026-12-19 |
| Q15 (part) | Which operator sets a field in an initializer list? | The same as in a declaration: `=` for values and null, `:=` for references, `<-` to move ownership. | 2026-12-19 |
| Q15 (part) | Can two references or pointers be compared for referring to the same thing? | Yes, with `:==`, in line with `:=`. `==` compares the underlying values. | 2026-12-19 |
| Q15 (part) | What is the opposite of `:==`? | `!==`. Can still change: the spelling is a single constant in the compiler. | 2026-12-19 |
| Q16 (part) | Does the language guarantee the memory layout of a struct? | Yes, the same as in C: declaration order, each field aligned to its own type. | 2026-12-19 |
| Q16 (part) | What is the size of a `string` and a dynamic array? | 16 bytes each: an address and a length. | 2026-12-19 |
| Q17 (part) | Will there be enums, and with which syntax? | Yes: `enum color { red, green, blue = 10 }`. Named integers, an `i32` by default, and a type of their own that needs an explicit conversion. | 2026-12-19 |
| Q17 (part) | Can an enum use another integer type than `i32`? | Yes, written before the name: `enum u8 color { }`. | 2026-12-19 |
| Q17 (part) | What does converting a number to an enum do if no name has that value? | A compile error if the compiler can see it, otherwise a runtime error. | 2026-12-19 |
| Q18 (part) | Can `var` be combined with modifiers, and is an initial value required? | No modifiers: `var` stands for the complete type, and the operator decides. `=` gives a value, `:=` a `ref`, `<-` the type of the source. An initial value is required. | 2026-12-19 |
| Q36 | Can a member or an array element be assigned to? | Yes. Follows from the answers to Q13, Q14 and Q26; not asked separately. | 2026-12-19 |
| Q19 | Can a module be opened again? | Yes, in the same file or in another one. All parts form one module. | 2026-12-19 |
| Q20 | Is `module a::b { }` allowed? | No, the name of a module is a single identifier. | 2026-12-19 |
| Q21 | How does name lookup work, and what does a leading `::` mean? | From the current module outwards to the global module; the first match is used. A leading `::` starts at the global module. | 2026-12-19 |
| Q22 (part) | How is another file imported? | `import "geometry.shade";`. Each file is loaded once. Cyclic imports must be possible: the compiler keeps track of files that are loaded or being loaded, and an import of such a file has no effect. | 2026-12-19 |
| Q22 (part) | When are imports performed? | Before any code is compiled. All files together form one big source, which is compiled after all imports have completed. | 2026-12-19 |
| Q22 (part) | Where can an import be placed, and where does the content end up? | Anywhere in a file, but not inside a module, struct or function. The content replaces the import. | 2026-12-19 |
| Q22 (part) | How is the path of an imported file resolved? | First relative to the importing file, then to the project folder, then to the search folders given to the compiler. | 2026-12-19 |
| Q22 (part) | What is the project folder? | The folder of the main file, which is the file that is given to the compiler. | 2026-12-19 |
| Q22 (part) | Can declarations be private? | Yes, with `private`; everything else is public. A private member is available inside its struct, a private declaration inside its module. | 2026-12-19 |
| Q27 | Can a struct or enum be defined inside a struct? | No. Types are defined in modules, where `private` can hide them. | 2026-12-19 |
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
| Q34 | Where is a variable visible, and can a name be declared again? | In its own block. A name that is still visible cannot be declared again inside the same function; after the block it can. | 2026-12-19 |
| Q35 (part) | What is the zero value of an enum? | The first name in the list, whatever its value. | 2026-12-19 |
| Q35 (part) | What is the zero value of a struct with a constructor? | The constructor without parameters is called, also for every element of an array. If there is none, it is a compile error. | 2026-12-19 |
| Q35 (part) | What is the value of a variable without an initial value? | The zero value of its type: 0, `false`, null for what can be null, and structs with every field at its default or zero value. | 2026-12-19 |
| Q37 | On which operands does unary `-` work, and does unary `+` exist? | On every expression with a signed integer or floating-point type; a compile error on unsigned types. There is no unary `+`. | 2026-12-19 |
| Q40 (part) | What happens when an integer calculation overflows? | The value wraps around, for signed and unsigned types. A compile error if the compiler can already calculate it. | 2026-12-19 |
| Q40 (part) | What happens on a division by zero? | Integers: a runtime error, or a compile error for a literal 0. Floating point: infinity or NaN, as in IEEE 754. | 2026-12-19 |
| Q40 (part) | What is the type of a calculation with two different number types? | Integers: the type in which the other fits, otherwise a compile error. Integer with floating point: the integer is converted to the floating-point type first. A floating-point result assigned to an integer is rounded to the nearest integer. All of this is implicit. | 2026-12-19 |
| Q55 (part) | What happens when NaN is converted to an integer? | It becomes 0. | 2026-12-19 |
| Q55 (part) | Does `f64` convert to `f32` automatically? | Yes, to the nearest `f32`. | 2026-12-19 |
| Q55 (part) | Is a floating-point literal for an integer rounded too? | No, it is always a compile error, also for `2.0`. Write `2` or convert explicitly. (Revised; the first answer was yes.) | 2026-12-19 |
| Q55 (part) | Does an explicit conversion round in the same way? | Yes, `i32(1.6)` is 2, the same as an automatic conversion. | 2026-12-19 |
| Q55 (part) | How is a value exactly halfway between two integers rounded? | To the even integer, as in IEEE 754: 2.5 becomes 2, 3.5 becomes 4. | 2026-12-19 |
| Q55 (part) | Where do the automatic conversions apply? | Everywhere. Core design: every expression results in a type, and that type follows one set of conversion rules. This is a property of the type system and a required, unified approach; no part of the language has rules of its own. | 2026-12-19 |
| Q56 | Does a number or `bool` convert to a `string` automatically everywhere? | Yes, so `+` is no longer an exception. Text to a number is never automatic. | 2026-12-19 |
| Q40 (part) | What does a shift do with a number of positions that is negative or too large? | Only the lowest bits of the number count, as on most processors: `a << 40` equals `a << 8` for an `i32`. | 2026-12-19 |
| Q40 (part) | Does `>>` keep the sign of a negative number? | As in C++ since C++20: a signed type keeps its sign, an unsigned type is filled with zeros. | 2026-12-19 |
| Q40 (part) | Which type does a shift have if its operands have different types? | The type of the left operand. The right operand can have any integer type. | 2026-12-19 |
| Q40 (part) | What happens when an array is created with a negative size, and with size 0? | Negative: a runtime error, or a compile error if the compiler can see it. Size 0: an empty array, which is not null. | 2026-12-19 |
| Q41 (part) | Do `&&` and `\|\|` skip the right operand when possible? | Yes, if the left one already decides the result. | 2026-12-19 |
| Q41 (part) | Does a number or reference convert to `bool` automatically? | Yes, as in C, and everywhere: a number is `true` if it is not 0; a reference, pointer, string or array is `true` if it is not null. | 2026-12-19 |
| Q57 (part) | What does a `ref` to a number or `bool` mean in a condition? | Its underlying value. A `ref` to another type, such as a struct, is a check for null. A `ptr` is always a check for null. | 2026-12-19 |
| Q57 (part) | Does a `bool` convert to a number automatically? | Yes, as in C: `false` is 0 and `true` is 1. | 2026-12-19 |
| Q42 | Can comparisons be chained, as in `a < b < c`? | No, a compile error, as in Rust. With parentheses, a result can still be compared: `(a < b) == c`. | 2026-12-19 |
| Q43 | In which order are operands and arguments evaluated? | From left to right. | 2026-12-19 |
| Q44 | Is `? :` part of the language, and which type does it have? | Yes. The branches are converted to one type with the same rules as the operands of `+`, otherwise it is a compile error. | 2026-12-19 |
| Q45 | Is any number of `else if` branches allowed? | Yes. | 2026-12-19 |
| Q46 | Can parts of the `for` header be empty? | No, all three parts are required. Any other loop is written with `while`. | 2026-12-19 |
| Q47 (part) | What is the syntax of `foreach`? | `foreach (i32 x in items) { }`. The type decides: a plain type gets a copy, a `ref` refers to the element. `in` becomes a keyword. | 2026-12-19 |
| Q47 (part) | Over which types does `foreach` work? | Only arrays, `T[]` and `T[n]`. Not strings or structs. | 2026-12-19 |
| Q47 (part) | What does `var` mean in a `foreach`? | A `ref` to the element. | 2026-12-19 |
| Q47 (part) | How do you get the index in a `foreach`? | Not possible, use a `for`. Can be added later. | 2026-12-19 |
| Q48 (part) | Do `break` and `continue` exist? | Yes, both, as keywords. They apply to the innermost loop; no labels. An error outside a loop. | 2026-12-19 |
| Q48 (part) | How are objects created for an `owned ref` and a regular `ref`, and who releases them? | `new` creates an object in its own memory, only for an `owned ref`. A regular `ref` owns nothing; it refers to an owned object, a variable, or a local value created without `new`. There is no `free`. | 2026-12-19 |
| Q58, Q59 | What happens to a `ref` if its object is released, and how is it detected? | Using it is an error: a compile error if the compiler can see it for certain, a runtime error on use in a debug build, and not checked in a release build. A `ref` is always an address plus a size (128 bits), without generation numbers or a maximum object size. Idea for the debug build: never hand out an address twice. | 2026-12-19 |
| Q60 | Do the checks for null and for array bounds remain in a release build? | Yes, both, in every build. The compiler can leave out a check that it can prove is unnecessary. | 2026-12-19 |
| Q48 (part) | How does a program end itself early? | The keyword `exit`, with an optional exit code: `exit 1;`. No `return` is needed after it. | 2026-12-19 |
| Q61 | Do destructors still run after `exit`? | No, the program stops at once, as in C++, Go and Rust. | 2026-12-19 |
| Q48 (part) | Can a program ask for the size of a type? | Yes, `sizeof(type)` or `sizeof(expression)`, as in C. A `u64` that is known at compile time. | 2026-12-19 |
| Q49 | Are a separate block, an empty statement and a `;` after a closing brace allowed? | Yes, all three. | 2026-12-19 |
| Q50 | Is `return;` allowed in a function without a return type? | Yes. `return` with a value is an error there, and `return;` is an error in a function with a return type. | 2026-12-19 |
| Q54 | Does `return` copy or move a local variable? | It is moved automatically, without `<-`. | 2026-12-19 |
| Q52 (part) | How do you pass generic arguments in a function call? | They are derived from the arguments, or written after the name: `max<u8>(1, 2)`. | 2026-12-19 |
| Q52 (part) | Which type is derived if the arguments for one generic parameter have different types? | The common type, with the same rules as for operands. If there is none, it is a compile error. | 2026-12-19 |
| Q52 (part) | Are there constraints on generic parameters? | No, the compiler checks each type that is actually used, as in C++. Constraints can be added later. | 2026-12-19 |
| Q52 (part) | Can a generic parameter have a default value? | No. Can be added later. | 2026-12-19 |
| Q53 (part) | On which declarations can an attribute be placed? | Directly before every declaration, one or more. Each attribute determines where it can be used. | 2026-12-19 |
| Q53 (part) | What can be used as an argument of an attribute? | A constant expression, the same as for a fixed array size. | 2026-12-19 |
| Q53 (part) | Are there other attributes, and can a program define its own? | No to both. An unknown name is a compile error. | 2026-12-19 |
| Q62 | How is an overload chosen if an argument can convert to several types? Replaces the rule of Q29. | The best conversion wins: exact type, number type in which it always fits, other conversions between numbers and `bool`, `string`. An error if several are equally good. | 2026-12-19 |
| Q63 | What is the type of a calculation or comparison with a `bool`? | With a number, the `bool` becomes the type of that number. A calculation with two `bool`s is a compile error; comparing them is allowed. | 2026-12-19 |
| Q64a | Do `&`, `^` and `\|` bind more tightly than comparisons? | Yes, as in Rust and Python: `a & b == c` means `(a & b) == c`. | 2026-12-19 |
| Q64b | Can block comments be nested? | Yes, as in Rust and Swift. | 2026-12-19 |
| Q64c | Are `.5` and `5.` valid numbers? | No, a digit is required on both sides of the decimal point. | 2026-12-19 |
| Q64d | Is a comma allowed after the last item of a list? | No, nowhere. | 2026-12-19 |
| Q64e | Can one declaration create several variables? | No, one variable or field per declaration. | 2026-12-19 |
| Q64f | Is `a = b = 1;` allowed? | No, an assignment is a statement without a value. `if (a = 5)` is an error too. | 2026-12-19 |
| Q64g | Can a function be defined inside another function? | No, use a lambda. | 2026-12-19 |
| Q64h | Is the order of the modifiers fixed? | Yes: `const` or `owned` before `ref` or `ptr`. | 2026-12-19 |
| Q64i | Can a field and a method, or a variable and a function, share a name? | No. | 2026-12-19 |
| Q64j | Is `i32[ ]`, with a space, the same as `i32[]`? | No, `[]` is a single symbol without a space. | 2026-12-19 |
| Q64 | Are the other, obvious rules marked `[Derived]` correct? | Yes, marked as `[Defined]` after the notable ones were answered one at a time (Q64a to Q64j). | 2026-12-19 |
| Q65 | Which overload does a floating-point literal choose, and how do several arguments count? (Correction to Q62) | `print(1.5)` chooses `string` over `i32`, because such a literal never becomes an integer. With several arguments, an overload must be at least as good for every argument and better for at least one. | 2026-12-19 |
| Q66 | Can `=` be used with a new value of a struct that cannot be copied? | Yes, a new value goes directly into the variable. `=` is only an error with an existing variable or field. | 2026-12-19 |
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
| Q84 | What does `ptr T` mean if `T` is already a `ptr`, `ref` or `owned ref`? | A compile error. | 2026-12-19 |
| Q85 | Can a private type be a generic argument in another module? | Yes, wherever its name can be used. Its private members remain out of reach for the generic code. | 2026-12-19 |
| Q86 | What is `T` if an argument has no type of its own, such as `null` or `{ 1, 2, 3 }`? | Such an argument is skipped. If no other argument gives `T`, it is an error. | 2026-12-19 |
| Q87 | Can the source of `<-` still be used if it is a number or a regular `ref`? | No, never, whatever its type. | 2026-12-19 |
| Q88 | What is left behind when a value is moved out of a field or an array element? | The zero value; it can still be used. A compile error if the type has no zero value. | 2026-12-19 |
| Q89 | How long does a moved variable stay unusable? | Until it gets a new value. It counts as moved if that is possible on any path. | 2026-12-19 |
| Q18 (part) | Where can `var` not be used? | As the type of a struct field or the element type of an array. Those types are always written out. | 2026-12-19 |
| Q12 (part) | What does `owned` mean? | Unique ownership. One owner, released automatically when the owner goes out of scope, transferred with `<-`, which makes the source unusable. | 2026-12-19 |
| Q12 (part) | What does `const` apply to? | Both the value and the reference or pointer itself. Nothing about a `const` variable can change. | 2026-12-19 |
| Q12 (part) | Which combinations of modifiers are valid? | Only `const`, `ref`, `ptr`, `const ref`, `const ptr` and `owned ref`. All others are compile errors. | 2026-12-19 |
| Q12 (part) | What does `=` do for struct values? | It copies all fields. For a struct that contains an `owned ref`, directly or nested, it is a compile error; such a struct must be moved with `<-`. | 2026-12-19 |
| Q12 (part) | What does `==` do for struct values? | Compile error for now. Use a method. Can be relaxed later. | 2026-12-19 |
| Q12 (part) | How do `ref` and `ptr` differ? | `ref` is used like the value itself, and refers to a valid value or is null (revised, see Q15; the first answer was "never null"). It is an address plus a size (128 bits), so safety and bounds checks are possible. `ptr` is a raw 64-bit address that can be null, for low-level code and C. `ref` is the safer alternative. | 2026-12-19 |
| Q90 | In which pass does the parser register modules, types and functions? | In pass 2, as a separate first step before any body is parsed. Pass 1 only builds the code map. See [parser.md](../docs/compiler/parser.md). | 2026-12-19 |
| Q91 | How does the AST store the two branches of `? :`? | In a separate node type, `conditional_expression`, with three arguments: the condition, the value if true and the value if false. The type `conditional` is only used for `if`. See [parser.md](../docs/compiler/parser.md#ast-nodes). | 2026-12-19 |
| Q92 | How does the parser see that a token comes from a literal? | Each token has a kind: name, number, character, string or symbol. See [parser.md](../docs/compiler/parser.md#token-kinds). | 2026-12-19 |
| Q93 | Can a character literal contain a newline itself, instead of `\n`? | No, that is an error. | 2026-12-19 |
| Q94 | With Windows line endings, is the carriage return in a string that spans lines part of the value? | No, a carriage return directly before a newline belongs to that newline. | 2026-12-19 |
| Q95 | Can a source file start with a UTF-8 byte order mark? | Yes, it is ignored. | 2026-12-19 |
| Q98 | Which AST node does a declaration give? | Always a `variable_definition`, with or without an initial value. The initial value is the complete assignment, as an optional child. See [parser.md](../docs/compiler/parser.md#1-declaration-or-assignment). | 2026-12-19 |
| Q99 | How does the AST store `null`? | In a separate node type, `null_value`, without a type, because `null` has no type of its own. | 2026-12-19 |
| Q100 | Are `var a = null;`, `if (null)` and `null == null` allowed? | No, all three are compile errors, because no type follows from the context. See [Null](../docs/language/types.md#null). | 2026-12-19 |
| Q101 | Is `ref i32[5]` a reference to an array, or an array of five references? | One reference to the array, so 16 bytes. The same holds for `owned ref`, and for `ptr` with 8 bytes. See [Modifiers](../docs/language/types.md#modifiers). | 2026-12-19 |
| Q105 | What is the size of an empty struct? | 0 bytes, also as a field, as GCC and Clang do in C. See [Layout](../docs/language/types.md#layout). | 2026-12-19 |
| Q97 | How does `type_expression` store several array parts and function types? | An ordered list of array parts, and a list of parameter types with an optional return type. See [parser.md](../docs/compiler/parser.md#type-expressions). | 2026-12-19 |
| Q107 | How does the parser represent generic parameters and arguments? | A placeholder type for each parameter, owned by its struct or function, and a list of arguments in the type expression. Monomorphizing is a later step. See [parser.md](../docs/compiler/parser.md#generic-parameters). | 2026-12-19 |
| Q108 | Which array sizes does the parser support before module variables are parsed? | Literals and calculations with them. Constants give the error "not supported yet". | 2026-12-19 |
| Q109 | Which names can the default value of a parameter use? | Only constant expressions are allowed, the same as for attributes. See [functions.md](../docs/language/functions.md#default-values). | 2026-12-19 |
| Q102 | Can a struct contain itself as a value, directly or through another struct? | No, a compile error, because its size would be infinite. It can refer to itself with `ref`, `ptr` or a dynamic array. See [structs.md](../docs/language/structs.md#defining-a-struct). | 2026-12-19 |
| Q110 | Which names can the default value of a field use? | Only constant expressions are allowed, the same as for parameters. See [structs.md](../docs/language/structs.md#fields). | 2026-12-19 |
