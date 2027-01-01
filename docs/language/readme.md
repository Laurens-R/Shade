# Shade language specification

This folder contains the language specification for Shade.

Everything stated in this specification is defined behaviour. If something is not stated here, it is not defined, and it must be specified before it is built.

## Chapters

| Chapter | Contents |
|---|---|
| [Lexical structure](lexical-structure.md) | source files, comments, identifiers, keywords, literals, tokens |
| [Types](types.md) | primitive types, strings, SIMD types, enums, arrays, references, null, conversions, layout |
| [Modules](modules.md) | modules, paths, name lookup, module-level statements |
| [Structs](structs.md) | structs, fields, methods, constructors and destructors, `new`, copying and moving |
| [Functions](functions.md) | function definitions, parameters, calls, overloading, lambdas, external functions |
| [Variables](variables.md) | declarations, zero values, assignment, scope |
| [Expressions](expressions.md) | operators, precedence, calls, conditional expression |
| [Statements](statements.md) | blocks, if, while, for, foreach, return, break, continue, exit |
| [Generics](generics.md) | generic functions and structs |
| [Attributes](attributes.md) | attribute syntax, existing attributes |
| [Grammar](grammar.md) | the combined grammar |

## Error states

Every chapter ends with a table of its error states, under the heading "Errors". If a chapter is divided over several files, each file has its own table. A row states when the error is raised, which is mostly the inverse of a rule in that chapter. The text of the chapter is leading if there is a difference.

| Reported | Meaning |
|---|---|
| compile | a compile error |
| runtime | the program stops with a runtime error, in debug and release builds |
| compile, runtime | a compile error if the compiler can see it, and otherwise a runtime error |
| compile, not checked | a compile error if the compiler can see it for certain; otherwise it is not checked, and the result is unpredictable |

A runtime error reports the file and the line in the source where it happened, in debug and release builds. In an expression over several lines, that is the line of the operator or call that fails.

An error is listed in the chapter that contains the rule. Below the table, a chapter refers to the others where needed. A change of a rule also changes its row in the table.

## Relation to the compiler

The specification is leading. Where the compiler currently behaves differently, the specification describes the intended language and the difference is listed in [implementation-gaps.md](../../agent/implementation-gaps.md).

All keywords and symbols in this specification are defined as constants in `compiler/frontend/lang/spelling.hpp`. A spelling change must be made in both places.
