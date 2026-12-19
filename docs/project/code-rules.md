# Coding rules

## Language
- The entire project is written in the latest version of C++ (26 at the time of writing). Always prefer modern ways of doing things in C++ above older C++ language versions. Avoid C++ elements that have been deprecated in later versions.

## Naming conventions

- all names (functions, classes, namespaces, variable names, methods, etc) are named in a lower case mannner. seperate words are seperated by underscore. For example: logic_parser, apply_type_check)
- all names are written out fully, never abbreviated. so for example: 'define_points' instead of 'def_pts'.
- always use descriptive names that actually tell us what symbols contain, mean or do. for example:
    - a function/method-name: apply_typechecks_after_first_parse_pass
    - a variable-name: all_types_in_struct
- constant values and/or simple constexpressions that evaluate to a value must be written in capital letters and prefixed by CONST. For example CONST_SOME_MAXIMUM_NUMBER.
- constexpr functions follow regular naming conventions.
- if-then-else/conditional blocks are always within curly braces. No single line statements like if(condition) continue;
- loop bodies are also always within curly braces.

## Comments
- only comment if it is ambiguous what the code is doing and only explain the WHY the code is doing things. The WHAT we can always distill from the code itself.

## Code structure

### Structure
- Always follow DRY and SOLID principles as much as possible. Repeated tasks prefer for seperate functions, methods within the same struct/class/module/namespace or new ones if that is logical.
- Always try to figure out if certain logic and related domains have already been implemented to again make sure that you don't repeat yourself. If additional logic is needed in those domains: extend and use them, instead of introducing a new section in the code base which is a different version of the same domain. For example: there is a single place in the code base that stores and resolves type information. Never re-invent the wheel in that case, always use (and if needed extend) the already existing code for that particular domain.

### Code files

- classes are always defined in both a .cpp and .hpp file. The only exceptions are templated classes, which may only have a .hpp file.
- always put seperate structs/classes into seperate source files
- A class should always be structured in the following way:
    - private fields
    - public fields
    - private methods
    - public methods
- private fields in classes or structs should always be prefixed with and 'p_';
- Includes are always defined in the following logical order:
    - STL includes
    - Vendor includes
    - Other subsystem includes
    - Local includes
- Per logical include grouping, the includes are alphabetically sorted.
- Always avoid indirect inclusion of classes and types. If type is directly needed, always directly include it's corresponding header. Never assume that types are included indirectly through some other header for a specific type. (exceptions are instances where for example the STL recommends against including a specific type header, because it is subject to change)
- Always only include public API headers, never include internal header files.
- prefer const references over pointers.
- prefer constness unless there is a reason why something should be mutable.
- only use pointers in case pointer arithmetic is required or when from a conceptual level we are dealing with memory locations, or larger sections of memory with related data.
- always prefer const pointers unless there is a reason why something should be mutable.
- Storage of pointers should always happen in unique and/or shared pointers depending on required ownership semantics.
- In terms of storage always avoid raw pointers as much as possible. Try to always use shared_ptr and/or unique_ptr.
- For passing pointers around as function arguments for example or for temporarily storing them, raw pointers are permitted, but always follow the const preference rules mentioned earlier.

## Performance

- Always try to follow the following utilities to ensure optimal performance (and in this order):
    - Compile time logic (through constant expressions/evals, type traits or templates if there is no other compile time mechanism available) for compile time execution, evaluations, or lookups
   - Cache-friendliness of code and data structures
   - Always check data size vs data structure. Sometimes arrays are faster than trees if it fits the cache better or where there is a tipping point between choosing one datastructure over the other.
- Always measure through the benchmark project, don't assume.