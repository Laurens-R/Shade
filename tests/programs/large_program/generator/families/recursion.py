"""Recursion and results that are references."""

from literals import pick, rng
from modules import Test, family


@family
def recursion(m):
    k = rng.random()
    if k < 0.34:
        f = m.names.new(pick('arrangements', 'orders_of'))
        w = ''.join(rng.sample('abcdxyz', rng.randint(3, 4)))
        import itertools
        m.add(
            '',
            'func %s(string left, string made, ref collections::list<string> all) {' % f,
            '    if (!lengthof(left)) { all.add(made); return; }',
            '',
            '    for (u64 i = 0; i < lengthof(left); i++) {',
            '        %s(substring(left, 0, i) + substring(left, i + 1, lengthof(left) - i - 1), made + left[i], all);' % f,
            '    }',
            '}'
        )
        t = Test(m, f)
        al = [''.join(p) for p in itertools.permutations(w)]
        t.add_shade('collections::list<string> all;', '%s("%s", "", all);' % (f, w))
        t.known('all.size()', len(al), 'u64')
        i = rng.randrange(len(al))
        t.known('all.get(%d)' % i, al[i], 'string')
        t.known('all.last()', al[-1], 'string')
        t.known(
            'all.fold("", (string sum, ref string one) -> string { return sum + one[0]; })',
            ''.join((x[0] for x in al)),
            'string'
        )
        t.done()
        return True
    if k < 0.67:
        f = m.names.new(pick('slowly', 'ways_to', 'routes'))
        a = rng.randint(1, 3)
        b = rng.randint(a + 1, 5)
        n = rng.randint(8, 18)
        m.add(
            '',
            'func %s(i32 left, ref collections::table<i32, i64> known) -> i64 {' % f,
            '    if (left < 0) { return 0; }',
            '    if (left == 0) { return 1; }',
            '    if (known.has(left)) { return known.get(left); }',
            '    i64 result = %s(left - %d, known) + %s(left - %d, known);' % (f, a, f, b),
            '    known.set(left, result);',
            '    return result;',
            '}'
        )
        t = Test(m, f)
        d = {}

        def g(x):
            if x < 0:
                return 0
            if x == 0:
                return 1
            if x not in d:
                d[x] = g(x - a) + g(x - b)
            return d[x]
        r = g(n)
        t.add_shade('collections::table<i32, i64> known;')
        t.known('%s(%d, known)' % (f, n), r, 'i64')
        t.known('known.size()', len(d), 'u64')
        t.known('known.has(%d)' % (n - a), n - a in d, 'bool')
        t.add_shade('known.set(%d, 1000);' % n)
        t.known('%s(%d, known)' % (f, n), 1000, 'i64')
        t.done()
        return True
    (a, b) = (m.names.new('is_even_by'), m.names.new('is_odd_by'))
    h = m.names.new(pick('hanoi', 'towers'))
    n = rng.randint(3, 6)
    q = rng.randint(0, 40)
    m.add(
        '',
        'func %s(u32 n) -> bool { return n == 0 ? true : %s(n - 1); }' % (a, b),
        'func %s(u32 n) -> bool { return n == 0 ? false : %s(n - 1); }' % (b, a),
        '',
        'func %s(i32 disks, char from, char to, char over, ref string moves) -> i32 {' % h,
        '    if (disks == 0) { return 0; }',
        '    i32 count = %s(disks - 1, from, over, to, moves);' % h,
        '    moves += from;',
        '    moves += to;',
        '    return count + 1 + %s(disks - 1, over, to, from, moves);' % h,
        '}'
    )

    def hh(k, x, y, z):
        return '' if k == 0 else hh(k - 1, x, z, y) + x + y + hh(k - 1, z, y, x)
    mv = hh(n, 'a', 'b', 'c')
    t = Test(m, h)
    t.add_shade('string moves = "";')
    t.known("%s(%d, 'a', 'b', 'c', moves)" % (h, n), len(mv) // 2, 'i32')
    t.known('moves', mv, 'string')
    t.known('%s(%d)' % (a, q), q % 2 == 0, 'bool')
    t.known('%s(%d) ? "odd" : "even"' % (b, q), 'odd' if q % 2 else 'even', 'string')
    t.done()
    return True
