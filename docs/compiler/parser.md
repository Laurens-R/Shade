# Parser Overview

Parsing happens in two passes:

First an initial code structure pass. This pass identifies logical code blocks (modules, structs, functions) and withing those code blocks identify "ranges" within the code that represent declarations, type defintions, if-blocks, loops or other forms of statements. 

These range effectively become a code mapping of logical language concepts to the actual range of tokens that represent them. This allows for easier parsing from this point on, because we have identified the exact ranges in which declarations, types, functions, expressions, etc live.

These ranges are parsed by the generic range_parser. This range_parser constains all the methods to identify ranges of code based on keywords by utilizing methods that check for starting tokens, intermediate token patterns and ending tokens. The parse_methods class contains all the range_parser instantions required to parse the ranges for Shade. Notice how they always refer to constants as defined in the spelling subsystem of the compiler. Never work with string literals, always refer to spelling constants.

This first pass builds up the overall program structure. This allows (during the second pass) to lookup information about types, definitons etc no matter where they are located in code (to prevent that type lookups etc can only be looked up in parse order). Because we at least have some basic type info already in after this stage, we can already do some basic checks on typenames etc during the the second pass.

The second pass does a detailed analysis and takes the program structure created during the first pass as a starting point.

- First it parses structures/types in further detail. Ensuring that if code references to fields or certain field type information, that information is available.
- It also parses variable declarations, type instantions etc so any code referencing them can be succesfully resolved.

Please note that the above points further update the program structure into further detail, this still has no effect on the AST.

- Then the "executable" parts of the code are parsed: function bodies etc. Because all types and declarations are known at this point, all symbols referenced in expressions should be resolvable and checkable type-wise.

