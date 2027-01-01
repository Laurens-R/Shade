"""Calculations with several numbers at a time, with single SIMD values and with arrays of these."""

import math

from arithmetic import F2I, F3, INTS, MOD, Rejected, SH, SR, W
from literals import chance, lit, pick, rand_value, rng
from modules import Test, family

COUNTS = {'u8': 16, 'i8': 16, 'u16': 8, 'i16': 8, 'u32': 4, 'i32': 4, 'f32': 4, 'u64': 2, 'i64': 2, 'f64': 2}
MULTIPLIED = ['i16', 'u16', 'i32', 'u32', 'f32', 'f64']
SHIFTED_RIGHT = ['i16', 'u16', 'i32', 'u32', 'u64']


class Lanes:
    """Writes expressions for one SIMD type. Each has its text, and a function that gives its elements for the values of the names."""

    def __init__(self, element, size):
        self.element = element
        self.size = size
        self.type = 'simd%d<%s>' % (size, element)
        self.count = COUNTS[element] * size // 128
        self.is_integer = element in INTS

    def fit(self, value):
        """The value as the elements have it."""
        if self.is_integer:
            return W(self.element, value)

        result = F3(value) if self.element == 'f32' else float(value)
        if not math.isfinite(result):
            raise Rejected()
        return result

    def number(self):
        """One number that is used for every element."""
        if chance(0.4):
            return 'x', lambda names: [names['x']] * self.count

        value = rng.randint(0 if self.element[0] == 'u' else -9, 20) if self.is_integer or chance(0.5) else rng.randint(-20, 20) / 4
        return str(value), lambda names: [self.fit(value)] * self.count

    def pair(self, depth):
        """Two operands, of which one can be a number."""
        one, other = self.value(depth - 1), self.number() if chance(0.35) else self.value(depth - 1)
        return (other, one) if chance(0.3) else (one, other)

    def each(self, text, calculate, *operands):
        return text, lambda names: [self.fit(calculate(*elements)) for elements in zip(*(operand[1](names) for operand in operands))]

    def mask(self, depth):
        one, other = self.pair(depth)
        symbol = pick('==', '!=') if self.element == 'u64' else pick('<', '>', '<=', '>=', '==', '!=')
        compare = {
            '<': lambda p, q: p < q, '>': lambda p, q: p > q, '<=': lambda p, q: p <= q,
            '>=': lambda p, q: p >= q, '==': lambda p, q: p == q, '!=': lambda p, q: p != q
        }[symbol]
        return '%s %s %s' % (one[0], symbol, other[0]), lambda names: [compare(p, q) for p, q in zip(one[1](names), other[1](names))]

    def select(self, depth):
        (text, mask), (one, other) = self.mask(depth), self.pair(depth)

        if chance(0.3):
            (second_text, second), symbol, first = self.mask(1), pick('&', '|'), mask
            text = '(%s) %s (%s)' % (text, symbol, second_text)

            def mask(names):
                return [p and q if symbol == '&' else p or q for p, q in zip(first(names), second(names))]

        return 'simd_select(%s, %s, %s)' % (text, one[0], other[0]), lambda names: [
            p if is_chosen else q for is_chosen, p, q in zip(mask(names), one[1](names), other[1](names))
        ]

    def shuffle(self, depth):
        one = self.value(depth - 1)

        if chance(0.5):
            positions = [rng.randrange(self.count) for _ in range(self.count)]
            return 'simd_shuffle(%s, { %s })' % (one[0], ', '.join(map(str, positions))), lambda names: [one[1](names)[i] for i in positions]

        other = self.value(depth - 1)
        positions = [rng.randrange(2 * self.count) for _ in range(self.count)]
        return 'simd_shuffle(%s, %s, { %s })' % (one[0], other[0], ', '.join(map(str, positions))), lambda names: [
            (one[1](names) + other[1](names))[i] for i in positions
        ]

    def converted(self, depth):
        """To another type and back."""
        one = self.value(depth - 1)

        if self.element == 'f32':
            return self.each('%s(simd%d<i32>(%s))' % (self.type, self.size, one[0]), lambda p: F2I('i32', p), one)

        if self.element == 'f64':
            #without the bit of the sign
            text = '%s(simd_cast<simd%d<u64>>(%s) & 0x7FFF_FFFF_FFFF_FFFF)' % ('simd_cast<%s>' % self.type, self.size, one[0])
            return self.each(text, abs, one)

        other = ('i' if self.element[0] == 'u' else 'u') + self.element[1:]
        other_type = 'simd%d<%s>' % (self.size, other)
        return self.each('simd_cast<%s>(simd_cast<%s>(%s) + 3)' % (self.type, other_type, one[0]), lambda p: W(other, p) + 3, one)

    def function(self, depth):
        """A function with one or two operands."""
        names = [] if self.element in ('i64', 'u64') else ['min', 'max']
        names += ['abs'] if self.element not in ('i64', 'u8', 'u16', 'u32', 'u64') else []
        names += [] if self.is_integer else ['sqrt', 'floor', 'ceil', 'trunc', 'round']

        if not names:
            return self.select(depth)

        name = rng.choice(names)

        if name in ('min', 'max'):
            one, other = self.pair(depth)
            choose = (lambda p, q: p if p < q else q) if name == 'min' else (lambda p, q: p if p > q else q)
            return self.each('simd_%s(%s, %s)' % (name, one[0], other[0]), choose, one, other)

        one = self.value(depth - 1)

        if name == 'sqrt':
            return self.each('simd_sqrt(simd_abs(%s))' % one[0], lambda p: math.sqrt(abs(p)), one)

        calculate = {'abs': abs, 'floor': math.floor, 'ceil': math.ceil, 'trunc': math.trunc, 'round': round}[name]
        return self.each('simd_%s(%s)' % (name, one[0]), calculate, one)

    def operator(self, depth):
        symbols = ['+', '-'] + (['*'] * 2 if self.element in MULTIPLIED else []) + (['&', '|', '^'] if self.is_integer else ['/'])
        symbol = rng.choice(symbols)
        one, other = self.pair(depth)

        def divide(p, q):
            if q == 0:
                raise Rejected()
            return p / q

        calculate = {
            '+': lambda p, q: p + q, '-': lambda p, q: p - q, '*': lambda p, q: p * q, '/': divide,
            '&': lambda p, q: p & q, '|': lambda p, q: p | q, '^': lambda p, q: p ^ q
        }[symbol]
        return self.each('(%s %s %s)' % (one[0], symbol, other[0]), calculate, one, other)

    def single(self, depth):
        """An operator with one value, or a shift."""
        one = self.value(depth - 1)
        kinds = (['-'] if self.element[0] != 'u' else []) + (['~'] if self.is_integer else [])
        kinds += ['<<'] if self.is_integer and self.element not in ('u8', 'i8') else []
        kinds += ['>>'] if self.element in SHIFTED_RIGHT else []
        kind = rng.choice(kinds)

        if kind in ('-', '~'):
            return self.each('(%s%s)' % (kind, one[0]), (lambda p: -p) if kind == '-' else (lambda p: ~p), one)

        positions, shift = rng.randint(0, INTS[self.element][1] + 3), SH if kind == '<<' else SR
        return self.each('(%s %s %d)' % (one[0], kind, positions), lambda p: shift(self.element, p, positions), one)

    def value(self, depth):
        if depth == 0 or chance(0.1):
            name = pick('a', 'b')
            return name, lambda names: names[name]

        way = rng.choice([self.operator] * 5 + [self.single, self.function, self.function, self.select, self.shuffle, self.converted])
        return way(depth)

    def sum(self, elements):
        """Neighbours first, as `simd_sum` does."""
        while len(elements) > 1:
            elements = [self.fit(p + q) for p, q in zip(elements[::2], elements[1::2])]
        return elements[0]


