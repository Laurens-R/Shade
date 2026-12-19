# Shade language specification

This folder contains the language specification for Shade.

Everything stated in this specification is defined behaviour. If something is not stated here, it is not defined, and it must be specified before it is built.

## Chapters

| Chapter | Contents |
|---|---|
| [Lexical structure](lexical-structure.md) | source files, comments, identifiers, keywords, literals, tokens |
| [Types](types.md) | primitive types, strings, enums, arrays, references, null, conversions, layout |
| [Modules](modules.md) | modules, paths, name lookup, module-level statements |
| [Structs](structs.md) | structs, fields, methods, constructors and destructors, `new`, copying and moving |
| [Functions](functions.md) | function definitions, parameters, calls, overloading, lambdas, external functions |
| [Variables](variables.md) | declarations, zero values, assignment, scope |
| [Expressions](expressions.md) | operators, precedence, calls, conditional expression |
| [Statements](statements.md) | blocks, if, while, for, foreach, return, break, continue, exit |
| [Generics](generics.md) | generic functions and structs |
| [Attributes](attributes.md) | attribute syntax, existing attributes |
| [Grammar](grammar.md) | the combined grammar |

## Relation to the compiler

The specification is leading. Where the compiler currently behaves differently, the specification describes the intended language and the difference is listed in [implementation-gaps.md](../../agent/implementation-gaps.md).

All keywords and symbols in this specification are defined as constants in `compiler/lang/spelling.hpp`. A spelling change must be made in both places.
