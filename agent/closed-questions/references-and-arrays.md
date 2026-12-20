# Closed questions: arrays, null, references and moving

| # | Question | Answer | Date |
|---|---|---|---|
| Q13 (part) | How are arrays indexed, and are bounds checked? | `items[i]`, starting at 0. Always checked: a compile error if visible to the compiler, otherwise a runtime error. Access through a `ptr` is unchecked. | 2026-12-19 |
| Q13 (part) | What is a dynamic array? | An array whose size is chosen at runtime, when it is created. The size cannot change afterwards. | 2026-12-19 |
| Q13 (part) | How is an array value created? | With a list, `{ 1, 2, 3 }`, or with `i32[n]` for `n` zeros. A list for a fixed array must have exactly the right number of elements. | 2026-12-19 |
| Q13 (part) | How is an array copied and released? | `=` copies all elements of fixed and dynamic arrays, `<-` moves. An array is released automatically when it goes out of scope. | 2026-12-19 |
| Q13 (part) | How is the length of an array obtained? | `length(items)`, a `u64`. `length` is a reserved name. | 2026-12-19 |
| Q13 (part) | Can an array have more than one dimension? | Yes, as arrays of arrays, with any number and combination of `[]` and `[n]`. Indexes follow the order of the brackets. | 2026-12-19 |
| Q13 (part) | What can be the size of a fixed array? | Any integer value of at least 1 that is known during compilation, including calculations with literals and `const` variables. | 2026-12-19 |
| Q13 (part) | How does `T[n]` create an array of arrays? | All brackets directly after the type name are sizes: `i32[n][m]`. Indexing a new array directly needs parentheses. | 2026-12-19 |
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
| Q58, Q59 | What happens to a `ref` if its object is released, and how is it detected? | Using it is an error: a compile error if the compiler can see it for certain, a runtime error on use in a debug build, and not checked in a release build. A `ref` is always an address plus a size (128 bits), without generation numbers or a maximum object size. Idea for the debug build: never hand out an address twice. | 2026-12-19 |
| Q60 | Do the checks for null and for array bounds remain in a release build? | Yes, both, in every build. The compiler can leave out a check that it can prove is unnecessary. | 2026-12-19 |
| Q87 | Can the source of `<-` still be used if it is a number or a regular `ref`? | No, never, whatever its type. | 2026-12-19 |
| Q88 | What is left behind when a value is moved out of a field or an array element? | The zero value; it can still be used. A compile error if the type has no zero value. | 2026-12-19 |
| Q89 | How long does a moved variable stay unusable? | Until it gets a new value. It counts as moved if that is possible on any path. | 2026-12-19 |
| Q100 | Are `var a = null;`, `if (null)` and `null == null` allowed? | No, all three are compile errors, because no type follows from the context. See [Null](../../docs/language/types/references.md#null). | 2026-12-19 |
| Q123 | Is comparing a value that cannot be null with `null` an error? | Yes, a compile error. See [Null](../../docs/language/types/references.md#null). | 2026-12-19 |
| Q124 | Can `:==` and `!==` be used with values that are not a `ref` or `ptr`? | No, a compile error. See [Comparing references](../../docs/language/types/references.md#comparing-references). | 2026-12-19 |
| Q128 | Is `a :== null` allowed for a `ref` or `ptr`? | No. This should not have been raised: it was already specified. Both sides of `:==` must be a `ref` or `ptr`, and any other value is a compile error. `a == null` asks whether `a` refers to nothing. See [Comparing references](../../docs/language/types/references.md#comparing-references) and Q124. | 2026-12-20 |
| Q140 | Can a `ref` or `ptr` without `const` refer to a `const` variable, and can a `const` variable be moved? | No to both, a compile error. See [Modifiers](../../docs/language/types/type-expressions.md#modifiers). | 2026-12-20 |
| Q141 | Can a regular `ref` refer to a literal or a calculated value? | No, a compile error. Only a `const ref` can. New struct values remain allowed for both. See [Assigning to references](../../docs/language/types/references.md#assigning-to-references). | 2026-12-20 |
| Q142 | What counts as using a `string` or dynamic array that is null? | Only access to its content. Copying, moving, passing, `==` and `!=` are allowed. `length`, indexing, `foreach`, `+`, `+=` and the other comparisons are runtime errors. See [Null](../../docs/language/types/references.md#null). | 2026-12-20 |
| Q150 | What does a literal mean as the argument for a `ptr` parameter, as in `g(5)`? | A raw address, as after `:=`. It is not an error. See [Passing arguments](../../docs/language/functions.md#passing-arguments). | 2026-12-20 |
| Q152 | Which type does `ptr(a + 1)` have? | None of its own: it fits every `ptr`, and can be compared as an address. Using the value at the address directly is a compile error. See [Raw addresses](../../docs/language/types/references.md#raw-addresses). | 2026-12-20 |
| Q155 | Which values can be converted with `ptr( )`? | Only integers. See [Explicit conversions](../../docs/language/types/conversions.md#explicit-conversions). | 2026-12-20 |
