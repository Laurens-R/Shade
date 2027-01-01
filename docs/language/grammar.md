# Grammar

This chapter combines the syntax of the other chapters. The other chapters describe the meaning, and they take precedence if there is a difference.

Notation: `[ x ]` is optional, `{ x }` is zero or more times, `x | y` is a choice.

## Program and declarations

```ebnf
program             = { module_member } ;

import              = "import" string_literal ";" ;           (* anywhere, see below *)

module_member       = { attribute } [ "private" ] ( module_definition
                                                  | struct_definition
                                                  | enum_definition
                                                  | function_definition
                                                  | external_function
                                                  | variable_declaration ";" )
                    | statement ;

external_function   = [ "ref" ] "func" identifier             (* "ref" with @external_c *)
                      "(" [ parameter { "," parameter } [ "," "..." ] ] ")"    (* "..." with @external_c *)
                      [ "->" type_expression ] ";" ;

enum_definition     = "enum" [ primitive_type ] identifier    (* an integer type *)
                      "{" enum_value { "," enum_value } "}" ;
enum_value          = identifier [ "=" expression ] ;

module_definition   = "module" identifier "{" { module_member } "}" ;

struct_definition   = "struct" identifier [ generic_parameters ]
                      "{" { struct_member } "}" ;

struct_member       = { attribute } [ "private" ] ( field_declaration
                                                  | constructor
                                                  | function_definition )
                    | destructor
                    | ";" ;

constructor         = "constructor" "(" [ parameter { "," parameter } ] ")" block ;
destructor          = "destructor" "(" ")" block ;

field_declaration   = type_expression identifier [ ( "=" | ":=" | "<-" ) expression ] ";" ;

function_definition = "func" identifier [ generic_parameters ]
                      "(" [ parameter { "," parameter } ] ")"
                      [ "->" type_expression ]
                      block ;

parameter           = type_expression identifier [ ( "=" | ":=" ) expression ] ;

generic_parameters  = "<" identifier { "," identifier } ">" ;

attribute           = "@" identifier
                      [ "(" ( type_expression
                            | [ attribute_argument { "," attribute_argument } ] ) ")" ] ;
attribute_argument  = identifier "=" expression ;             (* a constant expression *)
```

## Types

```ebnf
type_expression     = ( element_type | [ "owned" ] "(" element_type ")" )
                      { "[]" | "[" expression "]" } ;   (* a constant expression *)

element_type        = [ "owned" ] [ "const" ] [ "ref" ] { "ptr" }
                      type_name [ generic_arguments ] ;

type_name           = primitive_type | simd_type | path | function_type ;

function_type       = "func" "(" [ type_expression { "," type_expression } ] ")"
                      [ "->" type_expression ] ;                   (* only with "ref" *)

generic_arguments   = "<" type_expression { "," type_expression } ">" ;

primitive_type      = "bool" | "char" | "string"
                    | "u8" | "u16" | "u32" | "u64"
                    | "i8" | "i16" | "i32" | "i64"
                    | "f32" | "f64" ;

simd_type           = ( "simd128" | "simd256" ) "<" type_expression ">" ;     (* a number type *)

path                = [ "::" ] identifier { "::" identifier } ;
```

## Statements

```ebnf
block                = "{" { statement } "}" ;

statement            = variable_declaration ";"
                     | assignment ";"
                     | expression ";"
                     | return_statement ";"
                     | ( "break" | "continue" ) ";"
                     | "exit" [ expression ] ";"
                     | if_statement
                     | while_statement
                     | for_statement
                     | foreach_statement
                     | block
                     | ";" ;

variable_declaration = ( type_expression | "var" ) identifier [ ( "=" | ":=" | "<-" ) expression ] ;

assignment           = assignment_target assignment_operator expression ;
assignment_target    = ( path | "this" ) { "." identifier | "[" expression "]" | arguments } ;
assignment_operator  = "=" | ":=" | "<-"
                     | "+=" | "-=" | "*=" | "/=" | "%="
                     | "&=" | "|=" | "^=" | "<<=" | ">>=" ;

return_statement     = "return" [ expression ] ;

if_statement         = "if" "(" expression ")" block
                       { "else" "if" "(" expression ")" block }
                       [ "else" block ] ;

while_statement      = "while" "(" expression ")" block ;

for_statement        = "for" "(" for_initializer ";" expression ";" for_update ")" block ;
for_initializer      = variable_declaration | assignment ;
for_update           = assignment | expression ;

foreach_statement    = "foreach" "(" ( type_expression | "var" ) identifier "in" expression ")" block ;
```

## Expressions

Each level binds more tightly than the one above it.