@family
def lanes(module):
    lanes = Lanes(rng.choice(['i32', 'i32', 'f32', 'f32', 'f64', 'i64', 'u8', 'i8', 'u16', 'i16', 'u32', 'u64']), pick(128, 256))
    element, simd_type = lanes.element, lanes.type
    text, calculate = lanes.value(rng.randint(2, 4))

    #one of the operands must be an array in the second function
    if 'a' not in text.replace('simd_', '').replace('(', ' ').replace(',', ' ').split() or len(text) > 240:
        raise Rejected()

    one = module.names.new(pick('mix_lanes', 'work_together', 'combine_lanes'))
    all_of_them = module.names.new(pick('mix_rows', 'work_on_all'))
    total = module.names.new(pick('add_up', 'total_by_groups'))
    compound = pick('+', '-', '^' if lanes.is_integer else '+')

    #a struct with names for the elements can be used wherever the type itself can
    alias = module.names.new(pick('named_lanes', 'row_of_numbers', 'group')) if chance(0.5) else None

    if alias:
        module.add(
            '',
            '@alias(%s)' % simd_type,
            'struct %s { %s }' % (alias, ' '.join('%s at_%d;' % (element, i) for i in range(lanes.count)))
        )

    def either():
        return alias if alias and chance(0.5) else simd_type

    module.add(
        '',
        'func %s(%s a, %s b, %s x) -> %s { return %s; }' % (one, either(), pick('const ', '') + either(), element, either(), text),
        '',
        '/// The same for a complete array.',
        'func %s(%s[] target, const %s[] a, %s b, %s x) {' % (all_of_them, either(), either(), either(), element),
        '    target = %s;' % text,
        '    target %s= a;' % compound,
        '}',
        '',
        'func %s(const %s[] numbers) -> %s {' % (total, element, element),
        '    %s sums;' % either(),
        '    i32 i = 0;',
        '    for (i = 0; i + %d <= i32(lengthof(numbers)); i += %d) { sums += simd_load<%s>(numbers, i); }' % (lanes.count, lanes.count, simd_type),
        '    %s result = simd_sum(sums);' % element,
        '    while (i < i32(lengthof(numbers))) { result += numbers[i++]; }',
        '    return result;',
        '}'
    )

    test = Test(module, 'of_' + one)
    rows = [[lanes.fit(rand_value(element)) for _ in range(lanes.count)] for _ in range(rng.randint(2, 4))]
    b, x = [lanes.fit(rand_value(element)) for _ in range(lanes.count)], lanes.fit(rand_value(element))
    results = [calculate({'a': row, 'b': b, 'x': x}) for row in rows]

    def written(elements):
        return '{ %s }' % ', '.join(lit(element, value) for value in elements)

    def known(text, value):
        #this integer cannot be written as a literal
        if lanes.is_integer and value == -(1 << 63):
            raise Rejected()
        test.known(text, value, element)

    test.add_shade('%s[%d] rows = {' % (either(), len(rows)))
    for i, row in enumerate(rows):
        test.add_shade('    %s%s' % (written(row), '' if i == len(rows) - 1 else ','))
    test.add_shade('};', 'const %s b = %s;' % (either(), written(b)))
    type_of_one = either()
    test.add_shade('const %s one = %s(rows[%d], b, %s);' % (type_of_one, one, len(rows) - 1, lit(element, x)))

    for i in rng.sample(range(lanes.count), 2):
        known('one.at_%d' % i if type_of_one == alias else 'one[%d]' % i, results[-1][i])
    known('simd_sum(one)', lanes.sum(results[-1]))

    add = {'+': lambda p, q: p + q, '-': lambda p, q: p - q, '^': lambda p, q: p ^ q}[compound]
    test.add_shade('%s[%d] results;' % (either(), len(rows)), '%s(results, rows, b, %s);' % (all_of_them, lit(element, x)))
    for i, row in enumerate(rows):
        changed = [lanes.fit(add(p, q)) for p, q in zip(results[i], row)]
        known('simd_sum(results[%d])' % i, lanes.sum(changed))

    #small enough to be added in any order
    numbers = [lanes.fit(MOD(int(value), 50)) for value in rows[0] + b + rows[1]][:rng.randint(1, 3 * lanes.count)]
    known('%s(%s)' % (total, written(numbers)), lanes.fit(sum(numbers)))
    test.done()
    return True
