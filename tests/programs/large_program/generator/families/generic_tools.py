"""Generic functions and structs that the module itself defines."""

from arithmetic import CUT
from families.common import expressions_with, shown_text
from literals import lit, pick, rand_value, rng
from modules import Test, family


@family
def generic_tools(m):
    c = m.names.new(pick('count_if', 'number_of_those'))
    b = m.names.new(pick('between', 'limit_to'))
    z = m.names.new(pick('zip', 'combine_both'))
    W_ = m.names.new(pick('versioned', 'watched', 'cached'))
    last = m.names.new('last_of')
    m.add(
        '',
        'func %s<T>(T[] items, ref func(T) -> bool test) -> i32 {' % c,
        '    i32 result;',
        *rng.choice(
            [
                ['    foreach (T x in items) { result += test(x); }'],
                ['    for (u64 i = 0; i < lengthof(items); i++) { if (test(items[i])) { result++; } }']
            ]
        ),
        '    return result;',
        '}',
        '',
        'func %s<T>(T value, T low, T high) -> T { return value < low ? low : value > high ? high : value; }' % b,
        '',
        'func %s<A, B, C>(A[] a, B[] b, ref func(A, B) -> C combine) -> owned C[] {' % z,
        '    owned C[] result := C[collections::smallest(lengthof(a), lengthof(b))];',
        '    for (u64 i = 0; i < lengthof(result); i++) { result[i] <- combine(a[i], b[i]); }',
        '    return result;',
        '}',
        '',
        'func %s<T>(T[] items) -> ref T { return items[lengthof(items) - 1]; }' % last,
        '',
        'struct %s<T> {' % W_,
        '    private T value;',
        '    private collections::list<T> old;',
        '    private owned ref func(T, T) on_change := null;',
        '',
        '    constructor(T start) { value = start; }',
        '    func watch(owned ref func(T, T) f) { on_change <- f; }',
        '',
        '    func set(T next) {',
        '        if (next == value) { return; }',
        '        if (on_change) { on_change(value, next); }',
        '        old.add(value);',
        '        value = next;',
        '    }',
        '',
        '    func undo() -> bool { if (old.is_empty()) { return false; } value = old.pop(); return true; }',
        '    func get() -> T { return value; }',
        '    func versions() -> u64 { return old.size() + 1; }',
        '}'
    )
    t = Test(m, 'of_' + W_)
    us = 0
    for A in rng.sample(['i32', 'string', 'u8', 'f64', 'i64', 'char', 'f32', 'u64'], 3):
        us += 1
        n = rng.randint(3, 6)
        xs = [rand_value(A) for _ in range(n)]
        X = expressions_with([('x', A, 'x')])
        p = X.gen('bool', 2)
        B2 = rng.choice(['i32', 'string', 'bool', 'f64'])
        ys = [rand_value(B2) for _ in range(rng.randint(2, 6))]
        C = rng.choice(['string', 'i64', 'f64', 'bool'])
        g = expressions_with([('x', A, 'x'), ('y', B2, 'y')]).gen(C, 2)
        v = 'items_%d' % us
        t.add_shade('%s[%d] %s = { %s };' % (A, n, v, ', '.join((lit(A, q) for q in xs))))
        ev = lambda pp, **k: eval(pp, dict(m.env, **k))
        t.known(
            '%s(%s, (%s x) -> bool { return %s; })' % (c, v, A, p.shade),
            sum((1 for q in xs if ev(p.python, x=q))),
            'i32'
        )
        (lo, hi) = sorted([rand_value(A), rand_value(A)])
        i = rng.randrange(n)
        t.known('%s%s(%s[%d], %s, %s)' % (b, '<%s>' % A, v, i, lit(A, lo), lit(A, hi)), min(max(xs[i], lo), hi), A)
        zz = [ev(g.python, x=q, y=w) for (q, w) in zip(xs, ys)]
        s = '&'.join((shown_text(C, q) for q in zz))
        t.known(
            'collections::join(%s<%s, %s, %s>(%s, { %s }, (%s x, %s y) -> %s { return %s; }), "&")' % (
                z,
                A,
                B2,
                C,
                v,
                ', '.join((lit(B2, q) for q in ys)),
                A,
                B2,
                C,
                g.shade
            ),
            CUT(s),
            'string'
        )
        nv = rand_value(A)
        t.add_shade('ref %s end_%d := %s(%s);' % (A, us, last, v), 'end_%d = %s;' % (us, lit(A, nv)))
        xs[-1] = nv
        t.known('%s[%d]' % (v, n - 1), nv, A)
        w = 'kept_%d' % us
        t.add_shade(
            '%s<%s> %s = %s<%s>(%s[0]);' % (W_, A, w, W_, A, v),
            'string log_%d = "";' % us,
            '%s.watch([ref log_%d](%s a, %s b) { log_%d += a + (">" + b) + " "; });' % (w, us, A, A, us),
            'foreach (%s x in %s) { %s.set(x); }' % (A, v, w)
        )
        now = xs[0]
        old = []
        lg = ''
        for q in xs:
            if q != now:
                lg += shown_text(A, now) + '>' + shown_text(A, q) + ' '
                old.append(now)
                now = q
        t.known('log_%d' % us, CUT(lg), 'string')
        t.known('%s.versions()' % w, len(old) + 1, 'u64')
        t.known('%s.undo()' % w, bool(old), 'bool')
        t.known('%s.get()' % w, old[-1] if old else now, A)
    t.done()
    return True
