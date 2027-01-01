"""A module with a state, opened twice, with a private module inside it."""

from arithmetic import B, W
from families.common import ROW_NAMES, expressions_with
from literals import chance, lit_char, lit_int, pick, rng
from modules import Test, family


@family
def shared_state(m):
    n = m.names.new(pick('registry', 'bank', 'counter_of', 'settings', 'journal'))
    T = rng.choice(['i64', 'i32', 'u32'])
    k = rng.randint(2, 9)
    (p1, p2) = rng.sample(['twice', 'penalty', 'rounded', 'plus_tax'], 2)
    X = expressions_with([('v', T, 'value')])
    (e1, e2) = (X.gen(T, 1), X.gen(T, 1))
    st = rng.randint(0, 50)
    lim = rng.randint(20, 900)
    cap = rng.randint(2, 4)
    nested = chance(0.5)
    I = 'inner'
    m.add(
        '',
        'module %s {' % n,
        '    private %s total = %d;' % (T, st),
        '    const %s limit = %d * %d;' % (T, lim, k),
        '    string log = "";',
        '    private i32[%d + 1] slots;' % cap,
        '',
        '    private module helpers {',
        '        func %s(%s value) -> %s { return %s; }' % (p1, T, T, e1.shade),
        '    }',
        '',
        "    func change(%s value, bool is_logged = true, char mark = '%s') -> %s {" % (
            T,
            (mk := pick('+', '~', '>')),
            T
        ),
        '        total += helpers::%s(value);' % p1,
        '        slots[%s]++;' % pick('u32(value) % lengthof(slots)', 'u64(u32(value)) %% u64(%d)' % (cap + 1)),
        '        if (is_logged) { log += mark; log += total; }',
        '        return total;',
        '    }',
        '}',
        '',
        'module %s {' % n,
        "    func change(string value, bool is_logged = false, char mark = '#') -> %s { return change(%s(lengthof(value)), is_logged, mark); }" % (T, T),
        '    func is_over() -> bool { return total > limit; }',
        '    func used() -> string { return collections::join(slots, "."); }',
        '    func reset() { total = %d; log = ""; slots = i32[%d]; }' % (st, cap + 1),
        '}'
    )
    t = Test(m, 'of_' + n)
    total = st
    log = ''
    slots = [0] * (cap + 1)
    pre = pick(n, m.name + '::' + n, '::' + m.name + '::' + n)
    for rnd in range(2):
        for _ in range(rng.randint(2, 5)):
            if chance(0.25):
                w = rng.choice(ROW_NAMES)
                v = len(w)
                sh = '"%s"' % w
                lg = False
                c = mk
            else:
                v = rng.randint(0, 400)
                q = rng.random()
                lg = True
                c = mk
                sh = '%s(%s)' % (T, lit_int(v))
                if q < 0.3:
                    lg = chance(0.5)
                    sh += ', ' + B(lg)
                elif q < 0.5:
                    c = pick('*', 'é', '"')
                    sh += ', true, ' + lit_char(c)
            total = W(T, total + eval(e1.python, dict(m.env, v=v)))
            slots[(v & 4294967295) % (cap + 1)] += 1
            if lg:
                log += c + str(total)
            if chance(0.6):
                t.known('%s::change(%s)' % (pre, sh), total, T)
            else:
                t.add_shade('%s::change(%s);' % (pre, sh))
        t.known('%s::log' % pre, log, 'string')
        t.known('%s::is_over()' % pre, total > lim * k, 'bool')
        t.known('%s::used()' % pre, '.'.join(map(str, slots)), 'string')
        t.add_shade('%s::reset();' % pre)
        total = st
        log = ''
        slots = [0] * (cap + 1)
    t.done()
    return True
