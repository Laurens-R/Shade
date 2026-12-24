//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "run_source.hpp"

TEST(algorithm_programs, number_of_primes) {
    expect_exit_code(R"(
func is_prime(i32 n) -> bool {
    if (n < 2) { return false; }

    for (i32 divisor = 2; divisor * divisor <= n; ++divisor) {
        if (n % divisor == 0) { return false; }
    }

    return true;
}

func main() {
    i32 count = 0;

    for (i32 n = 0; n < 1000; ++n) {
        if (is_prime(n)) { count++; }
    }

    exit count;
})", 168);
}

TEST(algorithm_programs, greatest_common_divisor) {
    expect_exit_code(R"(
func gcd(u64 a, u64 b) -> u64 {
    while (b != 0) {
        u64 rest = a % b;
        a = b;
        b = rest;
    }

    return a;
}

exit gcd(1071, 462) == 21 && gcd(18446744073709551615, 4294967295) == 4294967295;)", 1);
}

TEST(algorithm_programs, fibonacci) {
    expect_exit_code_of_statements(R"(
i64 a = 0;
i64 b = 1;

for (i32 i = 0; i < 90; ++i) {
    i64 next = a + b;
    a = b;
    b = next;
}

exit a == 2880067194370816120;)", 1);
}

TEST(algorithm_programs, collatz) {
    expect_exit_code(R"(
func count_steps(i64 n) -> i32 {
    i32 steps = 0;

    while (n != 1) {
        n = n % 2 == 0 ? n / 2 : n * 3 + 1;
        steps++;
    }

    return steps;
}

i32 best = 0;
i32 most_steps = 0;

for (i32 n = 1; n < 1000; ++n) {
    i32 steps = count_steps(n);
    if (steps > most_steps) { most_steps = steps; best = n; }
}

exit best * 1000 + most_steps;)", 871178);
}

TEST(algorithm_programs, integer_square_root) {
    expect_exit_code(R"(
func square_root(u64 n) -> u64 {
    u64 low = 0;
    u64 high = 4294967296;

    while (high - low > 1) {
        u64 middle = (low + high) / 2;
        if (middle * middle <= n) { low = middle; } else { high = middle; }
    }

    return low;
}

exit square_root(1000000) == 1000 && square_root(999999) == 999 && square_root(0) == 0 && square_root(18446744073709551615) == 4294967295;)", 1);
}

TEST(algorithm_programs, square_root_of_a_floating_point_number) {
    expect_exit_code(R"(
func square_root(f64 x) -> f64 {
    f64 guess = x;
    for (i32 i = 0; i < 50; ++i) { guess = (guess + x / guess) / 2; }
    return guess;
}

exit square_root(2.0) * 1000000;)", 1414214);
}

TEST(algorithm_programs, euler_number) {
    expect_exit_code_of_statements(R"(
f64 sum = 1.0;
f64 term = 1.0;

for (i32 i = 1; i < 20; ++i) {
    term /= i;
    sum += term;
}

exit sum * 1000000;)", 2718282);
}

TEST(algorithm_programs, power_with_a_modulus) {
    //for a prime p, a to the power p - 1 is 1 modulo p
    expect_exit_code(R"(
func power(u64 base, u64 exponent, u64 modulus) -> u64 {
    u64 result = 1;

    while (exponent > 0) {
        if (exponent & 1) { result = result * base % modulus; }
        base = base * base % modulus;
        exponent >>= 1;
    }

    return result;
}

exit power(2, 10, 1000) == 24 && power(3, 1000000006, 1000000007) == 1;)", 1);
}

TEST(algorithm_programs, hash_of_bytes) {
    //the values that the authors of FNV-1a give for the text "a"
    expect_exit_code("func add(u32 hash, u8 byte) -> u32 { return (hash ^ byte) * 16777619; }\nexit add(2166136261, 'a') == 0xE40C292C;", 1);
    expect_exit_code("func add(u64 hash, u8 byte) -> u64 { return (hash ^ byte) * 1099511628211; }\nexit add(14695981039346656037, 'a') == 0xAF63DC4C8601EC8C;", 1);
}

TEST(algorithm_programs, checksum_of_bytes) {
    //the check value of CRC-32 for the text "123456789"
    expect_exit_code(R"(
func add(u32 checksum, u8 byte) -> u32 {
    checksum ^= byte;

    for (i32 bit = 0; bit < 8; ++bit) {
        checksum = checksum & 1 ? checksum >> 1 ^ 0xEDB88320 : checksum >> 1;
    }

    return checksum;
}

u32 checksum = 0xFFFFFFFF;
for (u8 byte = '1'; byte <= '9'; ++byte) { checksum = add(checksum, byte); }
exit ~checksum == 0xCBF43926;)", 1);
}

TEST(algorithm_programs, number_of_bits) {
    expect_exit_code(R"(
func count_bits<T>(T x) -> i32 {
    i32 count = 0;
    while (x != 0) { x &= x - 1; count++; }
    return count;
}

u64 a = 0xFFFFFFFFFFFFFFFF;
u8 b = 0b1011;
i32 c = -2147483648;
exit count_bits(a) * 100 + count_bits(b) * 10 + count_bits(c);)", 6431);
}

TEST(algorithm_programs, perfect_numbers) {
    //6, 28, 496 and 8128
    expect_exit_code_of_statements(R"(
i32 total = 0;

for (i32 n = 2; n < 10000; ++n) {
    i32 sum = 1;

    for (i32 divisor = 2; divisor * divisor <= n; ++divisor) {
        if (n % divisor != 0) { continue; }
        sum += divisor;
        if (divisor != n / divisor) { sum += n / divisor; }
    }

    if (sum == n) { total += n; }
}

exit total;)", 8658);
}

TEST(algorithm_programs, digits_in_reverse) {
    expect_exit_code_of_statements("i32 n = 12345; i32 result = 0; while (n > 0) { result = result * 10 + n % 10; n /= 10; } exit result;", 54321);
}

TEST(algorithm_programs, hanoi) {
    expect_exit_code(R"(
i32 moves = 0;

func move(i32 count, i32 from, i32 to, i32 other) {
    if (count == 0) { return; }
    move(count - 1, from, other, to);
    moves++;
    move(count - 1, other, to, from);
}

func main() {
    move(10, 1, 3, 2);
    exit moves;
})", 1023);
}

TEST(algorithm_programs, ackermann) {
    expect_exit_code(R"(
func ackermann(u32 m, u32 n) -> u32 {
    if (m == 0) { return n + 1; }
    if (n == 0) { return ackermann(m - 1, 1); }
    return ackermann(m - 1, ackermann(m, n - 1));
}

exit i32(ackermann(2, 3)) * 100 + i32(ackermann(3, 3));)", 961);
}

TEST(algorithm_programs, eight_queens) {
    //each bit is a column that is attacked, directly or along one of the diagonals
    expect_exit_code(R"(
func count_solutions(i32 row, i32 columns, i32 left, i32 right) -> i32 {
    if (row == 8) { return 1; }

    i32 count = 0;

    for (i32 column = 0; column < 8; ++column) {
        i32 bit = 1 << column;
        if ((columns | left | right) & bit) { continue; }
        count += count_solutions(row + 1, columns | bit, (left | bit) << 1, (right | bit) >> 1);
    }

    return count;
}

exit count_solutions(0, 0, 0, 0);)", 92);
}