```ebnf
expression          = conditional ;

conditional         = logical_or [ "?" expression ":" expression ] ;
logical_or          = logical_and { "||" logical_and } ;
logical_and         = comparison { "&&" comparison } ;
comparison          = bitwise_or [ comparison_operator bitwise_or ] ;
comparison_operator = "==" | "!=" | "<" | ">" | "<=" | ">="
                    | ":==" | "!==" ;
bitwise_or          = bitwise_xor { "|" bitwise_xor } ;
bitwise_xor         = bitwise_and { "^" bitwise_and } ;
bitwise_and         = shift { "&" shift } ;
shift               = additive { ( "<<" | ">>" ) additive } ;
additive            = multiplicative { ( "+" | "-" ) multiplicative } ;
multiplicative      = unary { ( "*" | "/" | "%" ) unary } ;
unary               = { "!" | "~" | "-" | "++" | "--" } postfix ;
postfix             = primary { "." identifier [ generic_arguments ] | "[" expression "]" | arguments }
                      [ "++" | "--" ] ;

primary             = literal
                    | "this"
                    | path [ generic_arguments ]                   (* arguments: a generic function as a value *)
                    | function_call
                    | conversion
                    | "lengthof" "(" expression ")"
                    | "byte_length" "(" expression ")"
                    | "substring" "(" expression "," expression "," expression ")"
                    | "sizeof" "(" ( type_expression | expression ) ")"
                    | simd_call
                    | struct_value
                    | "new" ( function_call | struct_value )
                    | array_value
                    | lambda
                    | "(" expression ")" ;

lambda              = [ "[]" | "[" capture { "," capture } "]" ]
                      "(" [ lambda_parameter { "," lambda_parameter } ] ")"
                      [ "->" type_expression ] block ;
lambda_parameter    = type_expression identifier ;
capture             = "ref" "this" | [ "ref" ] identifier ;

conversion          = ( primitive_type | "ptr" ) "(" expression ")"
                    | primitive_type "(" ")"                       (* the zero value *)
                    | simd_type "(" [ expression ] ")" ;

simd_call           = ( "simd_load" | "simd_cast" ) "<" type_expression ">" "(" expression { "," expression } ")"
                    | "simd_shuffle" "(" expression "," [ expression "," ] positions ")"
                    | simd_function "(" expression { "," expression } ")" ;
simd_function       = "simd_store" | "simd_select" | "simd_any" | "simd_all" | "simd_min" | "simd_max"
                    | "simd_abs" | "simd_sqrt" | "simd_floor" | "simd_ceil" | "simd_trunc" | "simd_round"
                    | "simd_sum" ;
positions           = "{" expression { "," expression } "}" ;      (* constant expressions *)

struct_value        = [ path [ generic_arguments ] ]
                      "{" [ field_value { "," field_value } ] "}" ;
field_value         = identifier ( "=" | ":=" | "<-" ) expression ;

array_value         = "{" [ argument { "," argument } ] "}"
                    | element_type "[" expression "]" { "[" expression "]" | "[]" } ;

function_call       = path [ generic_arguments ] arguments ;
arguments           = "(" [ argument { "," argument } ] ")" ;
argument            = [ "<-" ] expression ;
```

## Literals

```ebnf
literal             = integer_literal | float_literal | boolean_literal
                    | character_literal | string_literal | "null" ;

integer_literal     = decimal_literal | hexadecimal_literal | binary_literal ;
decimal_literal     = digits ;
hexadecimal_literal = "0x" hexadecimal_digit { [ "_" ] hexadecimal_digit } ;
binary_literal      = "0b" binary_digit { [ "_" ] binary_digit } ;

float_literal       = digits "." digits [ exponent ]
                    | digits exponent ;
exponent            = ( "e" | "E" ) [ "+" | "-" ] digits ;
digits              = digit { [ "_" ] digit } ;

boolean_literal     = "true" | "false" ;                       (* in any casing *)

character_literal   = "'" ( character | escape ) "'" ;
string_literal      = '"' { character | escape } '"' ;
escape              = "\" ( "n" | "t" | "r" | "0" | "\" | '"' | "'" )
                    | "\x" hexadecimal_digit hexadecimal_digit
                    | "\u{" hexadecimal_digit { hexadecimal_digit } "}" ;

digit               = "0" ... "9" ;
binary_digit        = "0" | "1" ;
hexadecimal_digit   = digit | "a" ... "f" | "A" ... "F" ;
```

An `import` can be anywhere between two tokens. It is replaced by the content of the file [before the other rules are applied](modules.md#place-of-an-import), so no other rule contains it.

For the definition of `identifier`, see [Identifiers](lexical-structure.md#identifiers).

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Unexpected token | A token does not fit in any rule at that place | compile |
| Missing closing bracket | A `(`, `{` or `[`, or the `<` of a list of generic parameters or arguments, is never closed | compile |
| Missing `;` | An import, field, external function or simple statement does not end with `;` | compile |
| Missing block | A module, struct, enum, function, constructor, destructor, lambda, conditional or loop has no `{` `}` | compile |
| Empty item in a list | A list contains two commas in a row, or starts or ends with a comma | compile |
| Empty list | There is nothing between the `{` `}` of an enum, or the `<` `>` of generic parameters or arguments | compile |
| Missing name | A module, struct, enum, function, parameter, variable or field has no name | compile |
| Declaration in the wrong place | A module, struct, enum or function is defined inside a block, or a constructor or destructor outside a struct | compile |
| `private` in the wrong place | `private` is not directly before a declaration in a module or struct, or is before a destructor | compile |
| Import without a string | `import` is not followed by a string literal | compile |

These are the general syntax errors. The other chapters list the errors that belong to their own rules, and take precedence if there is a difference.
