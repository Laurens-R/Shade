//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_TEST_LIBRARY_H
#define SHADE_TEST_LIBRARY_H

/*
 * C functions for the tests, built by the C compiler of the platform. See /docs/compiler/code-generation/external-functions.md#tests.
 * Most of them store what they received, so that a value in the wrong place is noticed.
 */

#include <stdbool.h>
#include <stdint.h>

#if defined(_WIN32)
#if defined(SHADE_BUILD_TEST_LIBRARY)
#define SHADE_TEST_FUNCTION __declspec(dllexport)
#else
#define SHADE_TEST_FUNCTION __declspec(dllimport)
#endif
#else
#define SHADE_TEST_FUNCTION __attribute__((visibility("default")))
#endif

#if defined(__cplusplus)
extern "C" {
#endif

/* The integers after the first 8 parameters are next to each other on the stack. */
SHADE_TEST_FUNCTION void store_integers(int64_t *output, int8_t a, uint8_t b, int16_t c, uint16_t d, int32_t e, uint32_t f, int64_t g, int8_t h, uint8_t i, int16_t j, int8_t k, int32_t l, uint8_t m, int64_t n, uint16_t o, int8_t p);
SHADE_TEST_FUNCTION void store_mixed(double *output, int32_t a, float b, int64_t c, double d, int8_t e, float f, float g, double h, uint8_t i, double j, float k, double l, float m, double n, float o, int16_t p, int8_t q, int8_t r);
SHADE_TEST_FUNCTION void store_31_values(double *output, int8_t a1, float a2, int64_t a3, double a4, int16_t a5, int32_t a6, int8_t b1, float b2, int64_t b3, double b4, int16_t b5, int32_t b6, int8_t c1, float c2, int64_t c3, double c4, int16_t c5, int32_t c6, int8_t d1, float d2, int64_t d3, double d4, int16_t d5, int32_t d6, int8_t e1, float e2, int64_t e3, double e4, int16_t e5, int32_t e6);
SHADE_TEST_FUNCTION void store_32_values(double *output, int8_t a1, float a2, int64_t a3, double a4, int16_t a5, int32_t a6, int8_t b1, float b2, int64_t b3, double b4, int16_t b5, int32_t b6, int8_t c1, float c2, int64_t c3, double c4, int16_t c5, int32_t c6, int8_t d1, float d2, int64_t d3, double d4, int16_t d5, int32_t d6, int8_t e1, float e2, int64_t e3, double e4, int16_t e5, int32_t e6, int8_t f1);

/* The text has one character for each variable argument: `i` for an int32_t, `l` for an int64_t and `d` for a double. */
SHADE_TEST_FUNCTION void store_variable(double *output, const char *types, ...);

SHADE_TEST_FUNCTION int8_t return_i8(int8_t value);
SHADE_TEST_FUNCTION uint16_t return_u16(uint16_t value);
SHADE_TEST_FUNCTION int64_t return_i64(int64_t value);
SHADE_TEST_FUNCTION float return_f32(float value);
SHADE_TEST_FUNCTION double return_f64(double value);
SHADE_TEST_FUNCTION bool return_bool(bool value);

/*
 * A struct of every size and kind that is passed in its own way, with these functions:
 * - store: the struct is in the first registers, with a value after it.
 * - return: the struct is the result.
 * - store_after_registers: few registers are left, and later none, with small values between the structs.
 * - store_variable: the structs are variable arguments, each with an int32_t after it.
 * The numbers come after the structs in the output, so that a value in the wrong place is noticed.
 */
#define SHADE_TEST_STRUCT(name, fields) \
    typedef struct { \
        fields \
    } name; \
    SHADE_TEST_FUNCTION void store_##name(name *structs, double *numbers, name value, int8_t number); \
    SHADE_TEST_FUNCTION name return_##name(name value, int32_t number); \
    SHADE_TEST_FUNCTION void store_after_registers_##name(name *structs, double *numbers, int64_t a, int32_t b, int8_t c, int64_t d, int64_t e, float f, double g, float h, float i, float j, float k, name first, int8_t l, float m, name second, int16_t n); \
    SHADE_TEST_FUNCTION void store_variable_##name(name *structs, double *numbers, int32_t count, ...);

#define SHADE_TEST_STRUCTS(define) \
    define(bytes_1, uint8_t v[1];) \
    define(bytes_2, int8_t a; uint8_t b;) \
    define(bytes_3, uint8_t v[3];) \
    define(bytes_4, int16_t a; int8_t b;) \
    define(bytes_5, uint8_t v[5];) \
    define(bytes_6, int16_t v[3];) \
    define(bytes_7, uint8_t v[7];) \
    define(bytes_8, int32_t a; int8_t b;) \
    define(bytes_12, int32_t v[3];) \
    define(bytes_16, int64_t a; int32_t b;) \
    define(bytes_17, uint8_t v[17];) \
    define(bytes_24, int64_t v[3];) \
    define(f32_1, float v[1];) \
    define(f32_2, float a; float b;) \
    define(f32_3, float v[3];) \
    define(f32_4, float v[4];) \
    define(f32_5, float v[5];) \
    define(f64_1, double v[1];) \
    define(f64_2, double v[2];) \
    define(f64_3, double a; double b[2];) \
    define(f64_4, double v[4];) \
    define(f64_5, double v[5];) \
    define(mixed_8, int32_t a; float b;) \
    define(mixed_12, float a; int32_t b; float c;) \
    define(mixed_16, double a; int64_t b;) \
    define(mixed_floats, float a; double b;)

SHADE_TEST_STRUCTS(SHADE_TEST_STRUCT)

/* The address is changed to that of the second value. */
SHADE_TEST_FUNCTION void change_address(int32_t **address, int32_t *second);
SHADE_TEST_FUNCTION int32_t *return_address(int32_t *address);

/* The number of variable arguments comes first. */
SHADE_TEST_FUNCTION int64_t add_integers(int32_t count, ...);
SHADE_TEST_FUNCTION double add_numbers(int32_t count, ...);

/* A struct with a `string` of Shade, and one with only that. */
typedef struct {
    const char *text;
    int64_t length;
    int32_t id;
} text_and_id;

typedef struct {
    const char *text;
    int64_t length;
} only_text;

/* Returns the number of bytes in front of the first null character, and then removes the text from its own copy of the struct. */
SHADE_TEST_FUNCTION int64_t use_text_and_id(text_and_id value);
SHADE_TEST_FUNCTION text_and_id return_text_and_id(text_and_id value);
SHADE_TEST_FUNCTION only_text return_only_text(only_text value);
SHADE_TEST_FUNCTION bool have_equal_texts(only_text first, only_text second);
/* The number of structs comes first. Returns the number of bytes of all texts. */
SHADE_TEST_FUNCTION int64_t add_text_lengths(int32_t count, ...);

#if defined(__cplusplus)
}
#endif

#endif
