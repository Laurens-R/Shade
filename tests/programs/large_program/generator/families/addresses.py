"""Addresses, memory of c, and texts that are null."""

from arithmetic import F2I
from families.common import ROW_NAMES, rand_small
from literals import chance, lit, pick, rng
from modules import Test, family


@family
def addresses(m):
    T = rng.choice(['i32', 'u8', 'i64', 'f64', 'u16'])
    n = rng.randint(3, 6)
    f = m.names.new(pick('sum_from', 'walk_over'))
    s = m.names.new('exchange')
    o = m.names.new(pick('or_else', 'first_known'))
    xs = [rand_small(T) if T != 'f64' else rand_small('f64') for _ in range(n)]
    xs = [abs(x) for x in xs]
    L = m.names.new('copy_memory')
    size = {'i32': 4, 'u8': 1, 'i64': 8, 'f64': 8, 'u16': 2}[T]
    m.add(
        '',
        '@external_c(library = "libc", name = "memcpy", platform = "macos")',
        '@external_c(library = "ucrtbase", name = "memcpy", platform = "windows")',
        'private ref func %s(ptr %s target, const ptr %s source, u64 count) -> ptr %s;' % (L, T, T, T),
        '',
        'func %s(const ptr %s from, i32 count) -> i64 {' % (f, T),
        '    i64 result;',
        '    for (i32 i = 0; i < count; ++i) { result = result * 3 + i64(from[i]); }',
        '    return result;',
        '}',
        '',
        'func %s(ref %s a, ref %s b) {' % (s, T, T),
        '    if (a :== b) { return; }',
        '    %s kept = a;' % T,
        '    a = b;',
        '    b = kept;',
        '}',
        '',
        'func %s(string a, string b = null, string c = "nothing") -> string { return a != null ? a : b != null ? b : c; }' % o
    )
    t = Test(m, f)
    t.add_shade('%s[%d] from = { %s };' % (T, n, ', '.join((lit(T, x) for x in xs))), '%s[%d] to;' % (T, n))

    def sm(z, c):
        r = 0
        for q in z[:c]:
            r = r * 3 + F2I('i64', q)
        return r
    k = rng.randint(1, n)
    t.add_shade('%s(to[0], from[0], %s);' % (L, '%d * sizeof(%s)' % (k, T) if chance(0.6) else str(k * size)))
    to = xs[:k] + [0] * (n - k)
    t.known('%s(to[0], %d)' % (f, n), sm(to, n), 'i64')
    t.known('%s(from[0], %d)' % (f, k), sm(xs, k), 'i64')
    (i, j) = (rng.randrange(n), rng.randrange(n))
    if i == j:
        t.add_shade('%s(from[%d], from[%d]);' % (s, i, j))
    else:
        t.add_shade('%s(from[%d], from[%d]);' % (s, i, j))
        (xs[i], xs[j]) = (xs[j], xs[i])
    t.known('%s(from[%d], %d)' % (f, i, n - i), sm(xs[i:], n - i), 'i64')
    w = rng.choice(ROW_NAMES)
    t.known('%s("%s")' % (o, w), w, 'string')
    t.known('%s(null, "%s")' % (o, w), w, 'string')
    t.known('%s(null, null, "%s!")' % (o, w), w + '!', 'string')
    t.known('%s(null)' % o, 'nothing', 'string')
    t.known('count_c_bytes("%sé")' % w, len(w) + 2, 'u64')
    q = rng.randint(-90, 90)
    t.known('abs(%d) + abs(%d)' % (q, -q), 2 * abs(q), 'i32')
    t.done()
    return True
