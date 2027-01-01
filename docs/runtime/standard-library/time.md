# Time

The module `std::time` measures time, and works with dates. It is in `time.shade`.

| Struct | Fields | For |
|---|---|---|
| `duration` | `i64 nanoseconds` | the time between two moments. It can be negative. |
| `instant` | `i64 nanoseconds` | measuring. It has no relation to a date, never goes back, and only has a meaning while the computer runs. |
| `timestamp` | `i64 nanoseconds` | a moment in the world: the time since 1 January 1970 in UTC. From the year 1677 to 2262. |
| `date_time` | see [Dates](#dates) | a moment as a person reads it |

They are different types, so that an `instant` cannot be used as a date by mistake.

## Measuring

```shade
import "$lib/std/console.shade";
import "$lib/std/time.shade";

std::time::instant start = std::time::get_instant();
work();
std::console::print_line(std::time::elapsed(start).in_milliseconds());
```

| Function | |
|---|---|
| `get_instant() -> instant` | `std::chrono::steady_clock`. It counts in nanoseconds, but the clock of the computer can have larger steps, such as 42 ns or 100 ns. |
| `elapsed(instant start) -> duration` | the time from `start` until now |
| `get_timestamp() -> timestamp` | `std::chrono::system_clock`. Can go back if the clock of the computer is changed. |

## Calculating

- `nanoseconds(i64)`, `microseconds(i64)`, `milliseconds(i64)`, `seconds(i64)`, `minutes(i64)` and `hours(i64)` make a `duration`.
- The methods `in_microseconds()`, `in_milliseconds()`, `in_seconds()`, `in_minutes()` and `in_hours()` of `duration` give an `f64`. For whole nanoseconds, use the field.
- Structs have no operators, so calculating and comparing are functions:

| Function | Result |
|---|---|
| `add(duration, duration)`, `subtract(duration, duration)` | `duration` |
| `add(timestamp, duration)`, `subtract(timestamp, duration)` | `timestamp` |
| `subtract(timestamp, timestamp)`, `subtract(instant, instant)` | `duration` |
| `compare(a, b)`, for two values of `duration`, `instant` or `timestamp` | an `i32`: negative if `a` is smaller or earlier, 0 if they are equal, and otherwise positive |

A result that does not fit is handled as in every other calculation with an `i64`. These functions are written in Shade, as [macros](../../language/attributes.md#macros).

There is no `duration` of a month or year, because these do not have a fixed length. A day is left out for the same reason: it has 23 or 25 hours when the clock changes.

## Dates

```shade
struct date_time {
    i32 year;
    i32 month;              // 1 to 12
    i32 day;                // 1 to 31
    i32 hour = 0;
    i32 minute = 0;
    i32 second = 0;
    i32 nanosecond = 0;
    i32 offset = 0;         // seconds that the clock is ahead of UTC
}
```

The offset makes a `date_time` one exact moment, also in the hour that occurs twice when the clock goes back.

| Function | |
|---|---|
| `to_utc(timestamp) -> date_time` | with offset 0 |
| `to_local(timestamp) -> date_time` | with the offset that the computer had, or will have, at that moment |
| `to_timestamp(date_time) -> result<timestamp>` | `invalid_date`, or `out_of_range` if it does not fit |
| `with_local_offset(date_time) -> result<date_time>` | The same date and time, with the offset of the computer at that moment. For a time that a user has typed. `invalid_date` if it does not exist, and `skipped_time` if the clock skips it. If it occurs twice, the first one is used. |
| `get_weekday(date_time) -> weekday` | an enum from `monday` to `sunday` |
| `to_text(date_time) -> string` | in the form of ISO 8601 |
| `parse(string) -> result<date_time>` | the other way around |

- The year of a `date_time` is from 1 to 9999. Seconds are from 0 to 59, because computers do not count leap seconds. An offset is less than 24 hours, ahead or behind.
- `get_weekday` and `to_text` give a runtime error for a date that does not exist. A date from a user should go through `to_timestamp` first.
- `to_text` gives `2027-01-01T09:30:00+01:00`, or a `Z` instead of `+00:00`. A fraction of a second has 3, 6 or 9 digits, and is left out if it is 0. An offset that is not a whole number of minutes is rounded down in the text.
- `parse` needs the date, the time and the offset. It also accepts a space instead of the `T`, and a fraction of 1 to 9 digits. Anything else is `invalid_text`, and a date in the correct form that does not exist is `invalid_date`.

Not in the first version: other time zones than that of the computer, and other forms of text. Apple's C++ library [has no database of time zones](#in-c).

## Errors

The constants in `std::time::errors`:

| Code | Name | Meaning |
|---|---|---|
| 4000 | `invalid_date` | The date or time does not exist, such as 30 February. |
| 4001 | `invalid_text` | The text does not have the form that `parse` accepts. |
| 4002 | `out_of_range` | The date is before 1677 or after 2262, so it does not fit in a `timestamp`. |
| 4003 | `skipped_time` | The local clock goes forward and skips this time. |

## In C++

| Class in `lib/std/native` | Responsibility |
|---|---|
| `time_functions` | The host functions |
| `calendar` | Calculates with dates: whether one exists, its weekday, and the way to and from a `timestamp`. It gets the offset of the computer through a function, so that the tests can use any zone. |
| `date_time_text` | `to_text` and `parse` |
| `local_time` | The offset of the computer at a moment, with a `.cpp` file for each operating system in `lib/std/native/platform` |

- The dates use the calendar of `<chrono>`. Its time zones cannot be used: `_LIBCPP_HAS_TIME_ZONE_DATABASE` is 0 in the library of Apple.
- `local_time` uses `localtime_r` on macOS. On Windows, it uses `SystemTimeToTzSpecificLocalTimeEx`, because `localtime_s` does not work before 1970.
- `with_local_offset` asks for the offset one day before and one day after the given time. It keeps those that lead back to the same date and time, and uses the earliest moment.
- `date_time` and the other structs are registered with [`add_optional_struct`](../host-interface.md#optional-types).

## Tests

`tests/standard_library` tests the first and last moment, leap years, 29 February 1900 and 2000, moments before 1970, every form that `parse` accepts and rejects, and that `to_text` and `parse` give the same date. The tests for local time set the time zone of the process to one with a clock that changes, and test the skipped hour and the one that occurs twice. On Windows, a process cannot do that, so `local_time` can also be given a zone there.
