# Checks for tests

The module `test` checks values in a [test](../testing.md). It is in `testing.shade`, and is the only module of the standard library that is not in `std`, so that a check is short to write.

```shade
import "$lib/std/testing.shade";

@test
func names_are_joined() {
    string name = join("Ada", "Lovelace");

    if (!test::expect(name != null)) {
        return;
    }

    test::expect_equal(name, "Ada Lovelace");
}
```

## Functions

| Function | Fails if |
|---|---|
| `expect(condition, text) -> bool` | the condition is false. The `text` can be left out. |
| `expect_equal(value, expected) -> bool` | `value == expected` is false |
| `expect_not_equal(value, other) -> bool` | `value == other` is true |
| `expect_near(value, expected, tolerance) -> bool` | the difference is more than the tolerance, or one of them is not a number. All three are an `f64`. |
| `add_failure(text)` | always |

- A failure has the [line of the check itself](../testing.md#position-of-a-check).
- After a failed check, the test continues, so that one run shows every mistake.
- Each check returns whether it succeeded. If the rest of a test makes no sense after a failure, the test uses that to `return`, as in the example. Otherwise, the result can be ignored.
- There are no checks that stop the test themselves. That needs a runtime error, which would also stop [the other tests of the file](../testing.md#running-the-tests-of-a-file). After a `return`, destructors run as usual.
- `expect_equal` and `expect_not_equal` are generic functions, as in `expect_equal<T>(T value, T expected)`. They can be used for every type of which two values can be [compared](../../language/expressions.md#comparison-operators): numbers, `bool`, `char`, `string` and enums. Anything else, such as a struct or an array, is a compile error at the place of the check.
- The expected value can be a literal. Two different types are [converted](../../language/generics/calls.md#calling-a-generic-function) as usual, so an `i32` and a `u32` need an explicit conversion.
- A `string` can be compared with null. `expect(name != null)` is the check that something is not null.
- All of them can also be used in ordinary functions that a test calls. The failure has the line of the check in that function, and belongs to the test that runs.
- In a program that is not a [test build](../testing.md#a-test-build), a check that fails gives the runtime error `This can only be used in a test.`

## Texts

| Check | Text |
|---|---|
| `expect(condition)` | `The condition is false.` |
| `expect(condition, text)`, `add_failure(text)` | the text |
| `expect_equal` | `The value is 7, and 12 was expected.` |
| `expect_not_equal` | `The value is 7, and another one was expected.` |
| `expect_near` | `The value is 0.5, and 0.3 was expected, with a tolerance of 0.1.` |

- A text that is null is shown as `null`.
- A `string` is shown between quotes, as in `The value is "a", and "b" was expected.`, and null as `null`. Every other value is shown as in a [conversion to text](../../language/types/primitive-types.md#strings).
- An enum has no conversion to text. The texts are then `The value is not the expected one.` and `The value is the one that was not expected.`

## In Shade

The checks are written in Shade. Every type with a text has its own `describe`, and every other type uses the generic one, because an ordinary function is [chosen first](../../language/generics/calls.md#overloading) if both fit equally well:

```shade
module test {
    private func describe(i32 value) -> string { return "" + value; }
    private func describe(string value) -> string { return value == null ? "null" : "\"" + value + "\""; }
    // and so on, for every number type, bool and char
    private func describe<T>(T value) -> string { return null; }

    @external_host
    private func add_difference(string value, string expected);     // adds a failure to the test

    func expect_equal<T>(T value, T expected) -> bool {
        if (value == expected) {
            return true;
        }

        add_difference(describe(value), describe(expected));

        return false;
    }
}
```

Every public function is written in Shade, also `add_failure`, because a failure gets the line where such a function is called. The host functions are `private`.

## In C++

| Class in `lib/std/native` | Responsibility |
|---|---|
| `test_functions` | The host functions behind the checks. They make the text, ask the runtime for the [position](../testing.md#position-of-a-check), and give the runtime error if no tests run. |
| `test_failures` | The failures since the last time that the command asked for them: a list of a file, a line and a text. It is [data of the host](../host-interface.md#data-of-the-host), so each runtime has its own. The command takes them after the module-level statements, after each test and after the end, so it knows to which test each one belongs. The command also marks it before the module-level statements, which shows the host functions that tests run. |

## Tests

`tests/standard_library` tests each check with a value that passes and one that fails, with its result and the exact text and line. `expect_equal` is tested with every number type, `bool`, `char`, `string`, null and an enum, and with a literal as the expected value. Also: a struct and an array, which are compile errors at the check; not a number in `expect_near`; a check in an ordinary function, in another file, and through a function value; and a program that is not a test build.
