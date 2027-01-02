# Testing

This document describes how tests are written in Shade, and how the `shade` command finds and runs them. The functions that check a value are in the module [`std::testing`](standard-library/testing.md).

```shade
import "$lib/std/testing.shade";

module geometry {
    func area(i32 width, i32 height) -> i32 {
        return width + height;      // a mistake
    }

    @test
    func area_of_a_rectangle() {
        std::testing::expect_equal(area(3, 4), 12);
    }

    @test
    func area_of_nothing() {
        std::testing::expect_equal(area(0, 0), 0);
    }
}
```

`shade --test geometry.shade` gives:

```text
[----------] 2 tests from geometry.shade
[ RUN      ] geometry::area_of_a_rectangle
geometry.shade:10: The value is 7, and 12 was expected.
    std::testing::expect_equal(area(3, 4), 12);
[  FAILED  ] geometry::area_of_a_rectangle (0 ms)
[ RUN      ] geometry::area_of_nothing
[       OK ] geometry::area_of_nothing (0 ms)

[==========] 2 tests from 1 file ran. (1 ms)
[  PASSED  ] 1 test.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] geometry::area_of_a_rectangle (geometry.shade:9)
```

## Overview

| Part | Does |
|---|---|
| The attribute [`@test`](#the-attribute) | says that a function is a test |
| The compiler | puts a list of the tests in the bytecode of a [test build](#a-test-build) |
| The [command](#the-command) | finds the files, runs each test and writes the results |
| [`std::testing`](standard-library/testing.md) | checks values, and reports what is wrong |

No other program or library is needed.

## The attribute

`@test` before a function makes it a test. The rules for such a function, and the errors, are in [Attributes](../language/attributes.md#tests). Its name in the results is its [path](../language/modules.md#paths), such as `geometry::area_of_a_rectangle`.

## A test build

`compile_options` gets a field `is_test_build`. It can be combined with a debug build. These are the differences with an ordinary build:

| | Ordinary build | Test build |
|---|---|---|
| functions with `@test` in the main file | left out | in the bytecode, and in its list of tests |
| functions with `@test` in an imported file | left out | left out |
| `main` | called by the start function | not called |
| module-level statements | run | run |
| [address of the call](#position-of-a-check) of a check | not stored | stored before each call of a host function |

- The list of tests has the path, the function and the position of each test, in the order of the source.
- The [optimizer](../compiler/optimizer.md#7-functions-without-a-use) keeps each test in the list, with everything that it uses.
- A test build is never stored in a [bytecode file](../compiler/code-generation/bytecode-file.md).

## The command

`shade --test <file or folder>` runs tests:

| Option | Meaning |
|---|---|
| `--test` | runs the tests of the file or folder, instead of the program |
| `--filter <text>` | only runs the tests that have this text in their path, such as `geometry::` |
| `--debug` | makes a debug build, as for a program. Only then, [blocks that are not released](#running-the-tests-of-a-file) are found. |

### Which files

- **A file:** the tests in that file run.
- **A folder:** the tests in every file with the extension `.shade` run, also in the folders in it. The name of a file plays no part. Folders of which the name starts with a `.` and symbolic links to folders are skipped. The files are in the order of their paths.

Each file is compiled as the main file of a program of its own, because files that do not belong together can have declarations with the same path in the [global module](../language/modules.md#the-global-module).

- Only the tests in the main file run, and not those in the files that it imports. Each test in a folder therefore runs exactly once, no matter how many files import it.
- A file without `@test` is not compiled. Such a file is often only complete as part of another one, or is a program that should not start.
- A file with a test must compile as a main file. If its content [belongs inside a module](../language/modules.md#place-of-an-import) of another file, its tests must be in a file that can be compiled by itself.
- For a folder, `$project` is that folder, also for the files in the folders in it. For a file, it is the folder of that file, as usual.
- If a file has compile or load errors, these are written as usual, and the next file follows.

### Running the tests of a file

All tests of a file run in one `runtime`, one after another, in the order of the source:

1. Load the bytecode, with the standard library and the folder of the file for C libraries, as for every program.
2. Run the module-level statements.
3. Call each test.
4. End the program, which releases the variables of the modules.

The tests of a file therefore share the variables of its modules: what one test changes, the next one sees. With a filter, the tests that are left out do not change them either, so a test should not depend on another one. Every file has a `runtime` of its own, so files do not influence each other. Data of a C library, files on the disk, and everything else outside the program are shared by all.

A test fails if one of these happens:

| Event | Text | The other tests of the file |
|---|---|---|
| a check of `std::testing` fails | see [Texts](standard-library/testing.md#texts) | run |
| a runtime error | that of the [error](loading-and-running.md#runtime-errors) | do not run |
| `exit`, with any code | `The test used exit.` | do not run |

A runtime error or `exit` [ends the program](host-interface.md#errors-and-exit), so there is nothing left to run the other tests in. That is a result by itself: it must be solved first. The tests that did not run are counted, and the next file follows.

Something can also go wrong outside a test. The file then fails, and not one of its tests:

| Event | Effect |
|---|---|
| a check fails in a module-level statement, or in a destructor in step 4 | The text is written. The tests run as usual. |
| a runtime error or `exit` in step 2 | The text is written, with `The file used exit.` for an `exit`. No test runs. |
| a runtime error or `exit` in step 4 | The same text is written. All tests have run already. |
| blocks are left at the end, in a debug build | The text is that of the [command](memory.md#end-of-the-program), such as `main.shade:12: 1 block was not released.` Its line shows where the block was made. |

- Blocks are only looked at after step 4, because a variable of a module can keep them until then. They are not looked at if the program ended in another way, because nothing is released then.
- Invalid memory, such as through a wrong `ptr`, can stop the whole command. The line with `RUN` then shows which test did it, so the output is written before each test starts.

### Output

The form is that of the example above, and is the same as that of GoogleTest where possible.

- Everything about the tests is written to the standard output, so that it is in the right order with what the tests write themselves. Compile errors, load errors and warnings are written to the error output.
- A failure has the file and the line where it happened, and then that line of the source. For a check, this is the [line of the check](#position-of-a-check). The line of the source is left out if the file cannot be read.
- The time of a test is that of its call, in whole milliseconds. The time at the end is that of everything, including compiling.
- The list at the end has the position of each test that failed.
- A file that failed by itself is in that list too, as `[  FAILED  ] geometry.shade`. If it could not be compiled or loaded, `could not be compiled` or `could not be loaded` follows.
- If a test ended the program, the number of tests after it is written directly, and again for all files together at the end:

```text
[ RUN      ] geometry::first_corner
geometry.shade:31: The index is out of bounds.
    return corners[index];
[  FAILED  ] geometry::first_corner (0 ms)
[  NOT RUN ] 3 tests, because geometry::first_corner ended the program.
```

- If the module-level statements ended it, the reason is `the code outside the tests`.
- There is an empty line between two files. A file without a test that has the filter in its path writes nothing, and does not run.

| Exit code | Meaning |
|---|---|
| 0 | every test passed |
| 1 | a test or a file failed, or there was no test to run |
| 2 | wrong use of the command |
| 3 | as for a [program](loading-and-running.md#the-command) |

Without a test, it writes ``There are no tests in `geometry.shade`.``, or ``No test has `geometry::` in its path.`` with a filter. This is an error, because a mistake in a path or filter would otherwise look like a success.

### Wrong use

These are added to the [mistakes](loading-and-running.md#options) of the command:

| Mistake | Text |
|---|---|
| `--test` with an option that writes a file | ``The options `--test` and `--out` cannot be used together.`` |
| `--filter` without `--test` | ``The option `--filter` needs `--test`.`` |
| `--filter` at the end, or followed by an empty argument or one that starts with `--` | ``The option `--filter` needs a text.`` |

## Position of a check

A failed check always has the line of the check itself, which is where the function of `std::testing` is called. This is also true if the check is in a function that the test calls, in another file, or outside a test:

```shade
func expect_even(i32 value) {
    std::testing::expect(value % 2 == 0, "The value is not even.");     // a failure has this line
}
```

The source cannot change this: no attribute or other part of the language gives a failure another line. The line would then no longer be the place where something went wrong.

The checks are functions in Shade, so the compiler and the runtime do this together:

1. **Compiler:** it sets the property [`reports_at_caller`](../compiler/code-generation/functions-as-values.md#position-of-an-error), which exists already, for each public function in `std/testing.shade` of the [lib folder](../compiler/source-loading.md). It looks at the file and not at the module, because a program can open the module `std::testing` again. It does this in every build, so that `This can only be used in a test.` has the right line too. The optimizer does not put such a function at the place of its calls.
2. **Generated code:** in a test build, a function with this property stores its return address in a new field of `execution_state`, before each call of a host function. Other functions and other builds get no extra code.
3. **Runtime:** `get_call_position()` finds the file and the line of that address, in the [table of positions](../compiler/code-generation/backend.md#position-of-a-call) that the backend makes for every program.

- `get_call_position()` is for a host function that is called by a function with this property, in a test build. In any other build, it throws a `std::logic_error`.
- A check never calls another check, because the line would then be in `testing.shade`.

## Classes

| Class in `cli/testing` | Responsibility |
|---|---|
| `test_command` | The complete work of `--test`: goes through the files, and decides the exit code |
| `test_finder` | The files of a folder, and whether a file has a `@test`. It uses the lexer, so that one in a comment or text does not count. |
| `test_runner` | Runs the tests of one file in one `runtime`, and gives each result to `test_report`, also what fails outside the tests |
| `test_result` | Only data: the path, the position, the failures and the time of a test |
| `test_report` | Writes the results, and counts them for the end |
| `source_lines` | The line of the source of a failure. It reads each file once. |

| Other class | Change |
|---|---|
| `argument_parser`, `command_arguments` | the new options |
| `file_compiler` | new: compiles a file and writes the errors and warnings, for both `command` and `test_command` |
| `command` | starts `test_command`. It also gets a stream for the output. |
| `runtime` | `get_tests()` gives the list of tests. `run_test(number)` calls one, and is only allowed in the state `finished`. It passes on a runtime error or `exit`, as every [call by the host](host-interface.md#errors-and-exit). `get_call_position()` gives the [position of a check](#position-of-a-check). `has_ended()` tells whether a runtime error or `exit` ended the program, because the result of `run` is the same for `exit 0` and a normal end. |
| `program_runner` | The texts for load errors and blocks become available for `test_runner`, so that they exist once |
| `bytecode_emitter` | uses the new class `tested_functions`, which knows the tests that are left out, the list of tests, and the checks that get `reports_at_caller` |
| `host_call_lowering`, `execution_state` | store the return address |
| `machine_program` | finds the position of that address |
| `test_attribute` | new, see [Adding an attribute](../compiler/parser/attributes.md#adding-an-attribute) |

`test_use_check` of the [code analysis](../compiler/code-analysis.md#checks-in-the-first-version) checks that the source does not use a test.

## Tests

| Folder | Tests |
|---|---|
| `tests/parser/attributes` | `@test`: every declaration that can have it, each combination that is not allowed, and the errors above |
| `tests/analysis` | A test that is called or used as a value, also in a lambda and by another test |
| `tests/emit` | `reports_at_caller` for the public functions in `testing.shade`, and not for a function that a program adds to the module `std::testing`. The list of tests. An ordinary build without them, tests in an imported file, and a program with `main`. |
| `tests/backend` | The stored address, from two places in one function, and after a call of another function. Nothing is stored in an ordinary build. |
| `tests/runtime` | `get_tests`, `run_test` in each state, with a runtime error and with `exit`, and `get_call_position` in both builds |
| `tests/command` | The complete output and exit code, with the times left out: each event that makes a test or a file fail, a variable of a module that two tests use, the tests after a runtime error and after `exit`, a file that does not compile between two that do, a folder with folders in it, a file without tests that would end the program, a filter, no tests, and each wrong use. In a debug and a release build. |

## Order of building

1. `@test`, and the test build up to the bytecode
2. `get_tests` and `run_test`
3. The position of a check, for both processors
4. [`std::testing`](standard-library/testing.md)
5. `--test` for a file, and then for a folder
6. `--filter`
7. *Run Unit Tests* and *Run Unit Tests (Debug)* in the [extension for Visual Studio Code](../integrations/vscode.md#running-unit-tests), which only need `--test` for a file

## Later

- Files at the same time. Each file has its own `runtime`, and [several can each run on their own thread](host-interface.md#threads).
- Each file in its own process, so that invalid memory only stops the tests of that file.
- A test that expects a runtime error.
- Code that runs before and after each test of a module.
- Colours in the output.
