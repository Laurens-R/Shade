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

All parts of a module must have the same [visibility](#visibility): if one of them is marked with `private`, every other part must be as well.

```shade
private module helpers { }
module helpers { }      // error: the first part is private
```

The name of a module is a single identifier. `module a::b { }` is an error; nest the modules instead.

## Visibility

Every declaration is public, unless it is marked with `private`.

- A private module, struct, enum, function or variable can only be used inside the module that contains it, including the modules nested in it.
- A private field, method or constructor can only be used inside its struct. For a generic struct, that is the struct with the same arguments: a method of `box<i32>` cannot use the private members of a `box<i64>`.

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
- An import can be placed anywhere, see [Place of an import](#place-of-an-import).

```shade
i32 x = 1;              // runs first
import "a.shade";       // then the statements of a.shade
i32 y = 2;              // runs last
```

### What an import makes visible

A declaration of a loaded file can be used in every other file, also in one that does not import it itself. An import therefore only determines which files are loaded, and [where](#place-of-an-import) their content is.

```shade
// main.shade
import "game.shade";    // game.shade imports geometry.shade

geometry::point p;      // allowed
```

The [global module](#the-global-module) is shared by all files too, and `private` does not hide anything in it from another file. A file that is meant to be used in other programs should therefore put its declarations in a module of its own.

### Place of an import

An import has no knowledge of the language: it only puts the content of the file in its place. It can therefore be placed anywhere, also inside a module, struct or function. The result must be valid Shade, as if the content had been written there.

```shade
module geometry {
    import "shapes.shade";      // everything in shapes.shade belongs to geometry
}
```

- Because each file is loaded once, only the first import in the big source has an effect. Another import of `shapes.shade`, in or outside another module, adds nothing.
- A bracket or statement can start in one file and end in another. If a `}` is missing in an imported file, the error can therefore be reported in the file after it.
- A comment, string or other token must end in the file in which it starts.

### Finding a file

An imported file is looked for in this order. The first file that exists is used:

1. in the folder of the file that contains the import
2. in the *lib folder*. For the [`shade` command](../runtime/loading-and-running.md#the-command), that is the folder `lib` next to the command itself. A host that uses the compiler chooses this folder, or has none.

```shade
import "shapes/circle.shade";
import "shapes\\circle.shade";      // the same file
import "/shared/colors.shade";      // an absolute path
```

- Both `/` and `\` can be used between folders, on every platform. In a string, a `\` is written as `\\`.
- The path is used as it is written, so with the extension.
- An absolute path is used directly.
- If the compiler receives a text instead of a main file, that text has no folder. An import in it then only uses step 2.

#### Fixed folders

A path can start with the name of a folder. It then leads to the same file from everywhere, also if the file with the import is moved:

| Name | Folder |
|---|---|
| `$project` | the *project folder*: the folder of the main file, which is the file that is given to the compiler. A host that uses the compiler can choose another folder. |
| `$lib` | the lib folder |

```shade
import "$project/shapes/circle.shade";
import "$lib/json.shade";
```

- The name is replaced by the complete path of the folder. The file is only looked for there, and not in the steps above.
- The name must be the whole first part of the path, up to the first `/` or `\`, and is case-sensitive. `$library/a.shade` is an error, and not a file in `$lib`.
- Every other name that starts with a `$` is an error there. In the rest of the path, a `$` is an ordinary character. A folder that is really called `$lib` can be reached with `./$lib/a.shade`.
- If the compiler receives a text instead of a main file, there is only a `$project` if the host has chosen the folder. Without a lib folder, there is no `$lib`. Using a name without a folder is an error.

#### The same file

Two imports are of the same file if they lead to the same place after `..` and symbolic links have been followed. The text of the import does not matter: `import "circle.shade";` in two folders can load two different files. The main file counts as loaded from the start, so importing it has no effect.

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
- For the type of a struct, the number of generic arguments is part of the match. A struct with the same name and another number of generic parameters is skipped, and the search continues in the next enclosing module. If the arguments are not written but derived, only the structs in the nearest module that has the name are considered. See [Structs with the same name](generics/creating-structs.md#structs-with-the-same-name).
- Primitive types are found from every module.

Inside a function, a variable name is looked up in this order:

1. the parameters and local variables of the function
2. the fields of the struct, if the function is a method
3. the variables of the module

Inside a method, a function name is looked up in the methods of the struct first, then in the module.

## Name conflicts

- Two structs cannot have the same path, unless they have a [different number of generic parameters](generics/creating-structs.md#structs-with-the-same-name).
- A function cannot have the same name as a variable in the same module.
- Two variables in the same module cannot have the same name.
- A module, struct, enum, function and variable cannot have the same path as one of another kind. A module and a struct can therefore not share a name either.
- Two enums cannot have the same path.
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

Within a file, module-level statements run in source order, from top to bottom. The statements of a module run at the place where the module is written. Using a variable of a module further down, before it has its value, is a compile error. This also holds for assigning to it, and for using the variable in its own initial value.

```shade
i32 a = 1;          // first

module m {
    i32 b = 2;      // second
}

i32 c = m::b;       // third

d = 1;              // error: d is declared further down
i32 d = d;          // error: d has no value yet
```

A function can use such a variable too, and can be called before the variable has its value. This is a compile error if the compiler can see it for certain. Otherwise the function reads the [zero value](variables.md#zero-value) of the type. If the type has no zero value, it is a runtime error. It is also a runtime error if the zero value needs a constructor, because a constructor only runs at the declaration. The same holds for a struct with a destructor, directly or in a field or element, because the destructor would otherwise run for a value that was never made. It also holds after such a struct has been [released](structs.md#constructors-and-destructors) at the end of the program.

The compiler sees it for certain if every path of the function reaches the use, directly or through other functions that it always calls. Assigning to the variable counts as a use, as in a module-level statement. A call to a [function value](functions.md#functions-as-values) is never certain.

```shade
func get_limit() -> i32 { return limit; }

print(get_limit());     // error: limit has no value yet
i32 limit = 10;
print(get_limit());     // 10
```

`main` has no parameters and no return type: `func main() { }` is the only form. An exit code is set with [`exit`](statements.md#ending-the-program).

When the command runs the [tests](attributes.md#tests) of a file, the module-level statements run first as usual. The tests are then called instead of `main`.

The [host](functions.md#exchanging-values-with-the-host) can keep the program after that, and call its functions. In a release build, such a function needs [`@preserve`](attributes.md#functions-that-stay). The variables of modules then keep their value until the host ends the program. See [Host interface](../runtime/host-interface.md#calling-shade).

For a program of several files, the order in the [big source](#importing-files) counts.

## Errors

| Error state | Raised when | Reported |
|---|---|---|
| Path as the name of a module | A module is defined with a path, as in `module a::b { }` | compile |
| Parts with a different visibility | A module is opened again, and only one of the two parts is marked with `private`. Reported at the part that differs from the first one. | compile |
| File not found | An imported file does not exist in any of the places where it is [looked for](#finding-a-file) | compile |
| Unknown folder name | The path of an import starts with a `$`, but not with `$project` or `$lib` | compile |
| Folder does not exist | An import uses `$project` in a program without a project folder, or `$lib` without a lib folder | compile |
| File cannot be read | An imported file exists, but cannot be read | compile |
| Unknown name | A relative path has no match in the current module, any enclosing module or the global module, or a path that starts with `::` does not exist | compile |
| Private declaration | A private module, struct, enum, function or variable is used outside the module that contains it | compile |
| Private member | A private field, method or constructor is used outside its struct. A struct with other generic arguments is another struct. | compile |
| Struct already exists | Two structs have the same path and the same number of generic parameters | compile |
| Enum or variable already exists | Two enums have the same path, or two variables in the same module have the same name | compile |
| Name of another kind of declaration | A module, struct, enum, function or variable has the same path as a declaration of another kind | compile |
| Method with the name of a field | A method and a field of the same struct have the same name | compile |
| Function already exists | Two functions have the same path and the same parameter types | compile |
| Variable has no value yet | A module-level statement uses or assigns to a variable of a module whose declaration runs later, or that variable is used in its own initial value | compile |
| Function uses a variable without a value | A function is called that uses a module variable before its declaration has run. A compile error if the compiler can see it for certain, and otherwise a runtime error if the type has no zero value, or if a constructor is needed for it. A variable of any other type then has its zero value. | compile, runtime |
| Too many variables | The variables of all modules take more than 1 GiB together. Reported at the first one that does not fit. | compile |
| Invalid `main` | The function `main` in the global module has parameters, generic parameters or a return type | compile |

Not an error: importing a file more than once, or files that import each other.
