# Modules

## Defining a module

A module groups declarations under a name.

```shade
module geometry {
    struct point {
    }

    func area(i32 width, i32 height) -> i32 {
        return width * height;
    }

    module shapes {
        struct circle {
        }
    }
}
```

- A module can contain modules, structs, functions, variable declarations and statements.
- Modules can be nested to any depth.
- A file can contain several modules next to each other.
- A module can be empty.
- A module can be opened again to add declarations, in the same file or in another one. All parts together form one module.

```shade
module geometry {
    struct point { }
}

module geometry {       // adds to the same module
    struct line { }
}
```

The name of a module is a single identifier. `module a::b { }` is an error; nest the modules instead.

## Visibility

Every declaration is public, unless it is marked with `private`.

- A private module, struct, enum, function or variable can only be used inside the module that contains it, including the modules nested in it.
- A private field, method or constructor can only be used inside its struct.

```shade
struct file {
    private i32 handle;
    string name;
}

module m {
    private func helper() { }
    func run() { helper(); }
}

m::helper();        // error: helper is private
```

## Importing files

A file uses the declarations of another file by importing it.

```shade
import "geometry.shade";

geometry::point p;
```

- Each file is loaded once, however often it is imported.
- Files can import each other, directly or through other files. This is not an error. The compiler keeps track of the files that are already loaded and of those that are being loaded. Importing such a file again has no effect, so a cycle always ends.
- All imports are performed before any code is compiled. Together, the files form one big source, which is then compiled as a whole.

- The content of the imported file replaces the import. Module-level statements can therefore come before and after it.
- An import can be placed anywhere in a file, but not inside a module, struct or function.

```shade
i32 x = 1;              // runs first
import "a.shade";       // then the statements of a.shade
i32 y = 2;              // runs last
```

The path of an imported file is resolved in this order. The first file that exists is used:

1. relative to the file that contains the import
2. relative to the project folder, which is the folder of the main file: the file that is given to the compiler
3. relative to each search folder that was given to the compiler

## The global module

Everything outside a module belongs to the global module. It has no name and its path is empty.

## Paths

A path names a declaration through its enclosing modules, separated by `::`.

| Declaration | Path |
|---|---|
| struct `d` in the global module | `d` |
| struct `b` in module `m` | `m::b` |
| struct `a` in module `n` in module `m` | `m::n::a` |
| function `f3` in module `m` | `m::f3` |
| method `f2` of struct `c` in module `m` | `m::c::f2` |

A path that starts with `::` starts at the global module: `::m::b`. Use this to reach a name that is hidden by a nearer one.

## Name lookup

- Declaration order does not matter. A type, function or module can be used before the place where it is defined.
- A relative path is looked up in the current module first, then in each enclosing module, up to and including the global module. The first match is used.
- Primitive types are found from every module.

Inside a function, a variable name is looked up in this order:

1. the parameters and local variables of the function
2. the fields of the struct, if the function is a method
3. the variables of the module

Inside a method, a function name is looked up in the methods of the struct first, then in the module.

## Name conflicts

- Two structs cannot have the same path, unless they have a [different number of generic parameters](generics.md#structs-with-the-same-name).
- A function cannot have the same name as a variable in the same module.
- A method cannot have the same name as a field of the same struct.
- Functions can have the same path if their parameter types differ. See [Overloading](functions.md#overloading).

## Module-level statements

Statements, including `if`, `for` and `while`, are allowed directly in a module and in the global module.

```shade
module counter {
    i32 start = 10;
}
```

## Program start

A program starts with its module-level statements. If the global module contains a function `main`, it is called after them. `main` is optional.

```shade
i32 limit = 10;     // runs first
print(limit);

func main() { }     // optional, runs last
```

Within a file, module-level statements run in source order, from top to bottom. The statements of a module run at the place where the module is written. Using a variable of a module further down, before it has its value, is a compile error.

```shade
i32 a = 1;          // first

module m {
    i32 b = 2;      // second
}

i32 c = m::b;       // third
```

`main` has no parameters and no return type: `func main() { }` is the only form. Setting an exit code is left to a library function.

For a program of several files, the order in the [big source](#importing-files) counts.
