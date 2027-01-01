# Parser

The parser converts the tokens of the lexer into two results:

- the **program structure**: all modules, types, functions and variables of the program, with their paths
- an **AST** (abstract syntax tree) for each executable part, such as a function body

The [language specification](../language/readme.md) defines what the parser must accept. This document describes how the parser does it. Where the code currently behaves differently, the difference is listed in [implementation-gaps.md](../../agent/implementation-gaps.md).

## Contents

The design is divided over the files in `parser/`. Only open the file that you need.

| File | Sections |
|---|---|
| [parser/code-layout.md](parser/code-layout.md) | Source files, Adding a language construct, Tests |
| [parser/code-map.md](parser/code-map.md) | Pass 1: the code map, Constructs per scope, Token kinds, Token positions, Example |
| [parser/range-parser.md](parser/range-parser.md) | The range parser, Instructions, Results, Rules for Shade |
| [parser/definitions.md](parser/definitions.md) | Pass 2: program structure and AST, Registering definitions, Dividing a path, Finding a name, Functions with the same name, Fields, Functions, Generic parameters |
| [parser/type-expressions.md](parser/type-expressions.md) | Type expressions, Constant expressions |
| [parser/enums.md](parser/enums.md) | Enums: code map, registering, integer type, names and values, zero value, errors |
| [parser/constants.md](parser/constants.md) | Constants: what is stored, local constants, constants of a module, using and calculating them, new arrays, generic code, errors |
| [parser/struct-instances.md](parser/struct-instances.md) | Instances of generic structs, Finding or creating an instance, Fields and signatures, Method bodies, Errors in an instance, Limits |
| [parser/function-instances.md](parser/function-instances.md) | Instances of generic functions, Finding or creating an instance, Methods with their own generic parameters, Bodies, Errors and limits |
| [parser/attributes.md](parser/attributes.md) | Attributes and external functions: what is stored, the attributes that exist, adding one, steps, external functions, errors |
| [parser/bodies.md](parser/bodies.md) | Bodies, Host |
| [parser/expressions.md](parser/expressions.md) | Expressions, 1. Declaration or assignment, Compound operators, Inferred types, 2. From tokens to a flat list of nodes, Moved arguments, Written generic arguments, 3. From a flat list to a tree |
| [parser/chains.md](parser/chains.md) | Chains |
| [parser/lambdas.md](parser/lambdas.md) | Lambdas: recognising, code map of the body, steps, names in the body, captured variables, AST, errors |
| [parser/simd.md](parser/simd.md) | SIMD: types, nodes, type rules, calculating with arrays |
| [parser/aliases.md](parser/aliases.md) | Aliases: the original type, its place in each step, errors, order of building |
| [parser/ast.md](parser/ast.md) | AST nodes, Errors, Ownership and lifetime |

## Overview

Parsing happens in two passes over the same list of tokens. For a program of several files, [`source_loader`](source-loading.md) has already joined their tokens, and no `import` is left in the list.

```text
tokens ──> pass 1: first_mapping_pass ──> code map
                                             │
tokens ──────────────────────────────────────┤
                                             v
                             pass 2: second_parsing_pass
                                             │
                                             ├──> program structure
                                             └──> AST per function body
```

| Pass | Question it answers | Result |
|---|---|---|
| 1 | Where is everything? | A code map: the token ranges of modules, structs, functions, `if` blocks, loops and statements |
| 2 | What does it mean? | Registered definitions with resolved types, and AST nodes |

The split exists because [declaration order does not matter](../language/modules.md#name-lookup) in Shade. A function can use a type that is defined further down, so all names must be known before the first body is parsed. It also keeps pass 2 simple: it knows the exact range of every construct, and does not have to search for where one ends.

The class `parser` runs both passes. It receives a `compile_context`, which holds the program structure and the diagnostics, and the tokens:

```cpp
auto parser = shade::parser(context, tokens);
parser.first_mapping_pass();
parser.second_parsing_pass();
```
