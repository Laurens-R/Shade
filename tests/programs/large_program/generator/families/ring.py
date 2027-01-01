"""A ring of a fixed size, and numbers that only look random."""

from arithmetic import CUT
from families.common import expressions_with, shown_text
from literals import pick, rng
from modules import Test, family


@family
def ring(m):
    n = rng.randint(3, 6)
    Q = m.names.new(pick('ring', 'recent', 'window_of', 'belt'))
    T = rng.choice(['i32', 'string', 'u8', 'f64', 'i64'])
    (a, c) = rng.choice([(1103515245, 12345), (214013, 2531011), (1664525, 1013904223)])
    g = m.names.new(pick('noise', 'dice', 'shuffler'))
    seed = rng.randint(1, 9999)
    m.add(
        '',
        'struct %s<T> {' % Q,
        '    private T[%d] items;' % n,
        '    private u32 start = 0;',
        '    u32 used = 0;',
        '',
        '    func push(T value) -> bool {',
        '        bool is_full = used == lengthof(items);',
        '        items[(start + used) %% %s] = value;' % pick('u32(lengthof(items))', str(n)),
        *rng.choice(
            [
                ['        if (is_full) { start = (start + 1) % u32(lengthof(items)); } else { used++; }'],
                ['        used += !is_full;', '        start = (start + is_full) %% %d;' % n]
            ]
        ),
        '        return !is_full;',
        '    }',
        '',
        '    func at(u32 index) -> ref T { return items[(start + index) %% %d]; }' % n,
        '    func each(ref func(u32, ref T) action) { for (u32 i = 0; i < used; ++i) { action(i, at(i)); } }',
        '}',
        '',
        'struct %s {' % g,
        '    private u32 state;',
        '    constructor(u32 seed) { state = seed; }',
        '    func next(u32 limit) -> u32 { state = state * %d + %d; return (state >> 16) %% limit; }' % (a, c),
        '}'
    )
    t = Test(m, 'of_' + Q)
    k = rng.randint(n, 3 * n)
    s = seed
    it = []
    full = 0
    X = expressions_with([('i', 'i32', 'i'), ('r', 'u32', 'r')])
    e = X.gen(T, 2)
    for i in range(k):
        s = s * a + c & 4294967295
        r = (s >> 16) % 100
        v = eval(e.python, dict(m.env, i=i, r=r))
        it.append(v)
        if len(it) > n:
            it.pop(0)
            full += 1
    t.add_shade(
        '%s<%s> last;' % (Q, T),
        '%s random = %s(%d);' % (g, g, seed),
        'i32 lost = 0;',
        'for (i32 i = 0; i < %d; i++) {' % k,
        '    const u32 r = random.next(100);',
        '    if (!last.push(%s)) { ++lost; }' % e.shade,
        '}'
    )
    t.known('lost', full, 'i32')
    t.known('last.at(0)', it[0], T)
    t.known('last.at(last.used - 1)', it[-1], T)
    tx = ''.join((str(i) + shown_text(T, v) + ',' for (i, v) in enumerate(it)))
    t.add_shade('string all = "";', 'last.each((u32 i, ref %s value) { all += i + ("" + value) + \',\'; });' % T)
    t.known('all', CUT(tx), 'string')
    t.done()
    return True
