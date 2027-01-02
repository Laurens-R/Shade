# Testing on both platforms

Instructions for an agent that builds or tests this project on macOS or on Windows. Written on 2026-12-23, at the request of the user.

| | macOS | Windows |
|---|---|---|
| Processor | ARM64 | x64 |
| C++ compiler | Clang of Apple | MSVC |
| Role | all development | building and testing the code for x64, and repairing it |
| Code of the machine layer | `compiler/backend/targets/native/machine/arm64` | `compiler/backend/targets/native/machine/x64` |

The two machines share the project through git. The user commits and pushes: only do that yourself if the user asks for it. Always ask if there are changes on the other machine that are not pushed yet, before you change anything.

## What is tested on Windows

Update this table in the same change as the code or the test run. It is how one machine knows what the other one has done.

| Part | macOS | Windows |
|---|---|---|
| everything before the backend | 1307 tests passed on 2026-12-23 | never built |
| `runtime` and `command` for part 1, with complete programs in `tests/programs` | all 1623 tests passed on 2026-12-23, not committed yet | never built. On the Mac, everything is compiled only, without the code for Windows. |
| part 2: functions of C and of the host | all 1691 tests passed on 2026-12-23, not committed yet | never built. On the Mac, compiled only, without `runtime/platform/windows`. |
| part 3: enums, structs, fixed arrays, `ref` and `ptr`, also for C and the host | all 1894 tests passed on 2026-12-23, not committed yet | never built. On the Mac, compiled only, without `runtime/platform/windows`. Start with `c_struct_calls`: a struct is passed by other rules than on macOS. |
| part 4: `new`, destructors, moving, dynamic arrays, and owned values for the host | all 2468 tests passed on 2026-12-24, not committed yet | never built. On the Mac, compiled only, without `runtime/platform/windows`. |
| part 5: strings and `char`, also for C and the host | all 2827 tests passed on 2026-12-25, not committed yet | never built. On the Mac, compiled only, without `runtime/platform/windows`. |
| the faster parser, and three crashes that its review found | all 3222 tests passed on 2026-12-25, not committed yet | never built. On the Mac, compiled only. A short text in a `cstring` has at most 15 characters there, and 22 on the Mac. If a test fails, run `cstring.*`, `name_table.*` and `path_utils.*` first |
| the faster emitter and backend | all 3194 tests passed on 2026-12-25, not committed yet | never built. On the Mac, compiled only, and compared with an interpreter in a small x64 emulator. If a test fails, run `integer_operations.*`, `comparison_operations.*` and `value_operations.*` first: constants are now part of the instructions. |
| part 6: function values and lambdas, also for C and the host | all 3172 tests passed on 2026-12-25, not committed yet | never built. On the Mac, compiled only, without `runtime/platform/windows`. If MSVC refuses something, look first at the templates in `runtime/host/function_creator.hpp` and `runtime/host/host_type.hpp`. |
| `import` | all 3286 tests passed on 2026-12-25, not committed yet | never built. On the Mac, compiled only, without `cli/platform/windows`. |
| the optimizer | all 3411 tests passed on 2026-12-26, in debug and release | never built. On the Mac, compiled only. The passes are the same for every platform, but the backend gets other bytecode in a release build. If a test fails only in release, run `bytecode_optimizer.*` first. |
| the new folders `compiler/frontend`, `compiler/backend` and `cli` | all 3494 tests passed on 2026-12-26, in debug and release, not committed yet | never built. On the Mac, compiled only. Only files, includes and `CMakeLists.txt` changed. |
| the options of the command, with the dumps | all 3525 tests passed on 2026-12-26, in debug and release, not committed yet | never built. On the Mac, compiled only. If a test fails, look first at the paths in `argument_parser.*` and `command_dump.*`. |
| bytecode files, `shade_runtime`, `shade-run`, `--out` and `--compile` | all 3640 tests passed on 2026-12-26, in debug and release, not committed yet | never built. On the Mac, compiled only, without `shared/runtime/platform/windows`. See [What to check](#what-to-check-for-standalone-programs). |
| the language server `shade-lsp` | all 3851 tests passed on 2026-12-26, in debug and release, not committed yet | never built. On the Mac, compiled only, without `integrations/lsp/platform/windows`. Run `document_uri.*` and `language_server_process.*` first: they show whether drive letters and the bytes of stdin and stdout are right. |
| the extension in `integrations/vscode` | `npm test` and `npm run test:editor` with VSCodium 1.143 passed on 2026-12-26, not committed yet | never tried. Run both. Check above all a path with a space or a drive letter in *Run*, and F5 in the folder of the extension. |
| `select`: values chosen without a branch | all 3898 tests passed on 2026-12-27, in debug and release, not committed yet | never built. On the Mac, compiled only. Run `comparison_operations.*`, `select_lowering.*` and `select_programs.*` first: `cmov` and `float_selection` are only for x64. |
| `std::hashing` | all 4465 tests passed on 2027-01-02, in debug and release, not committed yet | never built. On the Mac, `lib/std/native/platform/windows/digest.cpp` was not compiled. Run `standard_hashing.*` and `shade --test lib/std/shade/tests/hashing_tests.shade` first. |
| `std::random` | all 4469 tests in C++ and 337 in Shade passed on 2027-01-02, in debug and release, not committed yet | never built. `std::random_device` has other code there. Run `shade --test lib/std/shade/tests/random_tests.shade` first. |
| `std::crypto` | all 4471 tests in C++ and 355 in Shade passed on 2027-01-02, in debug and release, not committed yet | never built. `platform/windows/system_crypto.cpp` uses `bcrypt`. Run `shade --test lib/std/shade/tests/crypto_tests.shade` first: it has data that was encrypted by other programs. |
| `backend`, steps 1 to 5 of the [order of building](../docs/compiler/code-generation/backend.md#order-of-building) | 132 tests passed on 2026-12-23 | never built. On the Mac, the code and the tests are compiled only. |
| AVX for every program, and copying small structs without a call | all 4481 tests passed on 2027-01-02, in debug and release, not committed yet | compiled only. Run `float_operations.*`, `conversion_operations.*`, `comparison_operations.*`, `memory_lowering.*` and `program_entry.*` first: every program now uses the AVX form of the floating-point instructions, and `vmovups` for 16 bytes. |
| Small structs in registers | all 4521 tests passed on 2027-01-02, in debug and release, not committed yet | compiled only. Run `copied_struct_programs.*` and `*random_programs*` first: the optimizer is the same for both, but structs now give more `load`s, `store`s and registers. |
| bindings in `lib/vendor` | all 44 tests in `lib/vendor/macos/tests` passed on 2027-01-02, not committed yet. Those in `lib/vendor/win32/tests` are compiled only. | never run. Use `shade --test lib/vendor/win32/tests`, with and without `--debug`. Compare a size or constant that fails with the headers of Windows. |

Write in a cell: the result, the date and the commit. For x64 code that has only been compiled, write `compiled only`. Never write that x64 works because the tests on macOS pass.

## Rules

- The design is the same for both platforms. A result that differs between them is a mistake in the code of one of them, and never a reason to change a test.
- Write the x64 code in the same change as the ARM64 code, with the same tests.
- Every limit is the lowest one of all platforms, see [Limits](../docs/compiler/code-generation/limits.md). If Windows has a lower one, tell the user and lower it for both.
- Tests contain no conditions for a platform. If one is really needed, ask the user first.
- Only the folder of a processor and `stack_check_operations` and `program_entry` in it know the rules of a processor or an operating system. If something else needs a condition for Windows, the design says where it belongs. If it does not, ask the user.
- Use one build at a time, with at most 6 threads.

## On macOS

### Build and test

See [Build and test](next-steps.md#build-and-test).

### Compile the code for x64

The Mac cannot run x64 code. Never depend on Rosetta for it, and do not ask to install it: Apple is about to end its support (decided by the user on 2027-01-01). It can compile and link it, which finds most mistakes early. Do this after each change to `compiler/backend/targets/native/machine/x64`. It uses a build folder of its own:

```bash
/Applications/CLion.app/Contents/plugins/cmake/bin/cmake/mac/aarch64/bin/cmake -S . -B cmake-build-x64 -G Ninja -DCMAKE_MAKE_PROGRAM=/Applications/CLion.app/Contents/bin/ninja/mac/aarch64/ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_OSX_ARCHITECTURES=x86_64 -DCMAKE_GTEST_DISCOVER_TESTS_DISCOVERY_MODE=PRE_TEST
```

```bash
/Applications/CLion.app/Contents/plugins/cmake/bin/cmake/mac/aarch64/bin/cmake --build cmake-build-x64 --target tests -j 6
```

- CLion only hides its own build folders from git. Put a file `.gitignore` with the line `*` in `cmake-build-x64`, so that it is never committed.
- `PRE_TEST` is needed because the build otherwise runs the tests to make a list of them.
- CMake must choose the folder of the processor from `CMAKE_OSX_ARCHITECTURES` if that is set, and otherwise from `CMAKE_SYSTEM_PROCESSOR`.
- This uses the rules of macOS for calls, and not those of Windows. It says nothing about whether the code works.

## On Windows

### The first time

1. Read `CLAUDE.md`, this file and [next-steps.md](next-steps.md).
2. Run `git config core.autocrlf false` before the files are checked out. Otherwise git changes the line endings, also inside the texts of tests.
3. Use MSVC (decided by the user, Q345). CLion can choose MinGW by itself, so check this. The project needs CMake 4.3 and a compiler with C++26.
4. Build everything, and run the full suite. The parts before the backend have never been built on Windows, so expect errors of the compiler there. Repair these first, as separate changes.
5. Write what was needed, such as the version of the compiler, in this file.

### Build and test

In PowerShell, with the `cmake` of CLion or one that is installed:

```powershell
cmake -S . -B cmake-build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
```

```powershell
cmake --build cmake-build-debug --target tests -j 6
```

```powershell
.\cmake-build-debug\tests.exe --gtest_filter='integer_operations.*'
```

Use the *x64 Native Tools* prompt, so that the compiler is found.

### Order for the backend

Follow the [order of building](../docs/compiler/code-generation/backend.md#order-of-building). Do not start with a program that uses everything: a mistake in an early step makes all later ones fail.

1. `tests/backend/machine`, one group of operations at a time, starting with `program_entry`.
2. `tests/backend`.
3. The full suite.

### Where x64 on Windows is different

Look here first if a test only fails on Windows:

| Subject | Difference |
|---|---|
| Parameters | The first four are in `rcx`, `rdx`, `r8`, `r9` or `xmm0` to `xmm3`, by their place in the list. The caller keeps 32 bytes free above the return address. |
| Registers to keep | also `rdi`, `rsi` and `xmm6` to `xmm15`. If `enter` forgets one, the error only shows later, in C++ code. |
| Alignment | `rsp` must be a multiple of 16 before each call. Otherwise a C function can stop the program. |
| Stack | 1 MiB by default, and given page by page, see [Stack](../docs/compiler/code-generation/backend.md#stack) |
| Division | `idiv` stops the program for a division by 0, and for the smallest number divided by -1 |
| Shifts | the number of positions is in `cl`, and uses 5 or 6 bits |
| Small integers | An operation on 32 bits clears the upper half of a register. One on 8 or 16 bits leaves the rest as it was. |
| NaN | `ucomisd` reports it through the parity flag |
| Conversion to an integer | gives the smallest number for everything outside the range |
| `long` | 32 bits, and 64 on macOS. Always use `int64_t` and similar types. |

### What to check first in the code for x64

- `runtime/platform/windows/thread_stack.cpp` has never been compiled, not even on the Mac. The tests `thread_stack.*` and `runtime.calls_that_are_too_deep_in_another_thread` check it.
- `runtime.largest_function` shows whether the largest function also works on x64.

These parts are only checked by reading, and are the least certain:

- `cdq` and `cqo` with virtual registers in `x64/signed_division.cpp`: `asmjit` has no example of this. If it fails, use `mov` and `sar` for the upper half.
- Two results of a function, in `x64/processor_registers.cpp`.
- `xorps` and `andpd` when `asmjit` has moved a number to the stack.
- MSVC has never compiled the tests. Some lambdas use a `constexpr` variable without capturing it, which it can reject.
- `shared/runtime/platform/windows/executable_path.cpp` has never been compiled. The tests `executable_path.*`, `command_folder.*` and `command.lib_folder_is_next_to_the_command` check it.
- Some tests of `source_loader` make symbolic links. Windows only allows that for an administrator or in developer mode, so turn that on first.
- `runtime/platform/windows/shared_library.cpp` has never been compiled. The tests `library_finder.*` and `c_function_programs.*` check it.
- `call_c` in `x64/c_call_operations.cpp`, mostly the variable arguments: Windows needs a floating-point one in both kinds of registers. The tests `c_call_operations.*` check it. The address of the function is in a stack slot there, because `asmjit` writes to integer registers just before the call.
- Structs for C, in `x64/c_struct_passing.cpp` and `x64/c_call_operations.cpp`. The tests `c_struct_calls.*` compare them with the C compiler. A struct that is passed by its address is copied to a multiple of 16 bytes: no test notices if that is wrong, so check it in the debugger. `external_call_lowering.c_function_with_a_very_large_struct*` check structs of 4 GiB and a few bytes more.
- `runtime/platform/windows/type_name.cpp` has never been compiled. The tests `host_types.*` use it.
- `tests/c_library` must also be built by MSVC. It uses only a macro for its many structs, and nothing of Clang.
- Shared stack slots for calls, in `compiler/backend/targets/native/machine/x64/c_call_operations.cpp`. The tests `tests/backend/machine/shared_slots_tests.cpp` check that the copies of several structs in one call do not overlap. Run these before `c_struct_calls.*`.
- The adapters for host and runtime functions, `host_call_adapter` and `runtime_call_adapter`. Nearly every program of part 4 uses the second one, so run `tests/backend` before `tests/programs`.
- The order in which a host function releases its own owned parameters. The C++ compiler decides that, and MSVC can do it in another order than Clang. That is not a mistake in Shade.
- The types for the host, such as `shade::value` with its `union`, and the constraints of `create_array`: MSVC has never compiled them.
- `/utf-8` in `CMakeLists.txt`, for texts with other characters than ASCII in the sources. Run `unicode.*` and `text_*` in `tests/shared` and `tests/runtime/text` before the programs with strings.
- `runtime/platform/windows/standard_output.cpp` has never been compiled. The command uses it to write bytes as they are, also to the error output, so that `\n` does not become `\r\n`. No unit test checks this: run a program with `std::console::print_line("a\nb"); std::console::print_line(1); std::console::print_line('é');` through `shade.exe`, send its output to a file with `>` in `cmd` (the older PowerShell changes the bytes itself), and check with `Format-Hex` that the file has no byte `0D` and that `é` is `C3 A9`. The mode only holds for the C library that `shade.exe` itself uses: `printf` from `msvcrt` has its own, and can still write `\r\n`.
- `lib/std/native/platform/windows/console_reader.cpp` has never been compiled. It reads from the console with `ReadConsoleW`, and no unit test does that. Run a program that reads lines with `std::console::read_line`, and type `é`, an emoji, an empty line, a line of more than 1024 characters, and Ctrl+Z at the start of a line. The tests `standard_console.*` replace the buffer of `std::cin`, which is not used if the input is a console. Run them with an input that is not a console, such as `tests.exe --gtest_filter=standard_* < NUL`.
- `lib/std/native/platform/windows/local_time.cpp` has never been compiled. The test `standard_time.zones_of_windows` uses the zone of Amsterdam and of New York, and only exists on Windows. `standard_time.local_time_of_all_moments` also asks for the years 1 and 9999, which Windows does not have or might refuse.
- `std::files` has no code for Windows only, but has never been tried there. `open_file` depends on what the C++ library leaves in `errno` after a failure. `standard_files.errors` checks the reasons. The tests for a disk that refuses to write only exist on macOS. A name that Windows does not allow, such as `a?b`, probably gives `other` instead of `invalid_path`.
- `std::filesystem`: `lib/std/native/platform/windows/file_time.cpp` has never been compiled, and nothing has been tried there. The tests for links only run in the developer mode of Windows, otherwise they are skipped. Check paths with `\`, such as `C:\a\b`, `C:\` and `\\server\share`, with `parent`, `file_name` and `list`.
- `runtime.largest_function` and `largest_function_tests`: the size of the machine code was only measured on ARM64.
- `return_address` in `x64/function_operations.cpp`: it reads the 8 bytes behind the stored `rbp`. Run `function_operations.return_address` first, and then `failure_exits.*`. If only the cases with 30 or more parameters of the type `i64` fail, `asmjit` reads a parameter that stays on the stack at a wrong distance from `rbp`. It did that on ARM64, where `stack_parameter_pass` corrects it. For x64, the distance in `FuncFrame::finalize` is right according to the source: 16 bytes, for the old `rbp` and the return address.
- A function without an object parameter that is called with one: `function_operations.function_ignores_an_object` and `parameter_passing.*`. With 4 or more parameters, the object is on the stack on Windows, above the 32 bytes that the caller keeps free. With exactly 31 parameters and an object, a call uses all 32 places of `asmjit`.
- For part 2: whether `ucrtbase.dll` and `msvcrt.dll` have the functions in the examples of the [specification](../docs/language/functions.md#libraries-for-each-platform). This was written from memory. Also whether the output of `printf` and `print` stays in order, because `msvcrt` has its own buffer.

### What to check for standalone programs

The code for Windows of the [standalone executable](../docs/runtime/standalone-programs.md#on-windows) has never been tried. `shared/runtime/platform/windows/embedded_program.cpp` has never been compiled, not even on the Mac. Run `embedded_program.*` and `embedded_program_windows.*` first, and then the tests that start a process.

| Subject | What to check |
|---|---|
| A file without a signature | `ImageEnumerateCertificates` can fail or give 0. Both must mean that there is nothing to remove. |
| A file that is not an executable | `find` must give "no bytecode", and not an error. It only knows `ERROR_BAD_EXE_FORMAT` and `ERROR_FILE_INVALID` from `LoadLibraryExW`, but there can be others. `add` must give an error. |
| An executable without the resource | `FindResourceExW` must give one of the four errors in `read_bytecode`. |
| Removing a real signature | No test does this, because `shade-run.exe` has no signature. Sign a copy with `signtool` and a test certificate, use it as `shade-run.exe` for `--compile`, and run the result. |
| Signing afterwards | Sign a standalone executable with `signtool`. `signtool verify /pa` must accept it if the certificate is trusted, and it must still run its own bytecode. |
| `executable_path` | a path with other characters than ASCII, one longer than 260 characters, and a start through a symbolic link |
| Starting processes in tests | the output, the exit code, arguments with spaces, and a path without `.exe` |
| Replacing a file | `--compile` to an executable that is running must give the error that the file cannot be written, and leave no temporary folder. |
| Arguments with other characters than ASCII | `shade` and `shade-run` read them as UTF-8, but `main` gets them in the code page of the computer. `shade-run spiël.sbc` probably does not find the file. `cli/main.cpp` had this before as well. |
| A truncated executable with bytecode | The resource can then point past the end of the file, and reading it could crash. `embedded_program.part_of_an_executable_with_bytecode` checks this. |
| A virus scanner | `EndUpdateResourceW` can fail now and then if a scanner has the new file open. It is not tried a second time. |

## Moving to the other machine

Before you stop on one machine:

1. Run the full suite there.
2. On macOS, also compile the code for x64.
3. Update the [table](#what-is-tested-on-windows), and [progress.md](progress.md).
4. Tell the user which changes must be committed and pushed.

If a test fails on Windows, write in the table: its name, the expected and the actual result, and what has been ruled out. The other machine cannot reproduce it.
