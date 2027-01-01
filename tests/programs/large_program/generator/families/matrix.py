"""Rows and columns."""

from arithmetic import F3, W
from families.common import rand_small, shown_text
from literals import chance, lit, pick, rng
from modules import Test, family


@family
def matrix(m):
    T = rng.choice(['i32', 'i64', 'f64', 'u32', 'f32', 'i16'])
    (a, b, c) = (rng.randint(2, 3), rng.randint(2, 4), rng.randint(2, 3))
    M = m.names.new(pick('grid', 'matrix', 'board', 'sheet'))
    g = chance(0.6)
    q = 'T' if g else T
    G = '<T>' if g else ''
    A = '<%s>' % T if g else ''
    mul = m.names.new('multiply')
    val = lambda : rand_small(T)
    conv = lambda e: e if T in ('i32', 'i64', 'f64', 'u32') else e
    m.add(
        '',
        'struct %s%s {' % (M, G),
        '    private owned %s[] cells;' % q,
        '    const u64 rows;',
        '    const u64 columns;',
        '',
        '    constructor(u64 r, u64 c) { rows = r; columns = c; cells := %s[r * c]; }' % q,
        '',
        '    constructor(u64 c, %s[] values) {' % q,
        '        rows = lengthof(values) / c;',
        '        columns = c;',
        '        cells := %s[lengthof(values)];' % q,
        *rng.choice(
            [
                ['        cells = values;'],
                ['        for (u64 i = 0; i < lengthof(values); ++i) { cells[i] = values[i]; }']
            ]
        ),
        '    }',
        '',
        '    func at(u64 row, u64 column) -> ref %s { return cells[row * columns + column]; }' % q,
        '',
        '    func turned() -> %s%s {' % (M, G),
        '        %s%s result = %s%s(columns, rows);' % (M, G, M, G),
        '        for (u64 r = 0; r < rows; ++r) {',
        '            for (u64 c = 0; c < columns; ++c) { result.at(c, r) = at(r, c); }',
        '        }',
        '        return result;',
        '    }',
        '',
        '    func text() -> string {',
        '        string result = "";',
        '        for (u64 i = 0; i < lengthof(cells); i++) { result += cells[i] + ((i + 1) % columns ? " " : ";"); }',
        '        return result;',
        '    }',
        '}',
        '',
        'func %s%s(ref %s%s a, ref %s%s b) -> %s%s {' % (mul, G, M, G, M, G, M, G),
        '    %s%s result = %s%s(a.rows, b.columns);' % (M, G, M, G),
        '',
        '    for (u64 r = 0; r < a.rows; r++) {',
        '        for (u64 c = 0; c < b.columns; c++) {',
        '            ref %s cell := result.at(r, c);' % q,
        '            for (u64 i = 0; i < b.rows; i++) { cell += a.at(r, i) * b.at(i, c); }',
        '        }',
        '    }',
        '',
        '    return result;',
        '}'
    )
    x = [[val() for _ in range(b)] for _ in range(a)]
    y = [[val() for _ in range(c)] for _ in range(b)]

    def f(v):
        return F3(v) if T == 'f32' else v if T == 'f64' else W(T, v)
    t = Test(m, 'of_' + M)
    flat = lambda z: '{ ' + ', '.join((lit(T, v) for r in z for v in r)) + ' }'
    t.add_shade(
        '%s%s left = %s%s(%d, %s);' % (M, A, M, A, b, flat(x)),
        'owned %s[] numbers := %s;' % (T, flat(y)),
        'owned ref %s%s right := new %s%s(%d, numbers);' % (M, A, M, A, c)
    )
    z = [[0] * c for _ in range(a)]
    for i in range(a):
        for j in range(c):
            s = f(0)
            for k in range(b):
                s = f(s + f(x[i][k] * y[k][j]))
            z[i][j] = s
    tx = lambda z: ''.join((' '.join((shown_text(T, v) for v in r)) + ';' for r in z))
    t.add_shade('%s%s product <- %s(left, right);' % (M, A, mul))
    t.known('product.text()', tx(z), 'string')
    t.known('product.turned().text()', tx([list(r) for r in zip(*z)]), 'string')
    t.known('right.turned().turned().text() == right.text()', True, 'bool')
    t.add_shade(
        '%s[%d][%d] plain = { %s };' % (
            T,
            a,
            b,
            ', '.join(('{ ' + ', '.join((lit(T, v) for v in r)) + ' }' for r in x))
        ),
        '%s sum = 0;' % T
    )
    s = f(0)
    k = rng.random()
    for i in range(a):
        for j in range(b):
            s = f(s + x[i][j])
    t.add_shade(
        *(
            ['foreach (%s[%d] row in plain) { foreach (%s cell in row) { sum += cell; } }' % (T, b, T)] if k < 0.4 else ['for (i32 r = 0; r < %d; r++) {' % a, '    for (u8 c = 0; c < %d; c++) { sum += plain[r][c]; }' % b, '}'] if k < 0.7 else [
                'foreach (%s row in plain) {' % pick('var', 'var'),
                '    for (u64 c = 0; c < lengthof(row); ++c) { sum += row[c]; }',
                '}'
            ]
        )
    )
    t.known('sum', s, T)
    t.done()
    return True
