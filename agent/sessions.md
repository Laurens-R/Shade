# Sessions: the design after `import`

Discussed with the user on 2026-12-25. There is no design in `/docs` yet, and nothing may be built before there is one. [Import](../docs/compiler/source-loading.md) comes first.

## What the user wants

- A `runtime` that stays alive and accepts more code over time, which is appended to what is already there.
- The **host** sends that code, not a person who types it.
- This came instead of hot reloading, which the user would ideally want too. Hot reloading is not part of this.

## Proposals, discussed but not approved one by one

- Each input is compiled against the definitions that exist, and existing code is never compiled again: an old call must keep the overload that it has already chosen.
- Strictly appending: a name that exists is an error. Replacing a function can be added later, with calls through a table.
- An input that does not compile leaves nothing behind.
- Everything that is loaded is visible to later inputs, and a file is loaded once for each session.
- A runtime error stops the input, but not the session. `exit` ends the session. `main` only runs for the first program.
- The host gives each input a name for errors.

## What it changes

- Compiler: the definitions and tokens stay, because an instance of generic code parses the tokens of its template again. The AST has pointers to the tokens, so the list may not move when it grows.
- Bytecode: must refer to functions, types and variables of earlier inputs.
- Runtime: `load` is now allowed once, module variables are one piece of memory, and a runtime error ends the program. All three change.
- Memory: the code of module-level statements could be released after it has run, except lambdas.

- Optimizer: a release build removes [everything that the program does not use](../docs/compiler/optimizer.md#7-functions-without-a-use) (Q537), so a later input could not call it. The design of sessions must decide how the definitions that later inputs can use stay, such as by emitting a function again when an input first uses it.

## What the design of `import` already prepares

Parts and files are only ever added, so a new input gets the next numbers. The set of loaded files can stay for the whole session.
