//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "test_library.h"

#include <stdarg.h>
#include <string.h>

void store_integers(int64_t *output, int8_t a, uint8_t b, int16_t c, uint16_t d, int32_t e, uint32_t f, int64_t g, int8_t h, uint8_t i, int16_t j, int8_t k, int32_t l, uint8_t m, int64_t n, uint16_t o, int8_t p) {
    const int64_t values[] = {a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p};

    for (int index = 0; index < 16; index++) {
        output[index] = values[index];
    }
}

void store_mixed(double *output, int32_t a, float b, int64_t c, double d, int8_t e, float f, float g, double h, uint8_t i, double j, float k, double l, float m, double n, float o, int16_t p, int8_t q, int8_t r) {
    const double values[] = {a, b, (double) c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r};

    for (int index = 0; index < 18; index++) {
        output[index] = values[index];
    }
}

void store_32_values(double *output, int8_t a1, float a2, int64_t a3, double a4, int16_t a5, int32_t a6, int8_t b1, float b2, int64_t b3, double b4, int16_t b5, int32_t b6, int8_t c1, float c2, int64_t c3, double c4, int16_t c5, int32_t c6, int8_t d1, float d2, int64_t d3, double d4, int16_t d5, int32_t d6, int8_t e1, float e2, int64_t e3, double e4, int16_t e5, int32_t e6, int8_t f1) {
    const double values[] = {a1, a2, (double) a3, a4, a5, a6, b1, b2, (double) b3, b4, b5, b6, c1, c2, (double) c3, c4, c5, c6, d1, d2, (double) d3, d4, d5, d6, e1, e2, (double) e3, e4, e5, e6, f1};

    for (int index = 0; index < 31; index++) {
        output[index] = values[index];
    }
}

void store_31_values(double *output, int8_t a1, float a2, int64_t a3, double a4, int16_t a5, int32_t a6, int8_t b1, float b2, int64_t b3, double b4, int16_t b5, int32_t b6, int8_t c1, float c2, int64_t c3, double c4, int16_t c5, int32_t c6, int8_t d1, float d2, int64_t d3, double d4, int16_t d5, int32_t d6, int8_t e1, float e2, int64_t e3, double e4, int16_t e5, int32_t e6) {
    store_32_values(output, a1, a2, a3, a4, a5, a6, b1, b2, b3, b4, b5, b6, c1, c2, c3, c4, c5, c6, d1, d2, d3, d4, d5, d6, e1, e2, e3, e4, e5, e6, -31);
}

void store_variable(double *output, const char *types, ...) {
    va_list values;
    va_start(values, types);

    for (int index = 0; types[index] != '\0'; index++) {
        if (types[index] == 'i') {
            output[index] = va_arg(values, int32_t);
        } else if (types[index] == 'l') {
            output[index] = (double) va_arg(values, int64_t);
        } else {
            output[index] = va_arg(values, double);
        }
    }

    va_end(values);
}

int8_t return_i8(int8_t value) {
    return value;
}

uint16_t return_u16(uint16_t value) {
    return value;
}

int64_t return_i64(int64_t value) {
    return value;
}

float return_f32(float value) {
    return value;
}

double return_f64(double value) {
    return value;
}

bool return_bool(bool value) {
    return value;
}

int64_t add_integers(int32_t count, ...) {
    int64_t sum = 0;
    va_list values;
    va_start(values, count);

    for (int32_t index = 0; index < count; index++) {
        sum += va_arg(values, int64_t);
    }

    va_end(values);

    return sum;
}

double add_numbers(int32_t count, ...) {
    double sum = 0;
    va_list values;
    va_start(values, count);

    for (int32_t index = 0; index < count; index++) {
        sum += va_arg(values, double);
    }

    va_end(values);

    return sum;
}

void change_address(int32_t **address, int32_t *second) {
    *address = second;
}

int32_t *return_address(int32_t *address) {
    return address;
}

int64_t use_text_and_id(text_and_id value) {
    const int64_t length = value.text == NULL ? -1 : (int64_t) strlen(value.text);
    /* without `volatile`, the compiler leaves this out */
    *(const char *volatile *) &value.text = NULL;

    return length;
}

text_and_id return_text_and_id(text_and_id value) {
    return value;
}

only_text return_only_text(only_text value) {
    return value;
}

bool have_equal_texts(only_text first, only_text second) {
    return strcmp(first.text, second.text) == 0;
}

int64_t add_text_lengths(int32_t count, ...) {
    int64_t sum = 0;
    va_list values;
    va_start(values, count);

    for (int32_t index = 0; index < count; index++) {
        sum += use_text_and_id(va_arg(values, text_and_id));
    }

    va_end(values);

    return sum;
}

#define SHADE_TEST_STRUCT_CODE(name, fields) \
    void store_##name(name *structs, double *numbers, name value, int8_t number) { \
        structs[0] = value; \
        numbers[0] = number; \
    } \
    \
    name return_##name(name value, int32_t number) { \
        name empty = {0}; \
        return number == 5 ? value : empty; \
    } \
    \
    void store_after_registers_##name(name *structs, double *numbers, int64_t a, int32_t b, int8_t c, int64_t d, int64_t e, float f, double g, float h, float i, float j, float k, name first, int8_t l, float m, name second, int16_t n) { \
        const double values[] = {(double) a, b, c, (double) d, (double) e, f, g, h, i, j, k, l, m, n}; \
        structs[0] = first; \
        structs[1] = second; \
        for (int index = 0; index < 14; index++) { \
            numbers[index] = values[index]; \
        } \
    } \
    \
    void store_variable_##name(name *structs, double *numbers, int32_t count, ...) { \
        va_list values; \
        va_start(values, count); \
        for (int32_t index = 0; index < count; index++) { \
            structs[index] = va_arg(values, name); \
            numbers[index] = va_arg(values, int32_t); \
        } \
        va_end(values); \
    }

SHADE_TEST_STRUCTS(SHADE_TEST_STRUCT_CODE)
