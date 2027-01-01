# The large program

`../large_program.shade` is one program that combines all parts of the language. `../large_program_tests.cpp` compiles and runs it, and the [runtime benchmark](../../../docs/compiler/benchmarks.md#the-large-program) measures how long it runs. Do not change the file itself: it is put together by `generator/generate.py`, which needs Python 3.9 or later and nothing else.

```bash
python3 tests/programs/large_program/generator/generate.py
```

The same seed always gives the same file, so the difference in git only shows what a change to the generator does. A new family changes the choices after it, and therefore most of the generated part.

## Files

| File | Contains |
|---|---|
| `written` | The parts that are written by hand. They are for what occurs once, or only in a special situation. |
| `generator/generate.py` | Puts everything together, and chooses what is in each module |
| `generator/families` | Pieces of a program that belong together, such as a search tree, each in many variants. `__init__.py` contains the list. |
| `generator/modules.py` | Enums, structs and functions with random content, and `Test` |
| `generator/statements.py`, `generator/expressions.py` | Random statements and expressions, in Shade and in Python |
| `generator/arithmetic.py` | How the numbers and texts of Shade behave, for the expected values |

## Expected values

The generator writes most code twice: in Shade, and in Python. It runs the Python to know the result, and writes that into the program. A check that fails is therefore a mistake in the compiler, in the runtime or in the generator. Look at the [specification](../../../docs/language) first.

## Adding a part of the language

1. Add it to a file in `written`, with a few checks: `report::same(actual, expected, #);`. The generator replaces the `#` with the number of the check. A check in a loop, or in a function that is called more than once, runs more often than it is in the text: add the extra times to `REPEATED_CHECKS` in `generate.py`.
2. Add a family if it can be combined with other parts in many ways. A new operator or statement belongs in `expressions.py` or `statements.py`, so that it occurs everywhere.
3. Try it first. `--only` puts nothing but one family in the modules, and another seed gives another program:

    ```bash
    python3 tests/programs/large_program/generator/generate.py --only halves --modules 12 --seed 3
    ```

    ```bash
    cmake-build-debug/tests --gtest_filter='*large_program*'
    ```

    The program needs the `print` functions of that test, so `shade` cannot run it.

4. Write `large_program.shade` again, and run the tests with `large_program` in their name.

If the program says `8260 checks passed, and 0 failed`, the number of repeated checks is wrong.

### A family

This is a complete one, in `generator/families/halves.py`:

```python
"""A function that divides by two until nothing is left."""

from literals import pick, rng
from modules import Test, family


@family
def halves(module):
    name = module.names.new(pick('count_halves', 'steps_to_zero'))
    start = rng.randint(1, 100_000)

    module.add(
        '',
        'func %s(i32 value) -> i32 {' % name,
        '    i32 steps = 0;',
        '    while (value > 0) { value /= 2; steps++; }',
        '    return steps;',
        '}'
    )

    test = Test(module, 'of_' + name)
    test.known('%s(%d)' % (name, start), start.bit_length(), 'i32')
    test.done()
    return True
```

Import it in `families/__init__.py`, add it to `WITHOUT_DATA`, and give it a comment in `COMMENTS`. A family in `WITH_DATA` also gets a struct with rows of data, see `families/data.py`.

- Take every name from `module.names.new`, because a family occurs in many modules.
- `test.known(shade, value, type)` checks a value that is already known. `test.check(shade, python, type)` calculates it from Python code first.
- Use `rng`, `pick` and `chance` for every choice. Another source of random numbers would give another file each time.
- Return `False`, or raise `Rejected`, if the chosen values cannot be used. The family is then tried again with others.
